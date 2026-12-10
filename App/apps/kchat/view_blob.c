/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KChat's message view, a code blob: a little below the status line (FROM / TO) the state with
 * an icon and dots to the edge, a gap, the text in the normal font wrapped at spaces (18
 * characters a line, 3 lines), then [MENU] REPLY and [EXIT] BACK. MENU replies (to the sender,
 * or to our message's TO:), EXIT goes back. */
#include "blob_common.h"
#ifndef BLOB_NAME
#define BLOB_NAME blob_main
#endif
/* the state icons, 7 x 5, columns for rows 3-7: by state, then a direct message */
static const uint8_t ICONS[7][7] = {
    { 0xF8, 0x98, 0xA8, 0xC8, 0xA8, 0x98, 0xF8 },       /* received: an envelope */
    { 0x00, 0x88, 0xD8, 0xE8, 0xD8, 0x88, 0x00 },       /* sending: an hourglass */
    { 0x20, 0x40, 0x80, 0x40, 0x20, 0x10, 0x08 },       /* ACK: a check */
    { 0x00, 0x00, 0xB8, 0xB8, 0x00, 0x00, 0x00 },       /* no ACK: a bold ! */
    { 0x88, 0xD8, 0x70, 0x20, 0x70, 0xD8, 0x88 },       /* not sent: a bold X */
    { 0x20, 0x20, 0x20, 0x20, 0xA8, 0x70, 0x20 },       /* sent without ACK: an arrow */
    { 0xF8, 0xF8, 0x70, 0x70, 0x20, 0x20, 0x00 },       /* direct message: the history's solid arrow */
};

/* t in a capsule whose right edge is 2 left of r (130: the screen's edge); returns its left */
static uint8_t rcap(const char *t, uint8_t r, uint8_t y) { r = (uint8_t)(r - slen(t, 8) * 4u - 5u); cap(t, r, y); return r; }

BLOB_ENTRY
void BLOB_NAME(const app_api_t *api, state_t *st, char *t, uint8_t key)
{
    A = api; G = st;
    const msg_t *m = &g.b->h[g.sel];
    if (key != 0xFF) {
        if (key == APP_KEY_MENU) {                       /* a received one: REPLY (to its sender); ours: RESEND
                                                            (its text in the edit line, to whom it went) */
            copy(g.to, m->st == S_RX ? m->who : m->to, CALL); g.sel = 0xFF;
            if (m->st != S_RX) { g.len = slen(m->text, TXT); copy(g.line, m->text, g.len); g.ed = ED_MSG; }
        }
        if (key == APP_KEY_MENU || key == APP_KEY_EXIT) g.scr = SCR_CHAT;
        return;
    }
    char *o;
    if (m->st == S_RX) put_s(put_T(t, T_FROM), m->who, CALL);   /* the status line: who sent it, or to whom */
    else { o = put_T(t, T_TO); if (m->to[0]) put_s(o, m->to, CALL); else put_T(o, T_ALL); }
    status(t);
    const uint8_t k = m->st == S_RX && m->to[0] ? 6u : m->st;   /* received to me only: its own line */
    o = put_Ti(t, T_STATE, k);
    if (m->st == S_WAIT && g.sel == g.wait_ix) {         /* sending: which try */
        frac(o, g.tries + 1u, g.tmax);
    }
    if (m->via) put_s(put_T(o, T_VIA), g.b->relay, CALL);   /* RECEIVED / DELIVERED VIA LZ0RL */
    for (uint8_t i = 0; i < 7u; i++) A->fb[0][1 + i] |= ICONS[k][i];
    ty(t, 10, 3);
    const uint8_t x = (uint8_t)(slen(t, 24) * 4u + 13u);   /* the dots from here */
    uint8_t right = 130;                                 /* the dots end at the capsules' left */
    if (m->st == S_ACK && !m->to[0]) {                   /* to everyone: who delivered it, or how many, at the right */
        if (m->ackn > 1u) { o = A->append_u32(t, m->ackn); *o = 0; } else put_s(t, m->who, CALL);
        right = rcap(t, right, 3);
        if (m->ackn > 1u && g.sel == g.wait_ix) {        /* our last message: + at the right, then the names leftwards */
            uint8_t nx = 130;
            t[0] = '+'; t[1] = 0;
            if (m->ackn > 4u) nx = rcap(t, nx, 12);
            for (uint8_t i = 0; i < m->ackn && i < 4u; i++) { put_s(t, g.b->acked[i], CALL); nx = rcap(t, nx, 12); }
        }
    }
    right = (uint8_t)(right - 3u);
    hdots(x, right, 5);

    const char *p = m->text;
    for (uint8_t line = 3; *p && line < 6; line++) {     /* three lines from the fourth band */
        uint8_t n = slen(p, 18);
        if (n == 18 && p[18]) {                          /* break at the last space that fits */
            uint8_t k = 18;
            while (k && p[k] != ' ') k--;
            if (k) n = k;
        }
        put_s(t, p, n);
        A->print_normal(t, 1, 0, line);
        p += n;
        while (*p == ' ') p++;
    }
    keys(t, T_KEY_MENU, m->st == S_RX ? T_REPLY : T_RESEND);
}
