/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KChat - text chat between radios over the BK4819 FSK modem, F4HWN overlay app.
 *
 * Frame: 36 words (72 bytes, the modem's CRC), 1200 baud, about 0.57 s on the air:
 *   0-1 "K3", 2 type (1 TEXT, 2 ACK, 3 not used (the announcement of 1.x-2.x), 4 PING from KLink, 5 PONG; flags
 *   0x10 every receiver answers, 0x20 no answer, 0x40 sent 25 kHz), 3 message id, 4-9 from, 10-15
 *   to (zeros: everyone), 16-47 text (32 characters; a PONG's battery % + 1 and -dBm + 1),
 *   48 1 when relayed (KRelay), 49-54 the relay's callsign, the rest zeros.
 * The modem is driven as SMS for fun drives it (proven on these radios): see gen_assets.py.
 * ACK: a message to one station is acknowledged by it at once. To everyone, by the setting:
 * ONE - each receiver waits a random slot (0-7, 0.76 s) and stays quiet if another's frame
 * ends first; ALL - each answers in one of 16 slots, the sender counts them (once each, also when
 * one comes directly and through the relay); OFF - no answers, the message is sent 1-3 times.
 * No ACK: sent again twice with the same id (shown once, acknowledged again).
 * A relay heard: every wait 3.5 s longer; a relayed copy of a message had directly is not
 * acknowledged twice; ALL through a relay asks once more when a station heard before has not
 * answered; "via" on the messages that came, or were delivered, through it.
 *
 * The screens are drawn by code blobs in the assets (blob_lib.c, chat_blob.c, view_blob.c,
 * set_blob.c): copied into the stack and run there. The state, the history (35 messages) and
 * the heard list live in app_main's stack.
 */
#include "kchat.h"

#define TICK_MS   10u
#define SLOT_MS   760u                   /* an ACK slot: TX set-up 0.1 s + 0.57 s frame + RX turnaround */
#define WAIT_ALL  7400u                  /* listen for ACKs after a message to everyone, ONE (8 slots; the last one,
                                            the receivers' tone and a wait behind another's ACK fit) */
#define WAIT_ALL16 13500u                /* ... ALL (16 slots) */
#define WAIT_ONE  2000u                  /* ... after a message to one station (an ACK may wait for noise) */
#define RELAY_FORGET 60u                 /* 60 x 5 s: a relay not heard for 5 minutes is forgotten */
#define RELAY_MS  3500u                  /* more when a relay is heard: the frame and its answer go twice (a relay
                                            in slot 1 or 2: up to 1.8 s each way) */
#define REP_MS    1200u                  /* between the repeats of a message sent without ACK */
#define TAP_MS    1000u                  /* a multi-tap character settles */

static const app_api_t *api_;
#define A api_
static state_t *G;
#define g (*G)

static const uint8_t SAVED_REGS[8] = { 0x43, 0x58, 0x59, 0x5C, 0x5D, 0x5E, 0x70, 0x72 };

/* ---- small helpers ----------------------------------------------------------- */
static uint32_t now(void) { return A->ticks_ms(); }
static uint16_t rd(uint8_t r) { return A->bk_read(r); }
static void wr(uint8_t r, uint16_t v) { A->bk_write(r, v); }
static bool due(uint32_t t) { return (int32_t)(now() - t) >= 0; }
static bool same(const char *a, const char *b) { for (uint8_t i = 0; i < CALL; i++) if (a[i] != b[i]) return false; return true; }
static void copy(char *d, const char *s, uint16_t n) { while (n--) *d++ = *s++; }
static void zero(void *p, uint16_t n) { uint8_t *q = p; while (n--) *q++ = 0; }
static uint8_t slen(const char *s, uint8_t max) { uint8_t n = 0; while (n < max && s[n]) n++; return n; }
static char *put_s(char *o, const char *s, uint8_t max) { while (max-- && *s) *o++ = *s++; *o = 0; return o; }

/* every newly pressed key goes into a small queue: also while a frame goes out (0.5 s) */
static void poll_keys(void)
{
    const uint8_t k = A->get_key();
    if (k != g.kprev && k < APP_KEY_INVALID && g.kn < sizeof g.kq) g.kq[g.kn++] = k;
    g.kprev = k;
}

/* ---- the FSK modem ------------------------------------------------------------- */
static void seq(uint16_t off, uint16_t len)
{
    uint16_t s[40];                                      /* the longest sequence: SEQ_RX */
    A->asset_read(off, s, len);
    for (const uint16_t *w = s; w < s + len / 2u; w += 2) {
        if (w[0] == SEQ_DELAY) A->delay_ms(w[1]);
        else wr((uint8_t)w[0], w[1]);
    }
}
#define SEQ(name) seq(name, name##_LEN)

static bool bw_wide(void) { return (rd(0x43) & 0x70u) == 0x20u; }   /* REG_43 BW bits: 25 kHz */
static void rx_start(void) { SEQ(SEQ_SETUP); SEQ(SEQ_RX); g.rxn = 0; }

/* one frame; false when transmitting is not allowed (TX lock, battery) */
static bool xmit(uint8_t type, uint8_t id, const char *to, const char *text)
{
    if (A->tx_state()) return false;
    uint16_t w[WORDS];
    uint8_t *p = (uint8_t *)w;
    zero(w, sizeof w);
    p[0] = 'K'; p[1] = '3'; p[2] = type; p[3] = id;
    copy((char *)p + 4, g.cfg.me, CALL);
    copy((char *)p + 10, to, CALL);
    put_s((char *)p + 16, text, TXT);
    SEQ(SEQ_SETUP);                                      /* the modem, then the VFO's TX set-up (as SMS for fun) */
    A->tx_set_params();
    if (bw_wide()) p[2] |= F_WIDE;                       /* the receivers check it against theirs */
    if (!(g.cfg.flags & CF_NOLED)) wr(0x33, rd(0x33) | 1u);   /* red LED (tx_end clears it) */
    SEQ(SEQ_TX_LOAD);
    for (uint8_t i = 0; i < WORDS; i++) wr(0x5F, w[i]);
    SEQ(SEQ_TX_GO);
    for (uint8_t t = 200; t && !(rd(0x0C) & 1u); t--) { A->delay_ms(5); poll_keys(); }
    SEQ(SEQ_TX_END); SEQ(SEQ_RESET);                     /* PA off, then the modem reset */
    A->tx_end();
    rx_start();
    return true;
}

/* ---- history and heard list ----------------------------------------------------- */
static msg_t *hist_add(uint8_t st, uint8_t id, const char *who, const char *to, const char *text)
{
    msg_t *h = g.b->h;
    if (g.n == HIST) {                                   /* full: the oldest goes, the indexes move */
        copy((char *)h, (char *)(h + 1), (HIST - 1) * sizeof *h);
        g.n--;
        if (g.wait_ix) g.wait_ix--;
        if (g.sel != 0xFF && !g.sel--) g.scr = SCR_CHAT;  /* the selected (or open) message was the oldest: none, the view
                                                            closed (the settings open only with none selected) */
    }
    msg_t *m = &h[g.n++];
    zero(m, sizeof *m);                                  /* zero-padded text: the view prints its second half blindly */
    m->st = st; m->id = id;
    copy(m->who, who, CALL); copy(m->to, to, CALL);
    put_s(m->text, text, TXT);
    if (g.scr != SCR_VIEW) g.sel = 0xFF;                 /* back to the newest, unless a message is open
                                                            (0.1-0.4 reset it under the open view: a fault) */
    g.dirty = true;
    return m;
}

static void heard_add(const char *c)
{
    char (*hd)[CALL] = g.b->heard;
    uint8_t i = 0;
    while (i < g.nheard && !same(hd[i], c)) i++;
    if (i == g.nheard && g.nheard < HEARD) g.nheard++;
    if (i == HEARD) i--;                                 /* full: drop the oldest */
    for (; i; i--) copy(hd[i], hd[i - 1], CALL);         /* move to the front */
    copy(hd[0], c, CALL);
}

/* ---- receiving -------------------------------------------------------------------- */
/* a message: two short low tones, as GMessenger plays its alert: the modem off, the audio path on,
   60 ms for the speaker amplifier to settle (play_tone does not wait: 1.5-1.8 were silent on the
   radios), the tones, the path off; the caller re-arms the modem. Off with SOUND OFF: nothing. */
static void beep(void)
{
    if (g.cfg.flags & CF_QUIET) return;
    SEQ(SEQ_RESET);
    A->audio_path(true);
    A->delay_ms(60);
    A->prepare_tone();
    A->play_tone_raw(988, 40); A->delay_ms(40); A->play_tone_raw(988, 40);
    A->audio_path(false);
}

/* an answer to send: an ACK or a PONG, in a random one of slots + 1 slots (0: at once) */
static void ack_set(uint8_t type, uint8_t id, const char *to, uint8_t slots)
{
    g.ack_on = true; g.ack_grp = false; g.ack_type = type; g.ack_id = id; copy(g.ack_to, to, CALL);
    g.ack_at = now() + 150u + (A->rand32() & slots) * SLOT_MS;
}
static void got(void)
{
    const uint8_t *p = (const uint8_t *)g.b->rx;
    const char *from = (const char *)p + 4, *to = (const char *)p + 10;
    if (g.b->rx[0] != ('K' | '3' << 8) || !from[0] || !g.cfg.me[0]) return;   /* (no callsign yet: no answers) */
    if (p[48]) {                                         /* through a relay (our own frame too) */
        if (!g.relay) g.wait_until += RELAY_MS;          /* the first one heard: the message waiting gets the time too
                                                            (no message waiting: the next one sets its own) */
        g.relay = RELAY_FORGET; copy(g.b->relay, (const char *)p + 49, CALL);   /* (counts down every 5 s: 5 min) */
    }
    if (same(from, g.cfg.me)) return;
    const bool tome = same(to, g.cfg.me);
    const uint8_t id = p[3], type = p[2] & 0x0Fu, fl = p[2];
    if (type < T_PING) heard_add(from);                  /* chat frames only: a KLink radio (PING / PONG) is no
                                                            chat station - in TO: or as one ALL waits for */
    g.wrongbw = (uint8_t)(((fl >> 6) ^ bw_wide()) & 1u);   /* sent with the other bandwidth (F_WIDE): say so (KLink
                                                            marks its PINGs too) */
    if (type == T_PING) {                                /* a radio check (KLink): to everyone or to us */
        if (g.ack_on || (to[0] && !tome)) return;        /* an ACK waits to go: it comes first */
        g.ack_txt[0] = (char)(A->sys_battery_percent(*A->sys_battery_voltage) + 1u);
        g.ack_txt[1] = (char)(g.rssi + 1u);
        ack_set(tome || p[48] ? T_PONG : T_PONG | F_DIRECT, id, from, tome ? 0u : 15u);   /* to us: at once (a
                                                            follow-up: no mark); else 16 slots, F_DIRECT if heard
                                                            directly (a relay needs not repeat it) */
        return;
    }
    if (type == T_ACK) {
        msg_t *m = &g.b->h[g.wait_ix];
        if (tome && id == g.wait_id && (g.wait || (g.need && m->st == S_ACK))) {   /* our message, acknowledged - in ALL
                                                            also after the early stop, until the next message goes
                                                            (2.0 dropped the late ones: the count stayed short) */
            for (uint8_t k = 0; k < m->ackn && k < 8u; k++) if (same(g.b->acked[k], from)) return;   /* counted (direct and relayed) */
            if (m->ackn < 8u) copy(g.b->acked[m->ackn], from, CALL);   /* the first four, for the view */
            if (!m->ackn++) { copy(m->who, from, CALL); m->via = p[48]; }   /* (no tone: the check mark says it) */
            m->st = S_ACK;
            if (m->to[0] || CF_ACK(g.cfg.flags) != 1u) g.need = 0;   /* one ACK is all: no late counting */
            if (m->ackn >= g.need) g.wait = false;       /* ALL: keep waiting until every station heard before it went
                                                            has answered (need 0xFF: none heard, the whole window) */
            g.dirty = true;
        }
        return;
    }
    if (!(tome || !to[0])) return;
    const msg_t *h = g.b->h;                             /* seen already (a repeat)? the history knows */
    uint8_t i = 0;
    while (i < g.n && !(h[i].st == S_RX && h[i].id == id && same(h[i].who, from))) i++;
    const uint8_t fresh = i == g.n ? F_DIRECT : 0u;      /* new (for the ACK's mark below) */
    if (fresh) {                                         /* new: show it */
        hist_add(S_RX, id, from, to, (const char *)p + 16)->via = p[48];   /* 32 bytes at most: the frame's end */
        g.unread = 1;                                    /* (a flag: only shown, not counted) */
        A->backlight_on();
        beep();
    }
    if (type != T_TEXT || (fl & F_NOACK) || (i < g.n && p[48] && !h[i].via)) return;   /* a relayed copy of one we had
                                                            directly: no second ACK (one heard only through the relay:
                                                            a sender's repeat - its ACK was lost - answered again) */
    g.ack_txt[0] = 0;
    ack_set(T_ACK | (p[48] ? 0u : fresh), id, from, tome ? 0u : fl & F_ACKALL ? 15u : 7u);   /* ALL: 16
                                                            slots, ONE: 8. F_DIRECT: the first ACK to a message heard
                                                            directly - its sender hears us too, a relay needs not
                                                            repeat it; a repeat's ACK (ours was lost) goes without */
    g.ack_grp = !tome && !(fl & F_ACKALL);
}

/* read the RX FIFO: 4 words at a time, the rest at the end; a frame read whole is checked by
   the modem's CRC (right for 72-byte frames) and the receiver fully re-armed (as SMS for fun) */
static void rx_poll(void)
{
    while (rd(0x0C) & 1u) {
        wr(0x02, 0);
        const uint16_t st = rd(0x02);
        if (st & 0x3000u) {
            if (!g.rxn) g.rssi = (uint8_t)-A->rssi_dbm();   /* a frame begins */
            g.rx_t = now();                              /* words came: the frame goes on */
            uint8_t k = (st & 0x2000u) ? WORDS : 4u;
            while (k-- && g.rxn < WORDS) g.b->rx[g.rxn++] = rd(0x5F);
        }
        if (g.rxn >= WORDS) {
            if (!(rd(0x0B) & 0x10u)) {
                const uint8_t *p = (const uint8_t *)g.b->rx;      /* the same message's ACK from another: */
                if (g.ack_grp && (p[2] & 0x0Fu) == T_ACK && p[3] == g.ack_id && same((const char *)p + 10, g.ack_to))
                    g.ack_on = false;                    /* delivered already, stay quiet */
                g.b->n_ok++; got();
            } else g.b->n_bad++;                         /* (a garbled frame no longer cancels our ACK: when the two
                                                            earliest ACKs met, everyone stayed quiet and the sender had
                                                            to send again) */
            rx_start();
        }
    }
}

/* ---- sending ------------------------------------------------------------------------- */
/* the frame type of our message: to one station always with ACK; to everyone by the setting */
static uint8_t text_type(const char *to)
{
    if (to[0]) return T_TEXT;
    const uint8_t a = CF_ACK(g.cfg.flags);
    return (uint8_t)(T_TEXT | (a == 1u ? F_ACKALL : a == 2u ? F_NOACK : 0u));
}
static uint32_t next_wait(void)                          /* the waiting message's window */
{
    const uint8_t t = g.ttype;
    return now() + (g.relay ? RELAY_MS : 0u) + (t == T_TEXT ? (g.b->h[g.wait_ix].to[0] ? WAIT_ONE : WAIT_ALL) : t & F_NOACK ? REP_MS : WAIT_ALL16);
                                                         /* a relay heard: every wait longer, the OFF repeats too
                                                            (1.2 s apart they met the relay's copies) */
}

static void draw(void);
static void save(void) { A->cfg_save((const uint8_t *)&g.cfg, sizeof g.cfg); }
static void send_line(void)
{
    if (g.wait || !g.len) return;
    g.tap_key = 0xFC; g.tap_t = now();                  /* 0xFC: SENDING... in the hint row, drawn before the TX */
    g.line[g.len] = 0;
    if (g.id == g.cfg.id) { g.cfg.id += 16u; save(); }   /* numbers are reserved 16 at a time: a switch-off never
                                                            brings back a used one (the next start goes on from the saved one) */
    msg_t *m = hist_add(S_WAIT, ++g.id, g.cfg.me, g.to, g.line);
    g.wait_ix = (uint8_t)(g.n - 1u);                     /* the newest */
    const uint8_t t = g.ttype = text_type(g.to);
    g.tries = 0; g.tmax = t & F_NOACK ? (uint8_t)CF_REPS(g.cfg.flags) : 3u;   /* before the draw (1.0 showed 4/3) */
    draw();
    if (!xmit(t, g.id, g.to, g.line)) { m->st = S_BLOCKED; return; }
    g.wait = true; g.wait_id = g.id; g.need = g.nheard ? g.nheard : 0xFF;   /* (the ACKs add to the heard list) */
    g.wait_until = next_wait();

    g.len = 0;
}

static void timers(void)
{
    if (g.rxn && due(g.rx_t + 200u)) { g.b->n_lost++; rx_start(); }       /* no words for 200 ms (a frame brings 4 every
                                                            53 ms): a false sync on noise - re-arm at once (2.6 waited
                                                            1.2 s, deaf to real frames meanwhile), or an
                                                            ACK would wait for it forever */
    if (g.ack_on && due(g.ack_at)) {
        if (g.rxn) g.ack_at += 100u;                    /* a frame is coming in: wait, it may be another's ACK */
        else { g.ack_on = false; xmit(g.ack_type, g.ack_id, g.ack_to, g.ack_txt); }   /* an ACK or a PONG */
    }
    if (g.wait && due(g.wait_until) && !g.rxn) {        /* the time is up: again, or done - not over a frame
                                                            coming in, which may be the late ACK */
        msg_t *m = &g.b->h[g.wait_ix];
        g.dirty = true;
        if ((m->st == S_WAIT || (g.relay && g.ttype & F_ACKALL && m->ackn < g.need && g.need != 0xFF && !g.tries)) && ++g.tries < g.tmax
            && xmit(g.ttype, g.wait_id, m->to, m->text))   /* ALL through a relay: again while a station heard
                                                            before has not answered (a far one missed it) */
            g.wait_until = next_wait();
        else {
            g.wait = false;
            if (m->st == S_WAIT) m->st = g.ttype & F_NOACK ? S_SENT : S_FAIL;
        }
    }
    if (g.tap_key != 0xFF && due(g.tap_t + TAP_MS)) { g.tap_key = 0xFF; g.dirty = true; }
}

/* ---- the edit line -------------------------------------------------------------------- */
#define EDIT_MAX (g.ed ? CALL : TXT)            /* ED_MSG is 0 */

static void type_key(uint8_t key)
{
    char k[KEYMAP_STRIDE];
    A->asset_read((uint16_t)(KEYMAP + key * KEYMAP_STRIDE), k, KEYMAP_STRIDE);
    const uint8_t n = slen(k, KEYMAP_STRIDE);
    char c;
    if (g.mode != 2 && key == g.tap_key && !due(g.tap_t + TAP_MS)) {   /* the same key again: next letter */
        if (++g.tap_i >= n) g.tap_i = 0;
        g.len--;
        c = k[g.tap_i];
    } else {
        if (g.len >= EDIT_MAX) return;                 /* full (in every mode: 0.1 overflowed in 123) */
        g.tap_i = 0; c = g.mode == 2 ? (char)('0' + key) : k[0];
    }
    if (c == ' ' && g.ed) c = k[g.tap_i = 1];             /* a callsign (ours, TO:) takes no space: the next sign of the key */
    if (g.mode == 1 && c >= 'A' && c <= 'Z' && g.ed == ED_MSG) c = (char)(c + 32);
    g.line[g.len++] = c;
    g.tap_key = g.mode == 2 ? 0xFF : key;
    g.tap_t = now();
}

static void edit_start(uint8_t what)                     /* an empty edit line for a message, a call (TO: ?) or ours */
{
    if (g.ed == ED_CALL) g.scr = SCR_SET;              /* leaving our callsign's field: the settings (as KLink, KRelay) */
    g.ed = what; g.len = 0; g.tap_key = 0xFF;
    if (what != ED_MSG) g.mode = 0;
}

/* the TO: field, F turns it round: everyone, ? (a call typed in), the heard stations
   (the last one written to among them from the start), everyone again */
static void next_to(void)
{
    char (*hd)[CALL] = g.b->heard;
    uint8_t i = 0;
    if (g.ed == ED_TO) edit_start(ED_MSG);            /* from ?: the first heard one */
    else if (!g.to[0]) { edit_start(ED_TO); return; } /* from everyone: ? */
    else {
        while (i < g.nheard && !same(hd[i], g.to)) i++;
        i++;                                             /* the next one (a typed call: past the end) */
    }
    zero(g.to, CALL);
    if (i < g.nheard) copy(g.to, hd[i], CALL);
}

static void edit_done(void)
{
    char *c = g.ed == ED_TO ? g.to : g.cfg.me;          /* typed in capitals: ABC / 123 only */
    if (!g.len && g.ed != ED_TO) return;                /* an empty callsign is not taken: the field stays (EXIT leaves it);
                                                            3.3 went on to the chat with no callsign at the first start */
    zero(c, CALL); copy(c, g.line, g.len);
    save();                                              /* at once: also when the radio is switched off before a message goes */
    edit_start(ED_MSG);
}

/* ---- drawing: the history here, every screen's rest a code blob ---------------------------- */
/* 5-pixel-high icons, columns, already shifted to their rows: the history's check (rows 1-5),
   the message view's check and envelope (rows 3-7) */
/* a screen kept in the assets as position-independent code: copied into the stack, run there */
static void run_blob(uint8_t scr, uint8_t key, char *t)
{
    static const uint16_t off[3] = { BLOB_CHAT, BLOB_VIEW, BLOB_SET }, len[3] = { BLOB_CHAT_LEN, BLOB_VIEW_LEN, BLOB_SET_LEN };
    uint32_t code[(BLOB_MAX + 3u) / 4u];
    uint8_t *b = (uint8_t *)code;
    const uint16_t n = len[scr];
    A->asset_read(BLOB_LIB, code, BLOB_LIB_LEN);         /* the helpers, then the screen behind them */
    A->asset_read(off[scr], b + BLOB_LIB_LEN, n);
    const uint16_t *r = (const uint16_t *)(b + BLOB_LIB_LEN + n - 2u);   /* its absolute addresses, from the end: */
    for (uint16_t k = *r; k; k--) *(uint32_t *)(b + *--r) += (uint32_t)b;   /* moved to where it runs */
    ((blob_t)((uintptr_t)(b + BLOB_LIB_LEN) | 1u))(A, G, t, key);
}

static void draw(void)
{
    char t[40];
    A->display_clear();
    run_blob(g.scr, 0xFF, t);                            /* the status line too */
    A->blit_full();
}

/* ---- keys ---------------------------------------------------------------------------------- */
static void key_press(uint8_t key)
{
    g.dirty = true;
    g.unread = 0;                                        /* any key: seen */
    if (g.scr) { run_blob(g.scr, key, 0); return; }      /* the message view, the settings handle theirs */
    if (g.sel != 0xFF && (uint8_t)(key - APP_KEY_MENU) > APP_KEY_EXIT - APP_KEY_MENU && key != APP_KEY_PTT)
        return;                                          /* a message selected: only MENU UP DOWN EXIT PTT, no writing */
    if (key <= APP_KEY_9) { type_key(key); return; }
    switch (key) {
    case APP_KEY_STAR:                                   /* 0xFD: the hint row names the mode a moment */
        if (g.ed == ED_MSG) { if (++g.mode > 2) g.mode = 0; } else g.mode = g.mode ? 0 : 2;
        g.tap_key = 0xFD; g.tap_t = now();
        break;
    case APP_KEY_F:
        if (g.len) { g.len--; g.tap_key = 0xFE; g.tap_t = now(); }   /* 0xFE: the hint row says DELETE a moment */
        else if (g.ed != ED_CALL) next_to();             /* an empty line: TO: turns round */
        break;
    case APP_KEY_UP: case APP_KEY_DOWN:                  /* as the radio's menu lists: UP (K1: left) goes up */
        if (!g.n || g.ed == ED_CALL) break;            /* (not while our callsign is typed: the history is hidden then) */
        if (g.sel == 0xFF) { g.sel = (uint8_t)(g.n - 1u); break; }   /* the first press, either key: the newest */
        if (key == APP_KEY_UP) { if (g.sel) g.sel--; }    /* up: older */
        else if (++g.sel >= g.n) g.sel = 0xFF;           /* down past the newest: the edit line again */
        break;
    case APP_KEY_MENU: case APP_KEY_PTT:
        if (g.ed != ED_MSG) edit_done();
        else if (g.sel != 0xFF) g.scr = SCR_VIEW;        /* a message selected: open it */
        else if (g.len) send_line();
        else if (key == APP_KEY_MENU) { g.scr = SCR_SET; g.setsel = 0; }   /* the settings from their top */
        break;
    case APP_KEY_EXIT:
        if (!g.cfg.me[0]) g.running = false;           /* no callsign yet (the first start): KChat cannot
                                                            work without one - EXIT closes it (3.2 went on, silent) */
        else if (g.ed != ED_MSG) edit_start(ED_MSG);     /* (TO: ? is only reached from ALL: g.to is still zeros) */
        else if (g.sel != 0xFF) g.sel = 0xFF;
        else g.running = false;
        break;
    }
}

__attribute__((section(".text.entry"), used))
void app_main(const app_api_t *api)
{
    A = api;
    big_t b;
    state_t st;
    G = &st;
    zero(&st, sizeof st);
    g.b = &b;
    zero(&b.n_ok, (uint16_t)(sizeof b - __builtin_offsetof(big_t, n_ok)));   /* the counters, the names, the relay */
    g.sel = 0xFF; g.tap_key = 0xFF; g.kprev = A->get_key();   /* the key that launched the app is no press */

    A->cfg_load((uint8_t *)&g.cfg, sizeof g.cfg);
    if (g.cfg.ver != 2u) { zero(&g.cfg, sizeof g.cfg); g.cfg.ver = 2u; }   /* 2 (1.9): with the bandwidth and the last id;
                                                            an older one is cleared (the callsign comes back from the boot message) */
    {                                                    /* the frequency, as 434.500, for the status line */
        const uint64_t r = A->uidivmod((uint32_t)A->uidivmod(A->rx_freq(), 100u), 1000u);   /* MHz, kHz */
        char *dot = A->append_u32(g.freq, (uint32_t)r);
        A->append_u32(dot, (uint32_t)(r >> 32) + 1000u); *dot = '.';   /* 1xyz: three digits, the 1 a dot */
    }
    if (!g.cfg.me[0]) {                                  /* no call of its own (a config of another version was cleared): the boot message's */
        char c[CALL + 2];
        A->boot_callsign(c, sizeof c);
                                                         /* (cfg.me is all zeros here; put_s ends a 6-letter call in last[0]) */
        put_s(g.cfg.me, c, CALL);
    }
    /* (the heard list starts empty: only stations heard in this session count - 2.0-2.3 put the last
       one written to in it, and after a restart ALL stopped waiting at the first ACK) */
    g.id = g.cfg.id;                                     /* go on from the last session: a restart must not reuse an
                                                            id still in the others' history (seen as a repeat) */
    if (!g.cfg.me[0]) edit_start(ED_CALL);            /* none at all: ask for it first */

    for (uint8_t i = 0; i < 8; i++) g.b->saved[i] = rd(SAVED_REGS[i]);
    rx_start();
    A->backlight_on();
    g.running = true; g.dirty = true;

    uint32_t bat = now();
    while (g.running) {
        poll_keys();
        if (g.kn) {                                      /* the oldest waiting key */
            const uint8_t k = g.kq[0];
            g.kn--; copy((char *)g.kq, (char *)g.kq + 1, g.kn);
            key_press(k);
        }
        rx_poll();
        /* green LED: a frame coming in, or a short blink every 2 s while something is unread */
        const bool led = !(g.cfg.flags & CF_NOLED) && (g.rxn || (g.unread && (now() & 2047u) < 80u));
        if (led != g.ledg) { g.ledg = led; A->led(led); }
        timers();
        if (due(bat + 5000u) && !g.rxn) {
            bat = now(); A->battery_sample(); g.dirty = true;
            if (g.relay) g.relay--;                      /* no relayed frame for 5 minutes: the relay is gone - the waits
                                                            and ALL as without one again (3.1 kept them until a restart) */
        }
        const uint8_t ph = (uint8_t)((now() >> 9) & 1u);  /* the cursor and the new-message envelope blink */
        if (ph != g.blink) { g.blink = ph; g.dirty = true; }   /* every screen: MESSAGE blinks, WAIT counts down */
        if (g.dirty && !g.rxn) { draw(); g.dirty = false; }   /* not while a frame comes in: the FIFO is read here */
        A->delay_ms(TICK_MS);
        A->backlight_update();
    }
    SEQ(SEQ_RESET);
    A->led(false);
    for (uint8_t i = 0; i < 8; i++) wr(SAVED_REGS[i], g.b->saved[i]);
    save();
}
