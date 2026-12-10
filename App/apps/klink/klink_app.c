/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KLink - the link to the stations around, for KChat, F4HWN overlay app.
 *
 * Lists the stations heard on the frequency (any KChat or KLink frame): how long ago, their
 * battery and the signal both ways. PING asks every station (or one) for a PONG: its battery and
 * the signal it heard the PING with. A station in detail: the signal now, best and worst both
 * ways (and in S units), how many PINGs it answered, its battery, when last heard.
 * Frames as KChat's (36 words, 72 bytes, the modem's CRC): 0-1 "K3", 2 type (4 PING, 5 PONG,
 * any other KChat frame only updates the list) + flags (0x20 no answer, 0x40 sent 25 kHz),
 * 3 id, 4-9 from, 10-15 to (zeros: everyone), 16-17 a PONG's battery % + 1 and -dBm + 1.
 * KLink answers PINGs too (to everyone: in one of 16 slots; to it: at once).
 * Keys: F turns the action round (PING ALL, PING <the selected>, OPEN, SETTINGS), MENU does it,
 * UP / DOWN choose, EXIT quits (or goes back).
 */
#include "klink.h"                       /* the state, shared with the screens */

static const app_api_t *api_;
#define A api_
static state_t *G;
#define g (*G)
static const uint16_t AUTO_S[6] = { 0, 15, 30, 60, 120, 300 };

static const uint8_t SAVED_REGS[8] = { 0x43, 0x58, 0x59, 0x5C, 0x5D, 0x5E, 0x70, 0x72 };

static uint32_t now(void) { return A->ticks_ms(); }
static bool due(uint32_t t) { return (int32_t)(now() - t) >= 0; }
static void copy(char *d, const char *s, uint8_t n) { while (n--) *d++ = *s++; }
static void zero(void *p, uint16_t n) { uint8_t *b = p; while (n--) *b++ = 0; }
static bool same(const char *a, const char *b) { for (uint8_t i = 0; i < CALL; i++) if (a[i] != b[i]) return false; return true; }
static uint8_t slen(const char *s, uint8_t max) { uint8_t n = 0; while (n < max && s[n]) n++; return n; }
/* ---- the FSK modem, as KChat drives it ---- */
static void seq(uint16_t off, uint16_t len)
{
    uint16_t s[40];
    A->asset_read(off, s, len);
    for (const uint16_t *w = s; w < s + len / 2u; w += 2) {
        if (w[0] == SEQ_DELAY) A->delay_ms(w[1]);
        else A->bk_write((uint8_t)w[0], w[1]);
    }
}
#define SEQ(name) seq(name, name##_LEN)
static void rx_start(void) { SEQ(SEQ_SETUP); SEQ(SEQ_RX); g.rxn = 0; }
static bool bw_wide(void) { return (A->bk_read(0x43) & 0x70u) == 0x20u; }

static bool xmit(uint8_t type, uint8_t id, const char *to, const uint8_t *two)
{
    if (A->tx_state()) return false;
    uint16_t w[WORDS];
    uint8_t *p = (uint8_t *)w;
    zero(w, sizeof w);
    p[0] = 'K'; p[1] = '3'; p[3] = id;
    copy((char *)p + 4, g.cfg.me, CALL);
    if (to) copy((char *)p + 10, to, CALL);
    if (two) { p[16] = two[0]; p[17] = two[1]; }
    SEQ(SEQ_SETUP);
    A->tx_set_params();
    p[2] = (uint8_t)(type | (bw_wide() ? F_WIDE : 0u));
    if (!(g.cfg.flags & 8u)) A->bk_write(0x33, A->bk_read(0x33) | 1u);   /* red LED (tx_end clears it) */
    SEQ(SEQ_TX_LOAD);
    for (uint8_t i = 0; i < WORDS; i++) A->bk_write(0x5F, w[i]);
    SEQ(SEQ_TX_GO);
    for (uint8_t t = 200; t && !(A->bk_read(0x0C) & 1u); t--) A->delay_ms(5);
    SEQ(SEQ_TX_END); SEQ(SEQ_RESET);                     /* PA off, then the modem reset (as KChat: 16 bytes of assets less) */
    A->tx_end();
    rx_start();
    return true;
}

/* a station to the front of the list (new or not); the oldest goes when it is full */
/* ORDER first heard: a station keeps its place, a new one goes to the end (full: the one heard
   longest ago goes) - the list stands still */
static st_t *station(const char *call)
{
    uint8_t i = 0;
    while (i < g.n && !same(g.s[i].call, call)) i++;
    st_t e;
    if (g.cfg.flags & 0x20u) {
        if (i < g.n) return &g.s[i];
        if (g.n == STATIONS) {
            uint8_t o = 0;
            for (uint8_t k = 1; k < g.n; k++) if ((int32_t)(g.s[k].t - g.s[o].t) < 0) o = k;
            for (; o + 1u < g.n; o++) copy((char *)&g.s[o], (char *)&g.s[o + 1], sizeof e);
            g.n--;
        }
        st_t *n = &g.s[g.n++];
        zero(n, sizeof e); copy(n->call, call, CALL); n->bat = 0xFF;
        return n;
    }
    if (i < g.n) copy((char *)&e, (char *)&g.s[i], sizeof e);
    else {
        zero(&e, sizeof e); copy(e.call, call, CALL); e.bat = 0xFF;
        if (g.n < STATIONS) g.n++; else i--;
    }
    for (; i; i--) copy((char *)&g.s[i], (char *)&g.s[i - 1], sizeof e);
    copy((char *)&g.s[0], (char *)&e, sizeof e);
    return &g.s[0];
}
static void minmax(uint8_t *last, uint8_t *best, uint8_t *worst, uint8_t r)   /* -dBm: smaller is better */
{
    *last = r;
    if (!*best || r < *best) *best = r;
    if (r > *worst) *worst = r;
}

static void got(void)
{
    const uint8_t *p = (const uint8_t *)g.rx;
    const char *from = (const char *)p + 4, *to = (const char *)p + 10;
    if (g.rx[0] != ('K' | '3' << 8) || !from[0]) return;
    if (p[48]) {                                         /* through a relay (our own frame too) */
        copy(g.relay, (const char *)p + 49, CALL); g.relay_t = now();
        char *o = g.via; copy(o, "VIA ", 4); o += 4;     /* VIA LZ0RL -95, written here: the screens have no room */
        for (uint8_t k = 0; k < CALL && g.relay[k]; k++) *o++ = g.relay[k];
        *o++ = ' '; *o++ = '-'; *A->append_u32(o, g.rssi) = 0;
    }
    if (same(from, g.cfg.me)) return;
    const uint8_t type = p[2] & 0x0Fu;
    g.wrongbw = !(p[2] & F_WIDE) != !bw_wide();
    char sel[CALL];                                      /* the selected station stays selected */
    copy(sel, g.n ? g.s[g.sel].call : from, CALL);
    st_t *e = station(from);
    e->t = now(); if (e->frames < 255u) e->frames++;
    e->via &= 1u;                                        /* heard: it counts again */
    if (!p[48]) { e->via = 0; minmax(&e->in, &e->in_best, &e->in_worst, g.rssi); }   /* heard directly */
    else if (!e->in) e->via = 1;                         /* only through the relay (its signal is the relay's: not kept) */
    const bool tome = same(to, g.cfg.me);
    if (type == K_PONG && tome && (uint8_t)(g.id - p[3]) <= (uint8_t)(g.id - g.round)) {   /* an answer to our last
                                                            round: its PING or a follow-up - also after the early stop */
        e->bat = (uint8_t)(p[16] - 1u);
        minmax(&e->out, &e->out_best, &e->out_worst, (uint8_t)(p[17] - 1u));
        if (e->pid != g.round) { e->pid = g.round; if (e->sent < 255u) e->sent++; }   /* not in the list when it went */
        if (e->ans != g.round) { e->ans = g.round; if (e->answered < e->sent) e->answered++; }
        if (p[3] == g.id && ++g.got >= g.need) g.wait = false;   /* all the asked ones answered: stop waiting */
    }
    if (type == K_PING && !to[0]) g.other_ping = now();  /* another KLink asks everyone: our AUTO PING waits */
    if (type == K_PING && (tome || !to[0]) && !g.pong_on && !(g.cfg.flags & 0x10u) && g.cfg.me[0]) {   /* a PING to us: answer
                                                            (unless ANSWER PINGS is off) */
        g.pong_on = true; g.pong_id = p[3]; copy(g.pong_to, from, CALL);
        g.pong_txt[0] = (uint8_t)(A->sys_battery_percent(*A->sys_battery_voltage) + 1u);
        g.pong_txt[1] = (uint8_t)(g.rssi + 1u);
        g.pong_at = now() + 150u + (tome ? 0u : (A->rand32() & 15u) * SLOT_MS);
        g.pong_fl = tome || p[48] ? 0u : 0x80u;          /* heard directly (to everyone): the pinger hears our PONG
                                                            too - a relay needs not repeat it; a follow-up (to us)
                                                            goes without */
    }
    uint8_t i = 0;
    while (i < g.n && !same(g.s[i].call, sel)) i++;
    if (i < g.n) g.sel = i;
    else if (g.scr == SCR_DETAIL) { g.scr = SCR_LIST; g.sel = 0; }   /* the open one fell off a full list */
    g.dirty = true;
}

static void rx_poll(void)
{
    while (A->bk_read(0x0C) & 1u) {
        A->bk_write(0x02, 0);
        const uint16_t st = A->bk_read(0x02);
        if (st & 0x3000u) {
            if (!g.rxn) g.rssi = (uint8_t)-A->rssi_dbm();
            g.rx_t = now();                              /* words came: the frame goes on */
            uint8_t k = (st & 0x2000u) ? WORDS : 4u;
            while (k-- && g.rxn < WORDS) g.rx[g.rxn++] = A->bk_read(0x5F);
        }
        if (g.rxn >= WORDS) {
            if (!(A->bk_read(0x0B) & 0x10u)) { g.n_ok++; got(); } else g.n_bad++;
            rx_start();
        }
    }
}

/* a PING: to everyone (one 0xFF), or to station `one` */
/* follow: a follow-up of the round (one station that did not answer, asked once more: it counts
   in the same round, not as another PING) */
static void draw(void);
static void ping_go(uint8_t one, bool follow)
{
    const char *to = one == 0xFF ? 0 : g.s[one].call;
    g.got = 0; g.need = 0xFF;
    g.wait = true; g.blink = 1; g.wait_until = now() + (one == 0xFF ? WAIT_ALL : WAIT_ONE); draw();   /* PINGING... (and WAIT) from the press, while it goes out */
    if (!xmit(K_PING | F_NOACK, ++g.id, to, 0)) { g.wait = false; g.dirty = true; return; }
    uint8_t live = 0;                                    /* the listed ones still answering: all of them in - stop waiting */
    for (uint8_t i = 0; i < g.n; i++) {
        st_t *e = &g.s[i];
        if (!follow) {
            if (e->pid == g.round && e->ans != g.round && !SILENT(e)) e->via += 2u;   /* asked in the last round, silent */
            if ((one == 0xFF || i == one) && e->sent < 255u) { e->sent++; e->pid = g.id; }   /* the PING counts for the
                                                            listed ones it went to */
        }
        if (!SILENT(e)) live++;
    }
    if (!follow) { g.round = g.id; g.follow = true; }
    g.need = one != 0xFF ? 1u : live ? live : 0xFF;
    g.wait = true; g.wait_until = now() + (one == 0xFF ? WAIT_ALL : WAIT_ONE) + (g.relay[0] ? RELAY_MS : 0u);
    const uint8_t a = g.cfg.flags & 7u;
    if (a) g.auto_at = now() + AUTO_S[a] * 1000u + (A->rand32() & 4095u);   /* a PING (any) starts the count again;
                                                            0-4 s more at random: two KLinks that once met do not
                                                            stay in step and meet at every PING */
    g.dirty = true;
}

static void ping(uint8_t one) { if (!g.wait && !g.follow && g.cfg.me[0]) ping_go(one, false); }

/* after a round's wait: each station it went to that did not answer is asked once more, on its own
   (a PONG lost in a collision or to noise) - the round is complete then */
static void follow_up(void)
{
    for (uint8_t i = 0; i < g.n; i++) {
        st_t *e = &g.s[i];
        if (e->pid == g.round && e->ans != g.round && e->fol != g.round && !SILENT(e)) { e->fol = g.round; ping_go(i, true); return; }   /* (a
                                                            station silent for three rounds is not asked on its own any more:
                                                            a PING to everyone still reaches it, and any frame from it counts again) */
    }
    g.follow = false; g.dirty = true;
}

/* ---- the screens: code blobs in the assets - a helper library and one of two parts behind it (the first two
   screens; the settings and the callsign) - copied into the stack and moved to where they run. Two parts,
   not one blob: on a radio the firmware has used up to 0.8 KiB of the stack before the app starts, and the
   whole of the screens (3 KiB) went over its end from the Apps menu */
static void draw(void)
{
    static const uint16_t off[2] = { BLOB_A, BLOB_B }, len[2] = { BLOB_A_LEN, BLOB_B_LEN };
    uint32_t code[(BLOB_MAX + 3u) / 4u];
    uint8_t *b = (uint8_t *)code;
    const uint8_t k = g.scr >> 1;                        /* screens 0 1: part A; 2 3: part B */
    const uint16_t n = len[k];
    A->asset_read(BLOB_LIB, code, BLOB_LIB_LEN);         /* the helpers, then the part behind them */
    A->asset_read(off[k], b + BLOB_LIB_LEN, n);
    const uint16_t *r = (const uint16_t *)(b + BLOB_LIB_LEN + n - 2u);   /* its absolute addresses, from the end */
    for (uint16_t i = *r; i; i--) *(uint32_t *)(b + *--r) += (uint32_t)b;
    ((blob_t)((uintptr_t)(b + BLOB_LIB_LEN) | 1u))(A, G);
}

/* ---- keys ---- */
static void type_key(uint8_t key)                        /* multi-tap (ABC): the letters, then the digit; 123: the digit */
{
    char k[KEYMAP_STRIDE];
    A->asset_read((uint16_t)(KEYMAP + key * KEYMAP_STRIDE), k, KEYMAP_STRIDE);
    if (g.mode) k[0] = (char)('0' + key), k[1] = 0;
    if (!g.mode && key == g.tap_key && !due(g.tap_t + 1000u) && g.len) {
        if (++g.tap_i >= slen(k, KEYMAP_STRIDE)) g.tap_i = 0;
        g.len--;
    } else { if (g.len >= CALL) return; g.tap_i = 0; }
    g.line[g.len++] = k[g.tap_i];
    g.tap_key = g.mode ? 0xFF : key; g.tap_t = now(); g.moment = 0;
}
static void key_press(uint8_t key)
{
    g.dirty = true;
    if (g.scr == SCR_EDIT) {
        if (key <= APP_KEY_9) type_key(key);
        else if (key == APP_KEY_F && g.len) { g.len--; g.tap_key = 0xFF; g.moment = 1; g.moment_t = now(); }   /* [F] DELETE */
        else if (key == APP_KEY_STAR) { g.mode ^= 1u; g.tap_key = 0xFF; g.moment = 2; g.moment_t = now(); }    /* [*] the mode */
        else if (key == APP_KEY_MENU && g.len) { zero(g.cfg.me, CALL); copy(g.cfg.me, g.line, g.len); A->cfg_save((const uint8_t *)&g.cfg, sizeof g.cfg); g.scr = SCR_SET; }
        else if (key == APP_KEY_EXIT) { if (g.cfg.me[0]) g.scr = SCR_SET; else g.running = false; }   /* no callsign
                                                            yet (the first start): KLink cannot work without one */
        return;
    }
    if (g.scr == SCR_SET) {
        if (key == APP_KEY_UP && g.setsel) g.setsel--;
        else if (key == APP_KEY_DOWN && g.setsel < 5u) g.setsel++;
        else if (key == APP_KEY_EXIT) g.scr = SCR_LIST;
        else if (key == APP_KEY_MENU) {
            uint8_t *f = &g.cfg.flags;
            if (g.setsel == 0) { g.len = slen(g.cfg.me, CALL); copy(g.line, g.cfg.me, g.len); g.tap_key = 0xFF; g.mode = 0; g.moment = 0; g.scr = SCR_EDIT; return; }
            if (g.setsel == 1) { *f = (uint8_t)((*f & ~7u) | ((*f & 7u) == 5u ? 0u : (*f & 7u) + 1u)); if (*f & 7u) g.auto_at = now() + AUTO_S[*f & 7u] * 1000u + (A->rand32() & 4095u); }
            else if (g.setsel == 2) *f ^= 0x10u;              /* ANSWER PINGS */
            else if (g.setsel == 3) *f ^= 8u;                 /* LED */
            else if (g.setsel == 4) *f ^= 0x20u;              /* ORDER */
            else if (g.setsel == 5) { g.n = 0; g.sel = 0; g.act = ACT_ALL; }   /* CLEAR LIST */
            A->cfg_save((const uint8_t *)&g.cfg, sizeof g.cfg);
        }
        return;
    }
    if (g.scr == SCR_DETAIL) {
        if (key == APP_KEY_MENU) ping(g.sel);
        else if (key == APP_KEY_EXIT) g.scr = SCR_LIST;
        return;
    }
    switch (key) {                                       /* the list */
    case APP_KEY_UP: if (g.sel) g.sel--; break;
    case APP_KEY_DOWN: if (g.sel + 1u < g.n) g.sel++; break;
    case APP_KEY_F:                                      /* PING ALL, OPEN (when a station is listed), SETTINGS */
        g.act = g.act == ACT_SET ? ACT_ALL : (uint8_t)(g.act + 1u);
        if (!g.n && g.act == ACT_OPEN) g.act = ACT_SET;
        break;
    case APP_KEY_MENU:
        if (g.act == ACT_ALL) ping(0xFF);
        else if (g.act == ACT_OPEN) g.scr = SCR_DETAIL;
        else { g.scr = SCR_SET; g.setsel = 0; }
        break;
    case APP_KEY_EXIT: g.running = false; break;
    default: break;
    }
}

__attribute__((section(".text.entry"), used))
void app_main(const app_api_t *api)
{
    A = api;
    state_t st;
    G = &st;
    zero(&st, sizeof st);
    A->cfg_load((uint8_t *)&g.cfg, sizeof g.cfg);
    if (g.cfg.ver != 1u) { zero(&g.cfg, sizeof g.cfg); g.cfg.ver = 1u; }
    g.cfg.flags &= (uint8_t)~7u;                         /* AUTO PING starts off every time */
    if (!g.cfg.me[0]) {                                  /* the boot message's callsign */
        char c[CALL + 2];
        A->boot_callsign(c, sizeof c);
        copy(g.cfg.me, c, slen(c, CALL));
    }
    {                                                    /* the frequency, as 434.500 */
        const uint64_t r = A->uidivmod((uint32_t)A->uidivmod(A->rx_freq(), 100u), 1000u);
        char *dot = A->append_u32(g.freq, (uint32_t)r);
        A->append_u32(dot, (uint32_t)(r >> 32) + 1000u); *dot = '.';
    }
    g.id = (uint8_t)A->rand32();
    for (uint8_t i = 0; i < 8; i++) g.saved[i] = A->bk_read(SAVED_REGS[i]);
    rx_start();
    A->backlight_on();
    g.running = true; g.dirty = true;
    if (!g.cfg.me[0]) { g.scr = SCR_EDIT; g.len = 0; g.tap_key = 0xFF; }   /* no callsign: ask for it */
    uint8_t prev = A->get_key();                         /* the key that launched the app is no press */
    while (g.running) {
        const uint8_t k = A->get_key();
        if (k != prev && k < APP_KEY_INVALID) key_press(k);
        prev = k;
        rx_poll();
        if (g.rxn && due(g.rx_t + 200u)) { g.n_lost++; rx_start(); }   /* no words for 200 ms (a frame brings 4 every
                                                            53 ms): a false sync on noise - re-arm at once */
        if (g.wait && due(g.wait_until) && !g.rxn) { g.wait = false; g.dirty = true; }
        if (g.follow && !g.wait && !g.rxn && !g.pong_on) follow_up();   /* the ones that did not answer, once more */
        if (g.pong_on && due(g.pong_at)) {               /* our PONG, not over a frame coming in */
            if (g.rxn) g.pong_at += 100u;
            else { g.pong_on = false; xmit(K_PONG | F_NOACK | g.pong_fl, g.pong_id, g.pong_to, g.pong_txt); }
        }
        if (g.relay[0] && due(g.relay_t + 300000u)) g.relay[0] = 0;   /* no relayed frame for 5 minutes: the relay is gone,
                                                            the waits as without one (1.9 kept it until a restart) */
        if ((g.cfg.flags & 7u) && !g.wait && !g.follow && due(g.auto_at) && !g.rxn && g.cfg.me[0]) {
            if (g.other_ping && !due(g.other_ping + WAIT_ALL + RELAY_MS)) g.auto_at = g.other_ping + WAIT_ALL + RELAY_MS + (A->rand32() & 4095u);   /* not
                                                            over another's answers: each radio holds one at a time */
            else ping(0xFF);
        }
        const bool led = !(g.cfg.flags & 8u) && g.rxn;
        if (led != g.ledg) { g.ledg = led; A->led(led); }
        if ((g.moment && due(g.moment_t + 1000u)) || (g.tap_key != 0xFF && due(g.tap_t + 1000u))) { g.moment = 0; g.tap_key = 0xFF; g.dirty = true; }
        const uint8_t ph = (uint8_t)((now() >> 9) & 1u);
        if (ph != g.blink) { g.blink = ph; g.dirty = true; }   /* the times and the counts go on */
        if (g.dirty && !g.rxn) { g.dirty = false; draw(); }
        A->delay_ms(10);
        A->backlight_update();
    }
    SEQ(SEQ_RESET);
    A->led(false);
    for (uint8_t i = 0; i < 8; i++) A->bk_write(SAVED_REGS[i], g.saved[i]);
}
