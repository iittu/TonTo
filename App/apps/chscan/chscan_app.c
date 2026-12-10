/* Channel Spectrum - overlay app for the F4HWN UV-K1 / K5 V3 firmware.
 *
 * Sweeps the memory channels (all, or one scan list) and draws one RSSI bar
 * per channel, like the "spectrum channel scan" of kamilsss655's K5 firmware.
 * Up to 64 channels are shown per page; the cursor flips pages at the edges.
 *
 *   UP / DOWN   cursor (flips to the previous / next page at the ends)
 *   *           next scan list (ALL, 1 .. 24), kept across switch-off
 *   5           monitor: stay on the cursor channel with audio
 *   MENU        select the cursor channel on the VFO and leave
 *   EXIT        leave
 *
 * Limits: the demodulation is the one the radio already has (not the
 * channel's own); no division is used, so no libgcc is linked.
 * Licensed under the Apache License, Version 2.0. */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../app_api.h"

#define PAGE     64u
#define REG_30   0x30
#define REG_33   0x33
#define REG_38   0x38
#define REG_39   0x39
#define STEP_MS  3u
#define BASE_Y   38
#define BAR_H    28
#define DB_LO    (-120)
#define DB_SPAN  80
#define MON_DB   (-100)
#define LISTS    24u

static const app_api_t *A;

static struct {
    uint32_t f[PAGE];
    uint16_t ch[PAGE];
    int8_t   db[PAGE];
    uint16_t first, after, r30, r33;
    uint8_t  n, cur, sel, vhf, mon, run, prev;
} g;

static void loadFrom(uint16_t c)
{
    app_mr_channel_t t;
    g.n = 0;
    for (; c < APP_MR_COUNT && g.n < PAGE; c++) {
        const int v = A->mr(APP_MR_READ, c, &t);
        if (v < 0) continue;
        if (g.sel && v != g.sel && v != (int)APP_MR_EVERY) continue;
        g.ch[g.n] = c;
        g.f[g.n]  = t.rx_frequency;
        g.db[g.n] = -127;
        g.n++;
    }
    g.after = c;
    g.first = g.n ? g.ch[0] : 0;
    if (g.cur >= g.n) g.cur = g.n ? (uint8_t)(g.n - 1u) : 0;
}

static bool pageNext(void)
{
    if (g.after >= APP_MR_COUNT) return false;
    const uint16_t keep = g.first;
    loadFrom(g.after);
    if (!g.n) { loadFrom(keep); return false; }
    g.cur = 0;
    return true;
}

static bool pagePrev(void)
{
    uint16_t c = g.first, s = c;
    uint8_t k = 0;
    while (c && k < PAGE) {
        c--;
        const int v = A->mr(APP_MR_READ, c, NULL);
        if (v < 0) continue;
        if (g.sel && v != g.sel && v != (int)APP_MR_EVERY) continue;
        k++; s = c;
    }
    if (!k) return false;
    loadFrom(s);
    g.cur = (uint8_t)(g.n - 1u);
    return true;
}

static void tune(uint32_t f)
{
    const uint8_t v = f < 28000000u;      /* VHF below 280 MHz, else UHF LNA */
    if (v != g.vhf) {
        g.vhf = v;
        A->bk_write(REG_33, (uint16_t)((A->bk_read(REG_33) & ~0x0Cu) | (v ? 0x04u : 0x08u)));
    }
    A->bk_write(REG_38, (uint16_t)f);
    A->bk_write(REG_39, (uint16_t)(f >> 16));
    A->bk_write(REG_30, 0);
    A->bk_write(REG_30, g.r30);
}

static int8_t readDb(void)
{
    int r = A->rssi_dbm();
    if (r < -127) r = -127;
    if (r > 0) r = 0;
    return (int8_t)r;
}

static void sweep(void)
{
    for (uint8_t i = 0; i < g.n; i++) {
        tune(g.f[i]);
        A->delay_ms(STEP_MS);
        g.db[i] = readDb();
    }
}

static void monitor(void)
{
    tune(g.f[g.cur]);
    A->audio_path(true);
    A->delay_ms(40);
    g.db[g.cur] = readDb();
    A->set_af(g.db[g.cur] >= MON_DB ? APP_AF_FM : APP_AF_MUTE);
}

static void monOff(void)
{
    g.mon = 0;
    A->set_af(APP_AF_MUTE);
    A->audio_path(false);
}

static char *txt(char *o, const char *s) { while (*s) *o++ = *s++; return o; }

static char *pad5(char *o, uint32_t v)
{
    static const uint16_t p[5] = { 10000, 1000, 100, 10, 1 };
    for (uint8_t i = 0; i < 5; i++) {
        char d = '0';
        while (v >= p[i]) { v -= p[i]; d++; }
        *o++ = d;
    }
    return o;
}

static void tiny(const char *s, uint8_t x, uint8_t y) { A->print_tiny(s, x, y, false, true); }

static void draw(void)
{
    app_fb_t fb = A->fb;
    char s[34], *o;
    app_mr_channel_t t;

    A->display_clear();
    A->status_clear();
    A->print_tiny("CHANNEL SPECTRUM", 2, 1, true, true);

    if (!g.n) { tiny("NO CHANNELS IN LIST", 0, 20); return; }

    const uint8_t sh = g.n > 32 ? 1 : g.n > 16 ? 2 : g.n > 8 ? 3 : 4;
    const uint8_t bw = (uint8_t)(1u << sh);
    int8_t best = -128;
    uint8_t bi = 0;

    A->draw_line(fb, 0, BASE_Y + 1, 127, BASE_Y + 1, true);
    for (uint8_t i = 0; i < g.n; i++) {
        int h = g.db[i] - DB_LO;
        if (h < 0) h = 0;
        if (h > DB_SPAN) h = DB_SPAN;
        h = (h * 23) >> 6;
        if (h > BAR_H) h = BAR_H;
        if (g.db[i] > best) { best = g.db[i]; bi = i; }
        if (!h) continue;
        const int x = i << sh, w = bw > 2 ? bw - 1 : bw;
        for (int k = 0; k < w; k++)
            A->draw_line(fb, x + k, BASE_Y - h + 1, x + k, BASE_Y, true);
    }
    {
        const int x = g.cur << sh;
        A->draw_line(fb, x, BASE_Y + 3, x + bw - 1, BASE_Y + 3, true);
        A->draw_line(fb, x, BASE_Y + 4, x + bw - 1, BASE_Y + 4, true);
    }

    /* row 1: cursor channel, name and level */
    t.name[0] = 0;
    A->mr(APP_MR_READ, g.ch[g.cur], &t);
    o = txt(s, "M");
    o = A->append_u32(o, (uint32_t)g.ch[g.cur] + 1u);
    *o++ = ' ';
    o = txt(o, t.name);
    *o = 0;
    tiny(s, 0, 0);
    o = A->append_i32(s, g.db[g.cur]);
    o = txt(o, "dB");
    *o = 0;
    tiny(s, 104, 0);

    /* row 2: cursor frequency and the strongest channel of the page */
    {
        const uint64_t qr = A->uidivmod(g.f[g.cur], 100000u);
        o = A->append_u32(s, (uint32_t)qr);
        *o++ = '.';
        o = pad5(o, (uint32_t)(qr >> 32));
        *o = 0;
        tiny(s, 0, 44);
        o = txt(s, "PK M");
        o = A->append_u32(o, (uint32_t)g.ch[bi] + 1u);
        *o++ = ' ';
        o = A->append_i32(o, best);
        *o = 0;
        tiny(s, 80, 44);
    }

    /* row 3: scan list and keys */
    o = txt(s, "L:");
    if (g.sel) {
        char nm[5];
        if (A->mr(APP_MR_LIST_NAME, g.sel, nm) > 0) o = txt(o, nm);
        else o = A->append_u32(o, g.sel);
    } else o = txt(o, "ALL");
    o = txt(o, g.mon ? " MON" : "");
    *o = 0;
    tiny(s, 0, 50);
    tiny("*LIST 5MON MENU:GO", 56, 50);
}

static void keys(void)
{
    const uint8_t k = A->get_key();
    const bool edge = k != g.prev;
    g.prev = k;
    if (k == APP_KEY_INVALID) return;
    A->backlight_on();

    const int8_t d = A->nav_dir(k);
    if (d) {
        if (d > 0) {
            if (g.cur + 1u < g.n) g.cur++; else pageNext();
        } else {
            if (g.cur) g.cur--; else pagePrev();
        }
        return;
    }
    if (!edge) return;
    if (k == APP_KEY_EXIT) g.run = 0;
    else if (k == APP_KEY_MENU && g.n) {
        A->mr(APP_MR_STAGE, g.ch[g.cur], NULL);
        g.run = 0;
    } else if (k == APP_KEY_5 && g.n) {
        if (g.mon) monOff(); else g.mon = 1;
    } else if (k == APP_KEY_STAR) {
        g.sel = g.sel >= LISTS ? 0 : (uint8_t)(g.sel + 1u);
        g.cur = 0;
        loadFrom(0);
        A->cfg_save(&g.sel, 1);
    }
}

__attribute__((section(".text.entry"), used))
void app_main(const app_api_t *api)
{
    A = api;
    g.vhf = 0xFF;
    g.prev = APP_KEY_INVALID;
    A->cfg_load(&g.sel, 1);
    if (g.sel > LISTS) g.sel = 0;

    g.r33 = A->bk_read(REG_33);
    A->tones_off_rx();
    g.r30 = A->bk_read(REG_30);
    A->backlight_on();
    loadFrom(0);

    g.run = 1;
    while (g.run) {
        if (g.mon && g.n) monitor(); else sweep();
        keys();
        draw();
        A->blit_status();
        A->blit_full();
        A->battery_sample();
        A->backlight_update();
    }

    if (g.mon) monOff();
    A->set_af(APP_AF_MUTE);
    A->audio_path(false);
    A->bk_write(REG_33, g.r33);
}
