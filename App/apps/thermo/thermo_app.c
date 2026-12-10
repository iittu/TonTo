/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* Thermo 1.0 - ambient temperature from the PY32F071 internal sensor, F4HWN overlay app.
 *
 * Chip temperature: factory TS_CAL1 (25 C) @0x1FFF3228 / TS_CAL2 (85 C) @0x1FFF3230,
 * VDDA from VREFINT (1.2 V).  Ambient = chip - self-heating, where self-heating
 * is a two-time-constant model measured on the radios, run from power-on
 * (ticks_ms), so it is valid even when the app is opened later:
 *   UV-K1   : 3.6 C (tau 78 s) + 5.2 C (tau 28 min)
 *   UV-K5 V3: 1.8 C (tau 78 s) + 5.4 C (tau 28 min)
 *
 * Page 1 TEMP : start message (top, while relevant: SETTLING n/10 MIN, then the
 *               warm / cold start correction still in the reading, gone under
 *               1 C), thermometer icon and big ambient (smoothed, ~8 s), trend
 *               arrow and rate in C/hour from two averages (128 s and 512 s): on
 *               a steady ramp they differ by 384 s of change; min/max.
 *               * resets min/max.
 * Page 2 GRAPH: ambient log, last 118 points every 10/30/60 s (20/59/118 min),
 *               scrolls when full.  F (#) steps the interval 10 -> 30 -> 60 s
 *               keeping the history (every 3rd / 2nd point), 60 -> 10 s starts
 *               again; * restarts.  Points are kept in 0.05 C steps; a large
 *               swing halves the resolution of all points (0.1 / 0.2 / 0.4 C)
 *               instead of clipping.  Label "59M/30S".
 * Page 3 SETUP: CHIP/HEAT (the sensor without the offset / the heat taken off),
 *               ACTUAL TEMP (as shown), OFFSET (UP/DOWN), MODEL (0), UPTIME;
 *               unit C/F (1).
 * First run (page 4) asks for the radio model: 1 UV-K1, 2 UV-K5 V3.
 *
 * Warm restart: a quick off/on leaves the radio hot while the model starts
 * from zero.  Between 3 and 10 min of uptime the chip readings (minus the fast
 * part) are fitted to  y = c0 + c1 * e^(-t/tau2);  the slow heat at power-on
 * is then A2 + c1 (0 for a cold start, negative if the radio was colder than
 * the room, e.g. brought in from outside); it is limited to +-15 C.  Samples
 * taken within 60 s of a key press are skipped (the backlight heats the radio).
 * The result is saved with the ambient at that moment, so it is applied again
 * when the app is reopened later, if the current reading agrees with it.
 * The user offset is added only when a temperature is shown (history is kept
 * without it, so changing the offset never needs to touch stored values).
 * MENU switches page, EXIT quits.  Offset, model, unit and interval are saved.
 *
 * Memory: the code and the small state share the 4 KiB overlay; the graph's 118
 * points live in app_main's stack frame (g.log), outside it.
 */
#include <stdint.h>
#include <stdbool.h>
#include "app_api.h"                     /* sdk/ here, App/apps/ in the firmware tree */
#include "thermo_assets.h"

#define ADC1_ADDRESS      0x40012400u
#define ADC_SR_EOC        (1u << 1)
#define ADC_CR2_EXTTRIG   (1u << 20)
#define ADC_CR2_SWSTART   (1u << 22)
#define ADC_CR2_TSVREFE   (1u << 23)
#define ADC_SMP_16_17     (0x3Fu << 18)
#define SAMPLES           16u
#define TS_CAL1_ADDR      0x1FFF3228u
#define TS_CAL2_ADDR      0x1FFF3230u

#define LOG_MAX     118u              /* fills the width: x 4..121 */
#define GRAPH_X     4
#define GRAPH_TOP   13
#define GRAPH_H     31
#define TICK_MS     15u
#define HEAT_MAX_S  14400u            /* model saturates long before 4 h */
#define K1_Q12      52                /* 4096 * (1 - e^(-1/78))   */
#define K2_Q18      156               /* 262144 * (1 - e^(-1/1680)) */

enum { MODEL_K1 = 1, MODEL_K5 = 2 };

struct cfg {
    uint8_t ver; int8_t ofs_x10; uint8_t model; uint8_t iv; uint8_t fahr;
    uint8_t rflag;                     /* RFLAG: resid/ramb below are valid */
    int16_t resid_x10;                 /* last start correction */
    int16_t ramb_x10;                  /* ambient when it was found */
};
#define RFLAG 0x5Au

static struct {
    const app_api_t *api;
    struct cfg cfg;
    uint16_t cal1, cal2;
    int32_t  ex;                       /* e^(-uptime/tau2), Q16 */
    int32_t  fs[2][3];                 /* warm-start fit: sum y, sum x, n per half */
    bool     fit_done;
    uint8_t  quiet_s;                  /* seconds since the last key press */
    int16_t  resid_x10;                /* slow heat found at power-on */
    int32_t  chip_x10, amb_x10, heat_x10;
    int32_t  h1, h2;                   /* self-heating, micro-degrees */
    int32_t  ema;                      /* smoothed ambient, x10 C * 256 */
    int32_t  sm_x10;                   /* smoothed ambient shown, x10 C */
    int32_t  min_x10, max_x10;
    int32_t  ta, tb;                   /* 128 s / 512 s averages, x10 C * 4096 (trend) */
    int8_t  *log;                      /* LOG_MAX steps of 0.05 C << log_k, from log_base: in app_main's stack */
    int16_t  log_base;                 /* 0.05 C units */
    uint8_t  log_k;                    /* scale: 0.05 / 0.1 / 0.2 / 0.4 C per step */
    uint8_t  log_n, log_sec;
    int32_t  acc;
    uint8_t  acc_n;
    uint8_t  page;
    bool     running, dirty, suspended;
} g;
#define A (g.api)


/* ---- arithmetic ------------------------------------------------------------ */
static uint32_t udiv(uint32_t n, uint32_t d) { return (uint32_t)A->uidivmod(n, d); }
static int32_t  sdiv(int32_t n, int32_t d)   { return (int32_t)(uint32_t)A->idivmod(n, d); }
static int32_t  sdiv_round(int32_t n, int32_t d)
{
    return n >= 0 ? sdiv(n + (d >> 1), d) : -sdiv(-n + (d >> 1), d);
}

__attribute__((noinline))
static uint32_t up_s(void) { return udiv(A->ticks_ms(), 1000u); }   /* seconds since power-on */

/* ---- text ------------------------------------------------------------------ */
__attribute__((noinline))
static char *put_u32(char *o, uint32_t v) { o = A->append_u32(o, v); *o = '\0'; return o; }

/* append an asset text */
static char *put_T(char *o, uint16_t off)
{
    A->asset_read(off, o, TEXT_MAX);
    while (*o) o++;
    return o;
}

static char *put_x10(char *o, int32_t v, bool plus)
{
    if (v < 0) { *o++ = '-'; v = -v; }
    else if (plus) *o++ = '+';
    const uint64_t qr = A->uidivmod((uint32_t)v, 10u);
    o = put_u32(o, (uint32_t)qr);
    *o++ = '.';
    *o++ = (char)('0' + (uint32_t)(qr >> 32));
    *o = '\0';
    return o;
}

__attribute__((noinline))
static int32_t disp_d(int32_t c_x10) { return g.cfg.fahr ? sdiv_round(c_x10 * 9, 5) : c_x10; }   /* difference */
/* temperature shown: the user offset is applied here only, so history never needs shifting */
static int32_t disp_t(int32_t c_x10) { return disp_d(c_x10 + g.cfg.ofs_x10) + (g.cfg.fahr ? 320 : 0); }
static char *put_u(char *o, int32_t c_x10, bool delta)
{
    o = put_x10(o, delta ? disp_d(c_x10) : disp_t(c_x10), delta);
    *o++ = g.cfg.fahr ? 'F' : 'C';
    *o = 0;
    return o;
}
#define put_t(o, v) put_u(o, v, false)
#define put_d(o, v) put_u(o, v, true)
/* without the unit: the same, with the unit letter taken off (smaller than its own copy) */
__attribute__((noinline))
static char *put_tv(char *o, int32_t c_x10) { o = put_t(o, c_x10); *--o = 0; return o; }

/* ---- ADC + calibration ----------------------------------------------------- */
static uint32_t adc_read(volatile uint32_t *adc, uint8_t ch)
{
    adc[14] = (adc[14] & ~0x1Fu) | ch;
    adc[0] = ~ADC_SR_EOC;
    adc[2] |= ADC_CR2_SWSTART | ADC_CR2_EXTTRIG;
    uint16_t timeout = 0xFFFFu;
    while ((adc[0] & ADC_SR_EOC) == 0u && --timeout != 0u)
        ;
    return adc[20] & 0x0FFFu;
}

static uint8_t cal_word(uint32_t addr, uint16_t *value)
{
    const uint32_t w = *(const volatile uint32_t *)addr;
    const uint16_t v = (uint16_t)w;
    if ((w >> 16) != 0u || v < 500u || v > 2000u)
        return 0u;
    *value = v;
    return 1u;
}

static void sample(void)
{
    volatile uint32_t *const adc = (volatile uint32_t *)ADC1_ADDRESS;
    const uint32_t cr2 = adc[2], smpr2 = adc[4], sqr3 = adc[14];
    uint32_t sum[2] = { 0u, 0u };                        /* [0] sensor ch16, [1] VREFINT ch17 */

    adc[2] = cr2 | ADC_CR2_TSVREFE;
    adc[4] = smpr2 | ADC_SMP_16_17;
    A->delay_ms(1u);
    for (uint8_t i = 0u; i < 2u * SAMPLES + 2u; i++) {   /* first pair discarded */
        const uint32_t v = adc_read(adc, (uint8_t)(16u + (i & 1u)));
        if (i >= 2u) sum[i & 1u] += v;
    }
    const uint32_t ts = sum[0], vr = sum[1];
    adc[14] = sqr3;
    adc[4] = smpr2;
    adc[2] = cr2;

    if (vr < 16u * 1000u)
        return;                                          /* implausible VREFINT: keep last */
    /* the sensor as the 3.3 V calibration reads it, 0.1 count: ts * 1.2 V / vr * 4095 / 3.3 V
       = ts * 14890.9 / vr (sums of SAMPLES both: 16 * 4095 * 14891 fits in 32 bits) */
    const int32_t ts33_x10 = (int32_t)udiv(ts * 14891u + (vr >> 1), vr);
    g.chip_x10 = 250 + sdiv_round((ts33_x10 - (int32_t)g.cal1 * 10) * 60,
                                  (int32_t)(g.cal2 - g.cal1));
}

/* ---- self-heating model ---------------------------------------------------- */
static uint8_t model(void) { return g.cfg.model; }

static void heat_step(void)
{
    const int32_t a1 = model() == MODEL_K5 ? 1800000 : 3600000;
    const int32_t a2 = model() == MODEL_K5 ? 5400000 : 5200000;
    g.h1 += ((a1 - g.h1) * K1_Q12) >> 12;
    g.h2 += (((a2 - g.h2) >> 2) * K2_Q18) >> 16;      /* pre-shift: no overflow at -15 C */
    g.ex -= (g.ex * K2_Q18) >> 18;
}

static void heat_reset(void)
{
    uint32_t s = up_s();
    if (s > HEAT_MAX_S) s = HEAT_MAX_S;
    g.h1 = g.h2 = 0; g.ex = 65536;
    while (s--) heat_step();
    for (uint8_t i = 0u; i < 6u; i++) ((int32_t *)g.fs)[i] = 0;
    g.fit_done = false; g.resid_x10 = 0;
}

static void update(void)
{
    g.heat_x10 = sdiv_round(g.h1 + g.h2, 100000);
    g.amb_x10 = g.chip_x10 - g.heat_x10;                 /* without the user offset */
}

static int32_t model_a2(void) { return model() == MODEL_K5 ? 54 : 52; }

/* slow heat for a start residual (x10 C): A2 + (resid - A2) e^(-t/tau2) */
static void apply_resid(int32_t resid)
{
    const int32_t a2 = model_a2();
    g.resid_x10 = (int16_t)resid;
    g.h2 = a2 * 100000 + (((resid - a2) * (g.ex >> 6) * 3125) >> 5);
    update();
}

/* reopened after the fit window: reuse the saved correction if it fits */
static void restore_resid(void)
{
    if (g.cfg.rflag != RFLAG || up_s() < 600u)
        return;
    const int32_t h2 = g.h2;
    apply_resid(g.cfg.resid_x10);
    const int32_t corr = g.amb_x10 - g.cfg.ramb_x10;     /* agrees with the saved ambient? */
    if ((uint32_t)(corr + 15) <= 30u) {                 /* within +-1.5 C */
        g.fit_done = true;
        return;
    }
    g.h2 = h2; g.resid_x10 = 0;                          /* no: keep the cold model */
    update();
}

/* ---- min / max / trend / log ---------------------------------------------- */
/* jump the smoothing to the current value (after a correction or a reset) */
static void ema_sync(void)
{
    g.ema = g.amb_x10 * 256;
    g.sm_x10 = g.amb_x10;
    g.ta = g.tb = g.amb_x10 * 4096;
}

static void reset_minmax(void)
{
    g.min_x10 = g.max_x10 = g.sm_x10;
}

static void save(void);
static void log_reset(void);

/* the graph's next interval (F): 10 -> 30 -> 60 s keep the history, every 3rd / 2nd
   point (the newest stays the newest); 60 -> 10 s starts it again (no finer data). */
static void log_rescale(void)
{
    const uint8_t a = g.cfg.iv, r = a == 10u ? 3u : 2u;
    if (a == 60u) { g.cfg.iv = 10u; log_reset(); }
    else {
        g.cfg.iv = (uint8_t)(a * r);
        const uint8_t m = (uint8_t)(udiv(g.log_n - 1u, r) + 1u);
        const int8_t *src = g.log + g.log_n - 1u - (m - 1u) * r;   /* the oldest point kept */
        for (uint8_t w = 0u; w < m; w++, src += r) g.log[w] = *src;
        g.log_n = m;
    }
    save();
}

static void log_reset(void)
{
    g.log_n = 0u; g.log_sec = 0u; g.acc = 0; g.acc_n = 0u; g.log_k = 0u;
    g.log_base = (int16_t)(g.amb_x10 * 2);
    g.log[g.log_n++] = 0;
}

/* smoothing, min/max and graph start again from the current value */
static void restart_view(void)
{
    ema_sync();
    reset_minmax();
    log_reset();
}

static void save(void) { A->cfg_save((const uint8_t *)&g.cfg, sizeof g.cfg); }

static void fit_tick(void)
{
    const uint32_t up = up_s();
    if (g.fit_done || up < 180u)
        return;
    if (up < 600u) {                                     /* two halves: 3-6.5 and 6.5-10 min */
        if (g.quiet_s < 60u)
            return;                                      /* backlight heat: skip */
        int32_t *f = g.fs[up >= 390u];
        f[0] += g.chip_x10 - sdiv_round(g.h1, 100000);
        f[1] += g.ex >> 6;                               /* Q10 */
        f[2]++;
        return;
    }
    g.fit_done = true;
    if (g.fs[0][2] < 60 || g.fs[1][2] < 60)
        return;                                          /* too few quiet samples */
    const int32_t y1 = sdiv(g.fs[0][0] * 16, g.fs[0][2]), y2 = sdiv(g.fs[1][0] * 16, g.fs[1][2]);
    const int32_t x1 = sdiv(g.fs[0][1], g.fs[0][2]),      x2 = sdiv(g.fs[1][1], g.fs[1][2]);
    if (x1 - x2 < 20)
        return;
    /* c1 in x10 C per unit x (1024/16); residual = A2 + c1, limited to +-15 C */
    int32_t resid = model_a2() + sdiv_round((y2 - y1) * 64, x2 - x1);
    if (resid < -150) resid = -150;
    if (resid > 150) resid = 150;
    apply_resid(resid);
    ema_sync();                                          /* no trend spike from the step */
    if (resid >= 10 || resid <= -10) {                   /* earlier values were off */
        reset_minmax();
        log_reset();
    }
    g.cfg.rflag = RFLAG; g.cfg.resid_x10 = (int16_t)resid; g.cfg.ramb_x10 = (int16_t)g.amb_x10;
    save();
}

static void second_tick(void)
{
    if (g.quiet_s < 255u) g.quiet_s++;
    fit_tick();
    /* fine scaling keeps the shift (floor) bias negligible */
    g.ema += (g.amb_x10 * 256 - g.ema) >> 3;             /* 1/8 per second: ~8 s smoothing */
    g.sm_x10 = (g.ema + 128) >> 8;
    if (g.sm_x10 < g.min_x10) g.min_x10 = g.sm_x10;
    if (g.sm_x10 > g.max_x10) g.max_x10 = g.sm_x10;
    g.ta += (g.amb_x10 * 4096 - g.ta) >> 7;              /* 128 s average */
    g.tb += (g.amb_x10 * 4096 - g.tb) >> 9;              /* 512 s average */
    g.acc += g.amb_x10; g.acc_n++;
    if (++g.log_sec >= g.cfg.iv) {
        if (g.log_n >= LOG_MAX) {                        /* full: scroll left */
            for (uint8_t i = 1u; i < LOG_MAX; i++) g.log[i - 1u] = g.log[i];
            g.log_n--;
        }
        int32_t d = sdiv_round(g.acc * 2, g.acc_n) - g.log_base;   /* average, 0.05 C */
        while ((uint32_t)((d >> g.log_k) + 127) > 254u && g.log_k < 3u) {
            g.log_k++;                         /* too far: halve the resolution of all points */
            for (uint8_t i = 0u; i < g.log_n; i++) g.log[i] = (int8_t)(g.log[i] >> 1);
        }
        d >>= g.log_k;                         /* +-50 C from the start at 0.4 C steps */
        g.log[g.log_n++] = (int8_t)d;
        g.acc = 0; g.acc_n = 0u; g.log_sec = 0u;
    }
}

/* ---- drawing ---------------------------------------------------------------- */
/* tiny inverse capsule, like System Info; returns the x after it */
static uint8_t len(const char *s) { uint8_t n = 0u; while (s[n]) n++; return n; }

static uint8_t cap(const char *k, uint8_t x, uint8_t line, bool status)
{
    const uint8_t end = (uint8_t)(x + len(k) * 4u);      /* the text in the middle: 2 px each side (1.0: 2 and 3) */
    A->print_inverse(k, x, line, status, true, end);
    return (uint8_t)(end + 4u);
}

/* value in the small font, ending at the right edge of the screen */
static uint8_t right(const char *v, uint8_t line)
{
    const uint8_t x = (uint8_t)(126u - len(v) * 7u);   /* keep 3 px from the edge */
    A->print_normal(v, x, 0u, line);
    return x;
}

/* tiny capsule centred on the screen */
static void cap_mid(const char *k, uint8_t line)
{
    cap(k, (uint8_t)((127u - len(k) * 4u) >> 1), line, false);
}

/* move frame-buffer lines a..b down by k pixels (k < 8), OR-ing into line b+1 */
static void shift(uint8_t a, uint8_t b, uint8_t k)
{
    for (uint8_t *c = A->fb[a]; c < A->fb[a] + 128; c++) {
        uint8_t carry = 0u;
        for (uint8_t *p = c; p <= c + (b + 1u - a) * 128u; p += 128) {
            const uint8_t v = *p;
            *p = (uint8_t)((p == c + (b + 1u - a) * 128u ? v : (uint8_t)(v << k)) | carry);
            carry = (uint8_t)(v >> (8u - k));
        }
    }
}

static uint8_t cap_T(uint16_t off, uint8_t x, uint8_t line, bool status)
{
    char k[TEXT_MAX];
    put_T(k, off);
    return cap(k, x, line, status);
}

enum { L_MIN = 0, L_MAX = 1, L_NOW = 2 };

/* [LABEL] value at the left edge */
static void kv_left(uint8_t lbl, const char *v, uint8_t line)
{
    cap_T((uint16_t)(T_LBL + lbl * T_LBL_STRIDE), 3u, line, false);
    A->print_normal(v, 20u, 0u, line);
}

/* [LABEL] value ending at the right edge */
static void kv_right(uint8_t lbl, const char *v, uint8_t line)
{
    cap_T((uint16_t)(T_LBL + lbl * T_LBL_STRIDE), (uint8_t)(right(v, line) - 17u), line, false);
}

static void draw_status(void)
{
    A->status_clear();
    char k[TEXT_MAX];
    put_T(k, (uint16_t)(T_TITLE + g.page * T_TITLE_STRIDE));
    if (g.page < 3u) {                                   /* [1/3] at the left, the page's name in the middle */
        const char n[4] = { (char)('1' + g.page), '/', '3', 0 };
        cap(n, 3u, 0u, true);
        cap(k, (uint8_t)(65u - len(k) * 2u), 0u, true);
    } else cap(k, 3u, 0u, true);                          /* SELECT RADIO (the first start) */
    A->draw_battery();
    A->blit_status();
}

/* 7-column bitmap from the assets straight into a frame-buffer line */
static void icon(uint16_t off, uint8_t line, uint8_t x) { A->asset_read(off, &A->fb[line][x], 8u); }

static void draw_big(char *t)
{
    put_tv(t, g.sm_x10);
    int16_t w = 0;
    for (const char *c = t; *c; c++) w += *c == '.' ? 3 : 13;
    const int16_t x0 = (int16_t)((128 - (w + 16 + 12)) >> 1) + 12;   /* icon 8 + gap 4 */
    icon(B_THERMO, 1u, (uint8_t)(x0 - 12));               /* thermometer, 8 x 16 */
    icon(B_THERMO + 8u, 2u, (uint8_t)(x0 - 12));
    A->display_freq(t, (uint8_t)x0, 1u, false);
    const int16_t d = (int16_t)(x0 + w + 3);
    A->draw_rect(A->fb, d, 9, d + 3, 12, true);              /* degree ring */
    const char u[2] = { g.cfg.fahr ? 'F' : 'C', 0 };
    A->print_bold(u, (uint8_t)(d + 6), 0u, 1u);
}

static void draw_temp(char *t)
{
    draw_big(t);                                         /* uses t: draw it first */
    shift(1u, 2u, 6u);                                   /* digits: rows 14-29 */

    /* status message at the top, only while it matters */
    const uint32_t up = udiv(up_s(), 60u);
    char *o = t;
    if (up < 10u) {
        o = put_T(t, T_SETTLING);
        o = put_u32(o, up);
        put_T(o, T_OF10);
    } else {
        /* the start correction still in the reading: resid e^(-t/tau2); gone under 1 C */
        const int32_t r = (g.resid_x10 * g.ex) >> 16;
        if (r >= 10 || r <= -10) {
            o = put_T(t, (uint16_t)(T_START + (r < 0) * T_START_STRIDE));
            put_d(o, r);
        }
    }
    if (o != t) { cap_mid(t, 0u); shift(0u, 0u, 2u); }  /* message: rows 2-9 */

    /* rate = (ta - tb) / 384 s; x10 C/h = (ta - tb) * 3600 / (384 * 4096) */
    const int32_t tr = sdiv_round(g.ta - g.tb, 437);
    uint8_t x = 0u, e = 127u;                            /* centred text */
    if (tr > -3 && tr < 3) put_T(t, T_STABLE);           /* under 0.3 C/h */
    else {                         /* arrow 38-44, rate from 48: centred for "+1.2/H" */
        put_T(put_x10(t, disp_d(tr), true), T_PERHOUR);
        icon((uint16_t)(B_ARROW + (tr < 0) * 8), 4u, 38u);
        x = 48u; e = 0u;
    }
    A->print_normal(t, x, e, 4u);
    shift(4u, 4u, 2u);                                   /* trend: rows 34-40 */

    put_tv(t, g.min_x10);
    kv_left(L_MIN, t, 6u);
    put_tv(t, g.max_x10);
    kv_right(L_MAX, t, 6u);
}

/* [MAX] / [MIN] of the graph: a log value (0.05 C << log_k, from log_base) in 0.1 C */
__attribute__((noinline))
static void log_label(char *t, int32_t d, uint8_t lbl, uint8_t line)
{
    put_tv(t, ((d << g.log_k) + g.log_base + 1) >> 1);
    kv_left(lbl, t, line);
}

static void draw_graph(char *t)
{
    int32_t lo = g.log[0], hi = g.log[0];             /* relative to log_base */
    for (uint8_t i = 1u; i < g.log_n; i++) {
        if (g.log[i] < lo) lo = g.log[i];
        if (g.log[i] > hi) hi = g.log[i];
    }
    const int32_t dlo = lo, dhi = hi;                  /* real data range for the labels */
    int32_t span = hi - lo;
    const int32_t mn = 40 >> g.log_k;                  /* axis at least 2.0 C tall */
    if (span < mn) { lo -= (mn - span) >> 1; span = mn; }

    A->draw_line(A->fb, 2, GRAPH_TOP - 1, 2, GRAPH_TOP + GRAPH_H + 1, true);   /* 1 px in from the capsules' edge */
    int16_t px = GRAPH_X, py = 0;
    for (uint8_t i = 0u; i < g.log_n; i++) {
        const int16_t x = (int16_t)(GRAPH_X + i);
        const int16_t y = (int16_t)(GRAPH_TOP + GRAPH_H - sdiv((g.log[i] - lo) * GRAPH_H, span));
        A->draw_line(A->fb, i ? px : x, i ? py : y, x, y, true);
        px = x; py = y;
    }

    log_label(t, dhi, L_MAX, 0u);
    char *o = put_u32(t,                                 /* "59M/30S": span covered / interval */
                       udiv((uint32_t)(g.log_n - 1u) * g.cfg.iv + 30u, 60u));
    o[0] = 'M'; o[1] = '/';
    o = put_u32(o + 2, g.cfg.iv);
    o[0] = 'S'; o[1] = 0;
    cap(t, (uint8_t)(123u - len(t) * 4u), 0u, false);
    shift(0u, 0u, 3u);

    log_label(t, dlo, L_MIN, 6u);
    put_t(t, g.sm_x10);
    kv_right(L_NOW, t, 6u);
}

static void row(uint8_t i, const char *v)
{
    cap_T((uint16_t)(T_KEY + i * T_KEY_STRIDE), 3u, i, false);
    right(v, i);
}

static void draw_setup(char *t)
{
    char *o = put_tv(t, g.chip_x10 - g.cfg.ofs_x10);  /* CHIP/HEAT: the sensor itself (no offset, no unit) / the heat taken off */
    *o++ = '/';
    put_d(o, -g.heat_x10);           row(0u, t);
    put_t(t, g.sm_x10);              row(1u, t);   /* ACTUAL TEMP: as shown, follows the offset */
    put_d(t, g.cfg.ofs_x10);         row(2u, t);
    put_T(t, (uint16_t)(T_MODEL + (model() == MODEL_K5) * T_MODEL_STRIDE)); row(3u, t);
    o = put_u32(t, udiv(up_s(), 60u));
    put_T(o, T_MINUTES);
    row(4u, t);
    shift(0u, 4u, 3u);                                   /* rows start at y 3 */
    A->draw_line(A->fb, 3, 45, 124, 45, true);
    cap_T(T_HINT, 3u, 6u, false);
    cap_T(T_HINT + T_HINT_STRIDE, 63u, 6u, false);
    cap_T((uint16_t)(T_HINT + (2u + g.cfg.fahr) * T_HINT_STRIDE), 103u, 6u, false);
}

static void draw(void)
{
    char t[32];
    draw_status();
    A->display_clear();
    if (g.page == 0u)      draw_temp(t);
    else if (g.page == 1u) draw_graph(t);
    else if (g.page == 2u) draw_setup(t);
    else {                                               /* 3: first-run model choice */
        put_T(t, T_SEL1); A->print_normal(t, 20u, 0u, 2u);
        put_T(t, T_SEL2); A->print_normal(t, 20u, 0u, 4u);
    }
    A->draw_line(A->fb, 3, 0, 124, 0, true);              /* top separator */
    A->blit_full();
}

/* ---- settings --------------------------------------------------------------- */
/* (re)start everything that depends on the model */
__attribute__((noinline))
static void model_init(void)
{
    heat_reset();
    update();
    restore_resid();
    restart_view();
}

static void set_model(uint8_t m)
{
    g.cfg.model = m;
    save();
    model_init();
}

static void key_action(uint8_t key)
{
    if (key == APP_KEY_EXIT) { g.running = false; return; }
    const uint8_t p = g.page;
    if (p == 3u) {                                       /* first run: 1 = UV-K1, 2 = UV-K5 V3 */
        if ((uint8_t)(key - APP_KEY_1) > 1u) return;          /* 1 or 2 */
        set_model((uint8_t)(key - APP_KEY_1 + MODEL_K1));
        g.page = 0u;
    }
    else if (key == APP_KEY_MENU) g.page = (uint8_t)(p >= 2u ? 0u : p + 1u);
    else if (p == 2u) {                                  /* SETUP: 0 model, 1 C/F, UP/DOWN offset */
        if (key == APP_KEY_0) set_model((uint8_t)(MODEL_K1 + MODEL_K5 - g.cfg.model));
        else if (key == APP_KEY_1) { g.cfg.fahr ^= 1u; save(); }
        else if (key == APP_KEY_UP || key == APP_KEY_DOWN) {
            const int32_t v = g.cfg.ofs_x10 + (key == APP_KEY_UP ? 1 : -1);
            if (v > 50 || v < -50) return;
            g.cfg.ofs_x10 = (int8_t)v;                   /* applied at display time only */
            save();
        } else return;
    }
    else if (key == APP_KEY_STAR) { if (p) log_reset(); else reset_minmax(); }   /* * : graph / min-max */
    else if (key == APP_KEY_F && p) log_rescale();       /* # on GRAPH: interval, history kept */
    else return;
    g.dirty = true;
}

__attribute__((section(".text.entry"), used))
void app_main(const app_api_t *api)
{
    A = api;                     /* .bss is clean: the loader zeroes the overlay before the code */
    int8_t log[LOG_MAX];         /* the graph, outside the 4 KiB overlay (log_reset fills it before use) */
    g.log = log;

    A->cfg_load((uint8_t *)&g.cfg, sizeof g.cfg);
    if (g.cfg.ver != 3u || g.cfg.model > MODEL_K5) {    /* missing or foreign */
        g.cfg.ver = 3u; g.cfg.ofs_x10 = 0; g.cfg.model = 0u; g.cfg.rflag = 0u;
    }
    if (g.cfg.fahr > 1u) g.cfg.fahr = 0u;               /* field by field: keep the rest */
    if (g.cfg.iv != 10u && g.cfg.iv != 60u) g.cfg.iv = 30u;   /* anything else: 30 s */
    if (g.cfg.ofs_x10 > 50 || g.cfg.ofs_x10 < -50) g.cfg.ofs_x10 = 0;
    if (g.cfg.resid_x10 > 150 || g.cfg.resid_x10 < -150) g.cfg.rflag = 0u;
    if (g.cfg.model == 0u) g.page = 3u;                 /* first run: ask for the model */

    if (!cal_word(TS_CAL1_ADDR, &g.cal1) || !cal_word(TS_CAL2_ADDR, &g.cal2) || g.cal2 < g.cal1 + 50u) {
        g.cal1 = 938u;                                   /* typical values if missing */
        g.cal2 = 1126u;
    }

    sample();
    model_init();
    g.running = g.dirty = true;
    A->backlight_on();

    uint8_t previous = APP_KEY_INVALID;
    uint16_t repeat = 0u;
    uint32_t last = A->ticks_ms();
    while (g.running) {
        const uint8_t key = A->get_key();
        if (key == APP_KEY_SAVER)      { g.suspended = true;  previous = APP_KEY_INVALID; }
        else if (key == APP_KEY_WAKE)  { g.suspended = false; previous = APP_KEY_INVALID; g.dirty = true; g.quiet_s = 0u; }
        else if (key == APP_KEY_INVALID) previous = key;
        else if (key != previous) {
            A->backlight_on();
            g.quiet_s = 0u;
            key_action(key);
            previous = key;
            repeat = 500u;
        } else if (g.page == 2u && (key == APP_KEY_UP || key == APP_KEY_DOWN)) {
            if (repeat > TICK_MS) repeat -= TICK_MS;     /* held: auto-repeat */
            else { g.quiet_s = 0u; key_action(key); repeat = 150u; }
        }

        const uint32_t now = A->ticks_ms();
        if (now - last >= 1000u) {
            last = (now - last >= 2000u) ? now : last + 1000u;
            A->battery_sample();
            sample();
            heat_step();
            update();
            second_tick();
            g.dirty = true;
        }
        if (g.dirty && !g.suspended) { draw(); g.dirty = false; }
        A->delay_ms(TICK_MS);
        A->backlight_update();
    }
}
