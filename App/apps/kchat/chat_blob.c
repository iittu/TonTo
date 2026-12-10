/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KChat's chat screen, a code blob (drawing only; the app handles the chat's keys and draws the
 * history): the status line, the hint row between boxes, the edit line. */
#include "blob_common.h"
#define EDIT_MAX (g.ed ? CALL : TXT)            /* ED_MSG is 0 */
static uint8_t div5(uint8_t v) { return (uint8_t)((v * 205u) >> 10); }   /* v / 5 for v < 128 */
/* invert the pixels x0..x1, y0..y1 (a capsule), the corners left out */

/* the history's marks, drawn (rows 1-5): left > received, < ours, a solid arrow for a message
   to me only; right ... waiting, a check, ! no ACK, X not sent */
static const uint8_t MARKS[] = {
    0x22, 0x14, 0x08,  0x08, 0x14, 0x22,  0x3E, 0x1C, 0x08,          /* 0 >, 3 <, 6 to me */
    0x08, 0x10, 0x08, 0x04, 0x02,                                     /* 9 check */
    0x2E,  0x22, 0x14, 0x08, 0x14, 0x22,  0x08, 0x08, 0x08,          /* 14 !, 15 X, 20 - */
    0x3E, 0x0A, 0x1A, 0x24, 0x00,                                     /* 23 through a relay: R */
};
static const uint8_t MARK_OFF[5] = { 0, 9, 14, 15, 20 }, MARK_LEN[5] = { 0, 5, 1, 5, 3 };   /* by state 1-5 (1, waiting, shows 1/3 instead) */

static void icon(const uint8_t *c, uint8_t n, uint8_t *p) { while (n--) *p++ |= *c++; }


/* the history (5 rows, marks drawn) */
static void draw_list(char *t)
{
    msg_t *h = g.b->h;
    for (uint8_t r = 0; r < 5; r++) A->fb[r][6] |= 0x55;   /* the dotted column after the marks */
    if (g.ed == ED_CALL) {                               /* our callsign is asked for: no history, the question large instead */
        put_T(t, T_SETCALL); A->print_normal(t, 8, 127, 2);
        return;
    }
    if (!g.n) return;
    const uint8_t sel = g.sel == 0xFF ? (uint8_t)(g.n - 1u) : g.sel;
    g.page = div5(sel);
    uint8_t first = (uint8_t)(g.page * 5u);
    for (uint8_t r = 0; r < 5 && first + r < g.n; r++) {
        const msg_t *m = &h[first + r];
        icon(MARKS + (m->st ? 3 : m->to[0] ? 6 : 0), 3, &A->fb[r][1]);
        char *o = t;
        if (m->st == S_RX) { o = put_s(o, m->who, CALL); *o++ = ':'; }
        else if (m->to[0]) { o = put_s(o, m->to, CALL); *o++ = ':'; }
        put_s(o, m->text, (uint8_t)(t + (m->st == S_WAIT ? 26 : 27) - o));   /* room for 1/3 (or a mark) */
        ty(t, 9, (uint8_t)(r * 8u + 1u));
        if (m->st == S_WAIT) {                           /* waiting: which try of how many */
            frac(t, g.tries + 1u, g.tmax);                 /* (only the last message can wait) */
            ty(t, 116, (uint8_t)(r * 8u + 1u));
        } else if (m->st) icon(MARKS + MARK_OFF[m->st - 1u], MARK_LEN[m->st - 1u], &A->fb[r][122]);
        else if (m->via) icon(MARKS + 23, 5, &A->fb[r][122]);   /* received through the relay */
        if (first + r == g.sel) inv(8, 127, (uint8_t)(r * 8u), (uint8_t)(r * 8u + 6u));   /* selected: inverted, its last pixel row free */
    }
}



BLOB_ENTRY
void blob_main(const app_api_t *api, state_t *st, char *t, uint8_t key)
{
    A = api; G = st;
    (void)key;
    /* the status line: the frequency in a capsule; in the middle MESSAGE blinking while unread,
       WRONG BW while frames come with the other bandwidth (the two take turns) */
    status(g.freq);                                      /* the frequency (the app wrote it) */

    draw_list(t);
    put_T(t, (uint16_t)(T_MODE + g.mode * T_MODE_STRIDE));
    ty(t, 114, 42);
    A->draw_rect(A->fb, 111, 40, 127, 48, true);         /* the mode in a box, on the right by the count */
    if (g.tap_key >= 0xFC && g.tap_key <= 0xFE) {        /* a moment's word: SENDING... the mode DELETE */
        const uint8_t i = (uint8_t)(g.tap_key - 0xFCu); /* 0xFC [M] 0xFD [*] 0xFE [F]: SENDING... (0), a mode (1-3), DELETE (4) */
        put_T(t, (uint16_t)(T_MOMENT_KEY + i * T_MOMENT_KEY_STRIDE));
        const uint8_t x = cap(t, 20, 42);
        if (i == 1u) put_T(t, (uint16_t)(T_MODE + g.mode * T_MODE_STRIDE)); else put_Ti(t, T_MOMENT, (uint8_t)(i >> 1));
        ty(t, x, 42);
    } else if (g.tap_key != 0xFF) {
        char k[KEYMAP_STRIDE + 1];                       /* the key's letters, the current one in a capsule */
        A->asset_read((uint16_t)(KEYMAP + g.tap_key * KEYMAP_STRIDE), k, KEYMAP_STRIDE);
        k[KEYMAP_STRIDE] = 0;
        uint8_t x = 23;
        for (uint8_t i = 0; k[i]; i++) {
            t[0] = k[i] == ' ' ? '_' : (g.mode == 1 && k[i] >= 'A' && k[i] <= 'Z') ? (char)(k[i] + 32) : k[i]; t[1] = 0;   /* (the space: _) */
            const uint8_t w = (uint8_t)(slen(t, 8) * 4u - 1u);
            ty(t, x, 42);
            if (i == g.tap_i) inv((uint8_t)(x - 2u), (uint8_t)(x + w + 1u), 41, 47);
            x = (uint8_t)(x + w + 4u);
        }
    } else {                                             /* [M] what MENU does, [F] next TO: on an empty line, TO: */
        put_T(t, T_KEY_M); cap(t, 20, 42);
        put_T(t, g.sel != 0xFF ? T_HINT_SEE : g.ed != ED_MSG ? T_HINT_OK : g.len ? T_HINT_SEND : T_HINT_OPT); ty(t, 29, 42);
        if (g.sel != 0xFF) goto count;                   /* a message selected: only [M] SEE */
        uint8_t x = (uint8_t)(32u + slen(t, 6) * 4u);
        if (!g.len && g.ed != ED_CALL) { put_T(t, T_KEY_F); x = (uint8_t)(cap(t, x, 42) - 1u); }   /* TO: close to it */
        char *o = put_T(t, g.ed == ED_CALL ? T_CALL : T_TO);
        if (g.ed == ED_TO) put_T(o, T_NEW);
        else if (g.ed == ED_MSG) { if (g.to[0]) put_s(o, g.to, CALL); else put_T(o, T_ALL); }   /* (NAME: the name is in the edit line) */
        ty(t, x, 42);
    }
count:
    frac(t, g.len, EDIT_MAX);
    ty(t, (uint8_t)(108u - slen(t, 6) * 4u), 42);       /* the count: its right end at the dots' end */
    frac(t, g.page + 1u, g.n ? div5((uint8_t)(g.n + 4u)) : 1u);
    ty(t, 4, 42);
    inv(0, 17, 40, 48);                                  /* the page in a capsule, on the left under the history */
    hdots(20, 106, 40); hdots(20, 106, 48);
    char *o = put_s(t, g.line, g.len);                   /* the whole line fits: 32 x 4 pixels */
    if (g.sel != 0xFF) { if (!g.len) put_T(t, T_WRITE); }   /* the history has the keys: no cursor */
    else if (g.len < EDIT_MAX) { *o++ = g.blink ? ' ' : '_'; *o = 0; }   /* writing: a blinking cursor */
    ty(t, 0, 50);
}

