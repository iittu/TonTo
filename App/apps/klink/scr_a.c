/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KLink's screens, part A (first two screens): a code blob behind the helper library. */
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


static void pinging(uint8_t x)                           /* PINGING..., blinking while it waits for the answers */
{
    if (g.wait && g.blink) { char t[TB]; put_T(t, T_PINGING); cap(t, x, 49); }
}

static void draw_list(void)
{
    char t[TB];
    status(g.freq);
    icon(I_ANT, 5, 11, 3); icon(I_AGO, 7, 32, 3); icon(I_BAT, 8, 52, 3); icon(I_UP, 13, 75, 3); icon(I_DOWN, 13, 103, 3);   /* 1 px over the line */
    dots(0, 10);
    if (!g.n) { put_T(t, T_EMPTY); ty(t, 32, 25); }
    const uint8_t page = g.sel >> 2, pages = (uint8_t)((g.n + 3u) >> 2);
    const uint32_t ms = now();
    for (uint8_t r = 0; r < 4u; r++) {
        const uint8_t i = (uint8_t)(page * 4u + r);
        if (i >= g.n) break;
        const st_t *e = &g.s[i];
        const uint8_t y = (uint8_t)(r * 8u + 13u);
        put_s(t, e->call, CALL); ty(t, 2, y);
        ago(t, ms - e->t); ty(t, 30, y);
        if (e->bat != 0xFF) { char *o = num(t, e->bat); *o++ = '%'; *o = 0; ty(t, 52, y); }
        else { t[0] = '-'; t[1] = 0; ty(t, 55, y); }     /* not known (no PONG yet): a dash under the icon's middle */
        dbm(t, e->out); ty(t, e->out ? 76 : 80, y);       /* none: a dash under the icon's middle */
        dbm(t, e->in); ty(t, e->in ? 102 : 108, y);
        if (i == g.sel) inv(0, 127, (uint8_t)(y - 1u), (uint8_t)(y + 5u));
    }
    dots(0, 45);
    /* [F] action [M] OK, the page arrows at the right */
    put_T(t, T_KEY_F); uint8_t x = cap(t, 1, 49);
    put_T(t, g.act == ACT_ALL ? T_PING_ALL : g.act == ACT_OPEN ? T_OPEN : T_SETTINGS);
    ty(t, x, 49); x = (uint8_t)(x + slen(t, 16) * 4u + 4u);
    put_T(t, T_KEY_M); x = cap(t, x, 49); put_T(t, T_OK); ty(t, x, 49);
    pinging(82);                                         /* at the right, left of the page arrows */
    if (page + 1u < pages) for (uint8_t i = 0; i < 5u; i++) for (uint8_t y = 0; y < 3u; y++) if (i >= y && i <= 4u - y) px((uint8_t)(122u + i), (uint8_t)(50u + y));
    if (page) for (uint8_t i = 0; i < 5u; i++) for (uint8_t y = 0; y < 3u; y++) if (i >= 2u - y && i <= 2u + y) px((uint8_t)((page + 1u < pages ? 116u : 122u) + i), (uint8_t)(50u + y));
}

/* a signal: the arrow, S units (IARU, above 30 MHz: S9 = -93 dBm, 6 dB a unit), dBm, a bar */
static void signal(uint8_t ic, uint8_t r, uint8_t y)
{
    char t[8];
    icon(ic, 13, 1, (uint8_t)(y - 1u));
    if (!r) { t[0] = '-'; t[1] = 0; ty(t, 18, y); return; }
    char *o = t;
    if (r < 93u) { *o++ = 'S'; *o++ = '9'; *o++ = '+'; *o = 0; }
    else { const uint32_t u = udiv((uint32_t)(r - 93u) + 5u, 6u); *o++ = 'S'; num(o, u > 9u ? 0u : 9u - u); }
    ty(t, 18, y); dbm(t, r); ty(t, 34, y);
    const uint8_t n = r >= 130u ? 0u : r <= 70u ? 10u : (uint8_t)udiv(130u - r, 6u);   /* 10 parts: -130 .. -70 dBm */
    for (uint8_t k = 0; k < 10u; k++)
        for (uint8_t yy = 0; yy < 5u; yy++)
            for (uint8_t xx = 0; xx < 3u; xx++)
                if (k < n || yy == 0 || yy == 4 || xx != 1) px((uint8_t)(86u + k * 4u + xx), (uint8_t)(y + yy));
}
static void draw_detail(void)
{
    char t[TB];
    const st_t *e = &g.s[g.sel];
    put_s(t, e->call, CALL); status(t);
    signal(I_UP, e->out, 4); signal(I_DOWN, e->in, 12);
    char *o;
    if (e->via & 1u) ty(g.via, (uint8_t)(127u - slen(g.via, 20) * 4u), 12);   /* to me: - ... VIA LZ0RL -95 at the right, where the
                                                            bar is, growing leftwards (only through the relay) */
    o = put_T(t, T_BEST); o = dbm(o, e->out_best); *o++ = '/'; dbm(o, e->in_best); ty(t, 2, 21);
    o = put_T(t, T_WORST); o = dbm(o, e->out_worst); *o++ = '/'; dbm(o, e->in_worst); ty(t, 66, 21);
    o = put_T(t, T_ANSWERED); o = num(o, e->answered); *o++ = '/'; o = num(o, e->sent);
    if (e->sent) { *o++ = ' '; *o++ = ' '; o = num(o, udiv(e->answered * 100u, e->sent)); *o++ = '%'; *o = 0; }
    ty(t, 2, 29);
    if (e->bat != 0xFF) { icon(I_BAT, 8, 92, 29); o = num(t, e->bat); *o++ = '%'; *o = 0; ty(t, 103, 29); }
    o = put_T(t, T_HEARD);
    o = ago(o, now() - e->t); put_T(o, T_AGO); ty(t, 2, 37);
    o = num(t, e->frames); put_T(o, T_FRAMES); ty(t, (uint8_t)(127u - slen(t, 16) * 4u), 37);
    dots(0, 45);
    put_T(t, T_PING); keys2(T_KEY_MENU, t, T_KEY_EXIT, T_BACK);
    pinging(47);                                         /* in the middle between PING and EXIT BACK */
}

__attribute__((section(".text.entry"), used))
void blob_main(const app_api_t *api, state_t *st)
{
    A = api; G = st;
    A->display_clear();
    if (g.scr == SCR_LIST) draw_list(); else draw_detail();
    A->blit_full();
}
