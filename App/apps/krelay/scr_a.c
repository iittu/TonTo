/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KRelay's screens, part A (first two screens): a code blob behind the helper library. */
#include "blob_common.h"

/* (used by this part only) */
static char *ago(char *o, uint32_t ms)                  /* 45S, 3M, 2H (1.x-2.1 went on in minutes: 135M) */
{
    uint32_t v = udiv(ms, 1000u);
    char u = 'S';
    if (v >= 60u) { v = udiv(v, 60u); u = 'M'; if (v >= 60u) { v = udiv(v, 60u); u = 'H'; } }
    o = num(o, v); *o++ = u; *o = 0;
    return o;
}
static char *dbm(char *o, uint8_t r) { if (!r) { *o++ = '-'; *o = 0; return o; } *o++ = '-'; return num(o, r); }

static void arrows(uint8_t page, uint8_t pages)          /* the page arrows at the left of the keys' row (up, then down) */
{
    if (page + 1u < pages) for (uint8_t i = 0; i < 5u; i++) for (uint8_t y = 0; y < 3u; y++) if (i >= y && i <= 4u - y) px((uint8_t)((page ? 9u : 2u) + i), (uint8_t)(50u + y));
    if (page) for (uint8_t i = 0; i < 5u; i++) for (uint8_t y = 0; y < 3u; y++) if (i >= 2u - y && i <= 2u + y) px((uint8_t)(2u + i), (uint8_t)(50u + y));
}

/* the main screen: the counts, then the last frames relayed (from > to, what, how long ago) */
static void cnt(char *o, uint16_t v)                     /* 999, then 1K ... 65K */
{
    if (v > 999u) { o = num(o, udiv(v, 1000u)); *o++ = 'K'; *o = 0; } else num(o, v);
}

static void draw_main(void)
{
    char t[TB];
    status(g.freq);
    /* the last 4 relayed between two lines (rows 1 and 32: the rows 7 pixels apart to make room), then the
       counts in three capsules (RELAYED, DROPPED, TX), a line, the keys. A count past 999 is shown in thousands
       (1K ... 65K): 'RELAYED 65535' and 'DROPPED 65535' did not fit beside each other */
    dots(0, 1);
    if (!g.nrec) { put_T(t, T_NOTHING); ty(t, (uint8_t)(64u - slen(t, 24) * 2u), 15); }
    const uint32_t ms = now();
    for (uint8_t r = 0; r < g.nrec; r++) {
        const rec_t *e = &g.rec[r];
        const uint8_t y = (uint8_t)(r * 7u + 4u);
        put_s(t, e->from, CALL); ty(t, 2, y);
        t[0] = '>'; t[1] = 0; ty(t, 28, y);
        if (e->to[0]) put_s(t, e->to, CALL); else put_T(t, T_ALL);
        ty(t, 34, y);
        put_Ti(t, T_TYPE, (uint8_t)(e->type - 1u)); ty(t, 64, y);
        ago(t, ms - e->t); ty(t, (uint8_t)(127u - slen(t, 6) * 4u), y);
    }
    dots(0, 32);
    cnt(put_T(t, T_RELAYED), g.n_relayed); cap(t, 1, 36);
    cnt(put_T(t, T_DROPPED), g.n_dropped); cap(t, 51, 36);
    char *o = put_T(t, T_TX); o = num(o, g.txpct > 99u ? 99u : g.txpct); *o++ = '%'; *o = 0;
    cap(t, (uint8_t)(124u - slen(t, 12) * 4u), 36);
    dots(0, 44);
    put_T(t, T_KEY_F); uint8_t x = cap(t, 1, 49);
    put_T(t, g.act ? T_SETTINGS : T_STATIONS); ty(t, x, 49); x = (uint8_t)(x + slen(t, 16) * 4u + 4u);
    put_T(t, T_KEY_M); x = cap(t, x, 49); put_T(t, T_OK); ty(t, x, 49);
}

/* the stations it relays for: how long ago, how many frames relayed, -dBm */
static void draw_list(void)
{
    char t[TB];
    status(g.freq);
    icon(I_ANT, 5, 11, 3); icon(I_AGO, 7, 32, 3);
    put_T(t, T_RELAYED); ty(t, 52, 3); put_T(t, T_DBM); ty(t, 104, 3);
    dots(0, 10);
    const uint8_t page = g.sel >> 2, pages = (uint8_t)((g.n + 3u) >> 2);
    const uint32_t ms = now();
    for (uint8_t r = 0; r < 4u; r++) {
        const uint8_t i = (uint8_t)(page * 4u + r);
        if (i >= g.n) break;
        const st_t *e = &g.s[i];
        const uint8_t y = (uint8_t)(r * 8u + 13u);
        put_s(t, e->call, CALL); ty(t, 2, y);
        ago(t, ms - e->t); ty(t, 30, y);
        num(t, e->n); ty(t, 62, y);
        dbm(t, e->rssi); ty(t, 104, y);
        if (i == g.sel) inv(0, 127, (uint8_t)(y - 1u), (uint8_t)(y + 5u));
    }
    if (!g.n) { put_T(t, T_NOBODY); ty(t, (uint8_t)(64u - slen(t, 24) * 2u), 25); }
    dots(0, 45);
    put_T(t, T_KEY_EXIT); const uint8_t x = cap(t, 89, 49); put_T(t, T_BACK); ty(t, x, 49);   /* at the right, as everywhere */
    arrows(page, pages);
}

__attribute__((section(".text.entry"), used))
void blob_main(const app_api_t *api, state_t *st)
{
    A = api; G = st;
    A->display_clear();
    if (g.scr == SCR_MAIN) draw_main(); else draw_list();
    A->blit_full();
}
