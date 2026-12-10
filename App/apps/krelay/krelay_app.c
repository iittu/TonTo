/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KRelay - a relay (digipeater) for KChat and KLink, F4HWN overlay app.
 *
 * A radio left high up with KRelay open: every KChat / KLink frame it hears directly goes out
 * once more on the same frequency (after a pause by its SLOT: two relays in reach of the same
 * stations get different slots, so their copies never meet), so two stations that do not hear each other can talk through
 * it. One hop: a frame already relayed is never relayed again. The frame is sent as it came, with
 * byte 48 set to 1 and the relay's callsign in 49-54 (receivers that know may say "via").
 * Safe on its own: each frame heard goes out once (a sender's retry again); a pause of 0.2-0.5 s at random and
 * never over a frame coming in; a frame that could not go within 3 s is dropped; TX LIMIT caps its
 * share of the air; MIN BATTERY stops it on a low battery; the receiver is set up again after
 * 2 minutes without a frame; a false sync on noise is dropped after 200 ms.
 * Keys: F turns the action round (STATIONS, SETTINGS), MENU does it, UP / DOWN choose, EXIT quits
 * (or goes back).
 */
#include "krelay.h"                      /* the state, shared with the screens */

static const app_api_t *api_;
#define A api_
static state_t *G;
#define g (*G)

static const uint8_t SAVED_REGS[8] = { 0x43, 0x58, 0x59, 0x5C, 0x5D, 0x5E, 0x70, 0x72 };
static const uint8_t MINBAT[4] = { 0, 20, 30, 40 }, LIMIT[4] = { 100, 20, 40, 60 };

static uint32_t now(void) { return A->ticks_ms(); }
static bool due(uint32_t t) { return (int32_t)(now() - t) >= 0; }
static void copy(char *d, const char *s, uint8_t n) { while (n--) *d++ = *s++; }
static void zero(void *p, uint16_t n) { uint8_t *b = p; while (n--) *b++ = 0; }
static bool same(const char *a, const char *b) { for (uint8_t i = 0; i < CALL; i++) if (a[i] != b[i]) return false; return true; }
static uint8_t slen(const char *s, uint8_t max) { uint8_t n = 0; while (n < max && s[n]) n++; return n; }

/* every newly pressed key goes into a small queue: also while a frame goes out (0.6 s) */
static void poll_keys(void)
{
    const uint8_t k = A->get_key();
    if (k != g.kprev && k < APP_KEY_INVALID && g.kn < sizeof g.kq) g.kq[g.kn++] = k;
    g.kprev = k;
}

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

/* a frame out as it is, but for the bandwidth flag (this radio's own) */
static void xmit(uint16_t *w)
{
    uint8_t *p = (uint8_t *)w;
    const uint32_t t0 = now();
    SEQ(SEQ_SETUP);
    A->tx_set_params();
    p[2] = (uint8_t)((p[2] & ~F_WIDE) | (bw_wide() ? F_WIDE : 0u));
    if (!(g.cfg.flags & 0x40u)) A->bk_write(0x33, A->bk_read(0x33) | 1u);   /* red LED (tx_end clears it) */
    SEQ(SEQ_TX_LOAD);
    for (uint8_t i = 0; i < WORDS; i++) A->bk_write(0x5F, w[i]);
    SEQ(SEQ_TX_GO);
    for (uint8_t t = 200; t && !(A->bk_read(0x0C) & 1u); t--) { A->delay_ms(5); poll_keys(); }   /* at most 1 s on the air */
    SEQ(SEQ_TX_END);
    A->tx_end();
    rx_start();
    g.tx_ms += now() - t0;
}

/* a station to the front of the list (new or not); the oldest goes when it is full */
static st_t *station(const char *call)
{
    uint8_t i = 0;
    while (i < g.n && !same(g.s[i].call, call)) i++;
    st_t e;
    if (i < g.n) copy((char *)&e, (char *)&g.s[i], sizeof e);
    else { zero(&e, sizeof e); copy(e.call, call, CALL); if (g.n < STATIONS) g.n++; else i--; }
    for (; i; i--) copy((char *)&g.s[i], (char *)&g.s[i - 1], sizeof e);
    copy((char *)&g.s[0], (char *)&e, sizeof e);
    return &g.s[0];
}

static void got(void)
{
    uint8_t *p = (uint8_t *)g.rx;
    const char *from = (const char *)p + 4;
    if (g.rx[0] != ('K' | '3' << 8) || !from[0] || same(from, g.cfg.me)) return;
    g.last_rx = now();
    if (p[B_RELAYED]) return;                            /* relayed already: one hop only */
    const uint8_t type = p[2] & 0x0Fu;
    if (type < K_TEXT || type > K_PONG) return;
    char sel[CALL];                                      /* the selected station stays selected */
    copy(sel, g.n ? g.s[g.sel].call : from, CALL);
    st_t *e = station(from);
    e->t = now(); e->rssi = g.rssi;
    uint8_t i = 0;
    while (i < g.n && !same(g.s[i].call, sel)) i++;
    if (i < g.n) g.sel = i;
    g.dirty = true;
    if (g.why) return;                                   /* off / low battery / limit */
    if (type == K_ACK || type == K_PONG)                 /* the addressee answers a message (PING) to it that waits
                                                            here: it has it - the copy is not needed */
        for (uint8_t k = 0; k < g.qn; k++) {
            const uint8_t *f = (const uint8_t *)g.q[k].w;
            if ((f[2] & 0x0Fu) == (type == K_ACK ? K_TEXT : K_PING) && f[3] == p[3] && same((const char *)f + 10, from) && same((const char *)f + 4, (const char *)p + 10)) {
                g.qn--; copy((char *)&g.q[k], (char *)&g.q[k + 1], (uint8_t)((g.qn - k) * sizeof g.q[0]));
                break;
            }
        }
    if ((type == K_ACK || type == K_PONG) && (p[2] & 0x80u)) return;   /* an answer marked "heard directly" (KChat 3.1,
                                                            KLink 1.9): the one it answers hears it too - not repeated
                                                            (the station list is kept up to date all the same) */
    seen_t *old = &g.seen[0];                            /* relayed within SEEN_MS (1.5 s)? then not again */
    for (uint8_t k = 0; k < SEEN; k++) {
        seen_t *s = &g.seen[k];
        if (s->id == p[3] && s->type == type && s->to0 == p[10] && same(s->from, from) && !due(s->t + SEEN_MS)) { g.n_dropped++; return; }
        if ((int32_t)(s->t - old->t) < 0) old = s;
    }
    if (g.qn == QUEUE) { g.n_dropped++; return; }
    copy(old->from, from, CALL); old->id = p[3]; old->type = type; old->to0 = p[10]; old->t = now();
    q_t *q = &g.q[g.qn++];
    copy((char *)q->w, (char *)g.rx, sizeof q->w);
    uint8_t *f = (uint8_t *)q->w;
    f[B_RELAYED] = 1; copy((char *)f + B_RELAYED + 1, g.cfg.me, CALL);
    q->t0 = now(); q->at = now() + (CF_RELAY(g.cfg.flags) ? 900u : 200u) + (A->rand32() & 255u) + (g.qn > 1u ? 700u : 0u)
            + ((type == K_TEXT || type == K_PING) && p[10] ? 900u : 0u);   /* to one station: its ACK (PONG) comes at once -
                                                            let it pass first (a frame's first words come 0.12 s in: we
                                                            would start over it, deaf to it); heard: no copy (above) */
                                                         /* SLOT 1: 0.2-0.5 s, SLOT 2: 0.9-1.2 s (a second relay in reach
                                                            of the same stations: their copies never meet); behind another */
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

/* the first frame waiting: out when its time came and nothing comes in; too old: dropped */
static void send_next(void)
{
    q_t *q = &g.q[0];
    if (due(q->t0 + STALE_MS) || g.why || A->tx_state()) g.n_dropped++;   /* (too late, not relaying, or the radio does not
                                                            allow transmitting here: nothing goes out) */
    else {
        xmit(q->w);
        g.n_relayed++;
        const uint8_t *f = (const uint8_t *)q->w;
        for (uint8_t k = RECENT - 1u; k; k--) copy((char *)&g.rec[k], (char *)&g.rec[k - 1], sizeof g.rec[0]);
        copy(g.rec[0].from, (const char *)f + 4, CALL); copy(g.rec[0].to, (const char *)f + 10, CALL);
        g.rec[0].type = f[2] & 0x0Fu; g.rec[0].t = now();
        if (g.nrec < RECENT) g.nrec++;
        for (uint8_t k = 0; k < g.n; k++) if (same(g.s[k].call, (const char *)f + 4)) { if (g.s[k].n < 255u) g.s[k].n++; break; }
        if (!(g.cfg.flags & 0x80u)) A->backlight_on();
    }
    g.qn--;
    for (uint8_t k = 0; k < g.qn; k++) copy((char *)&g.q[k], (char *)&g.q[k + 1], sizeof g.q[0]);
    g.dirty = true;
}

/* why it does not relay now: RELAY OFF, a low battery (5 % over the line to start again), or its
   share of this minute's air used up */
static void check(void)
{
    const uint8_t pct = A->sys_battery_percent(*A->sys_battery_voltage), mb = MINBAT[CF_MINBAT(g.cfg.flags)];
    uint8_t why = 0;
    if (CF_RELAY(g.cfg.flags) == 2u || !g.cfg.me[0]) why = 1;   /* (no callsign yet: OFF, it relays nothing) */
    else if (mb && pct < mb + (g.why == 2u ? 5u : 0u)) why = 2;
    else if (g.tx_ms * 100u > LIMIT[CF_LIMIT(g.cfg.flags)] * 60000u) why = 3;
    if (why != g.why) { g.why = why; g.dirty = true; }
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
    A->backlight_on();                                   /* a key: always light */
    if (g.scr == SCR_EDIT) {
        if (key <= APP_KEY_9) type_key(key);
        else if (key == APP_KEY_F && g.len) { g.len--; g.tap_key = 0xFF; g.moment = 1; g.moment_t = now(); }   /* [F] DELETE */
        else if (key == APP_KEY_STAR) { g.mode ^= 1u; g.tap_key = 0xFF; g.moment = 2; g.moment_t = now(); }    /* [*] the mode */
        else if (key == APP_KEY_MENU && g.len) { zero(g.cfg.me, CALL); copy(g.cfg.me, g.line, g.len); A->cfg_save((const uint8_t *)&g.cfg, sizeof g.cfg); g.scr = SCR_SET; }
        else if (key == APP_KEY_EXIT) { if (g.cfg.me[0]) g.scr = SCR_SET; else g.running = false; }   /* no callsign
                                                            yet (the first start): KRelay cannot work without one */
        return;
    }
    if (g.scr == SCR_SET) {
        if (key == APP_KEY_UP && g.setsel) g.setsel--;
        else if (key == APP_KEY_DOWN && g.setsel < 5u) g.setsel++;
        else if (key == APP_KEY_EXIT) g.scr = SCR_MAIN;
        else if (key == APP_KEY_MENU) {
            uint8_t *f = &g.cfg.flags;
            switch (g.setsel) {
            case 0: g.len = slen(g.cfg.me, CALL); copy(g.line, g.cfg.me, g.len); g.tap_key = 0xFF; g.mode = 0; g.moment = 0; g.scr = SCR_EDIT; return;
            case 1: *f = (uint8_t)((*f & ~3u) | (CF_RELAY(*f) == 2u ? 0u : CF_RELAY(*f) + 1u)); break;   /* RELAY SLOT 1, SLOT 2, OFF */
            case 2: *f = (uint8_t)(*f + 4u); if (CF_MINBAT(*f) == 0u) *f = (uint8_t)(*f - 0x10u); break;   /* MIN BATTERY, round */
            case 3: *f = (uint8_t)((*f & ~0x30u) | ((*f + 0x10u) & 0x30u)); break;   /* TX LIMIT, round */
            case 4: *f ^= 0x40u; break;                  /* LED */
            default: *f ^= 0x80u; break;                 /* SCREEN */
            }
            A->cfg_save((const uint8_t *)&g.cfg, sizeof g.cfg);
            check();
        }
        return;
    }
    if (g.scr == SCR_LIST) {
        if (key == APP_KEY_UP && g.sel) g.sel--;
        else if (key == APP_KEY_DOWN && g.sel + 1u < g.n) g.sel++;
        else if (key == APP_KEY_EXIT) g.scr = SCR_MAIN;
        return;
    }
    switch (key) {                                       /* the main screen */
    case APP_KEY_F: g.act ^= 1u; break;                  /* STATIONS, SETTINGS */
    case APP_KEY_MENU: if (g.act == ACT_SET) { g.scr = SCR_SET; g.setsel = 0; } else { g.scr = SCR_LIST; g.sel = 0; } break;   /* (the list from its top:
                                                            1.3 opened it where the first station heard had moved to) */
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
    for (uint8_t i = 0; i < 8; i++) g.saved[i] = A->bk_read(SAVED_REGS[i]);
    rx_start();
    A->backlight_on();
    g.running = true; g.dirty = true;
    g.minute_t = g.last_rx = now();
    if (!g.cfg.me[0]) { g.scr = SCR_EDIT; g.len = 0; g.tap_key = 0xFF; }   /* no callsign: ask for it */
    check();
    g.kprev = A->get_key();                              /* the key that launched the app is no press */
    while (g.running) {
        poll_keys();
        if (g.kn) { const uint8_t k = g.kq[0]; g.kn--; copy((char *)g.kq, (char *)g.kq + 1, g.kn); key_press(k); }
        rx_poll();
        if (g.rxn && due(g.rx_t + 200u)) { g.n_lost++; rx_start(); }   /* no words for 200 ms: noise, re-arm */
        if (g.qn && due(g.q[0].at) && !g.rxn && g.cfg.me[0]) send_next();   /* never over a frame coming in */
        if (!g.rxn && due(g.last_rx + 120000u)) { rx_start(); g.last_rx = now(); }   /* 2 min quiet: set up again */
        if (due(g.minute_t + 60000u)) {                  /* a minute: its share on the air */
            g.txpct = (uint8_t)A->uidivmod(g.tx_ms, 600u); g.tx_ms = 0; g.minute_t = now(); g.dirty = true;
        }
        check();
        const bool led = !(g.cfg.flags & 0x40u) && g.rxn;
        if (led != g.ledg) { g.ledg = led; A->led(led); }
        if ((g.moment && due(g.moment_t + 1000u)) || (g.tap_key != 0xFF && due(g.tap_t + 1000u))) { g.moment = 0; g.tap_key = 0xFF; g.dirty = true; }
        const uint8_t ph = (uint8_t)((now() >> 9) & 1u);
        if (ph != g.blink) { g.blink = ph; g.dirty = true; }   /* the ages go on */
        if (g.dirty && !g.rxn && !g.qn) { g.dirty = false; draw(); }   /* (never while a frame waits to go) */
        A->delay_ms(10);
        A->backlight_update();
    }
    SEQ(SEQ_RESET);
    A->led(false);
    for (uint8_t i = 0; i < 8; i++) A->bk_write(SAVED_REGS[i], g.saved[i]);
}
