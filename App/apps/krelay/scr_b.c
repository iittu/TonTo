/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KRelay's screens, part B (settings and the callsign): a code blob behind the helper library. */
#include "blob_common.h"


static void keys2(uint16_t k1, const char *l1, uint16_t k2, uint16_t l2)   /* [k1] l1 ... [k2] l2 at the right */
{
    char t[TB];
    put_T(t, k1); uint8_t x = cap(t, 1, 49); ty(l1, x, 49);   /* the keys' row as on the list (and KChat's) */
    put_T(t, k2); x = cap(t, 89, 49); put_T(t, l2); ty(t, x, 49);
}

static uint8_t set_top(void) { return g.setsel < 4u ? 0u : g.setsel; }   /* the last two scroll the statistics in */
static void draw_set(void)
{
    char t[TB];
    put_T(t, T_SETTINGS); status(t);
    const uint16_t *n = &g.n_ok;                         /* (RELAYED and DROPPED are on the main screen) */
    const uint8_t f = g.cfg.flags;
    for (uint8_t r = 0; r < 6u; r++) {
        const uint8_t i = (uint8_t)(set_top() + r), y = (uint8_t)(r * 8u + 1u);
        if (i < 6u) {                                    /* CALLSIGN RELAY MIN BATTERY TX LIMIT LED SCREEN */
            put_Ti(t, T_SET_ITEM, i); ty(t, 4, y);
            t[0] = 0;
            if (i == 0) put_s(t, g.cfg.me, CALL);
            else if (i == 1) put_Ti(t, T_RELAY_VAL, CF_RELAY(f));
            else if (i == 2) put_Ti(t, T_PCT_VAL, CF_MINBAT(f));
            else if (i == 3) { static const uint8_t L[4] = { 0, 1, 3, 4 }; put_Ti(t, T_PCT_VAL, L[CF_LIMIT(f)]); }
            else if (i == 4) put_Ti(t, T_ONOFF, (uint8_t)((f >> 6) & 1u));
            else put_Ti(t, T_SCREEN_VAL, (uint8_t)(f >> 7));
            ty(t, (uint8_t)(126u - slen(t, 12) * 4u), y);
            if (i == g.setsel) inv(0, 127, (uint8_t)(r * 8u), (uint8_t)(r * 8u + 6u));
        } else if (i == 6u || i == 10u) dots(0, (uint8_t)(y + 2u));
        else if (i < 10u) {
            put_Ti(t, T_STAT, (uint8_t)(i - 7u)); cap(t, 6, y);
            num(t, n[i - 7u]); ty(t, (uint8_t)(126u - slen(t, 6) * 4u), y);
        }
    }
    put_T(t, T_SELECT); keys2(T_KEY_MENU, t, T_KEY_EXIT, T_BACK);
}
static void draw_edit(void)
{
    char t[TB];
    put_Ti(t, T_SET_ITEM, 0); status(t);                 /* CALLSIGN */
    icon(I_ANT, 5, 61, 6);                               /* an antenna, and what it is for, centred */
    for (uint8_t i = 0; i < 2u; i++) {
        put_T(t, i ? T_CALL_2 : T_CALL_1);
        ty(t, (uint8_t)(64u - slen(t, 24) * 2u), (uint8_t)(16u + i * 8u));
    }
    put_T(t, (uint16_t)(T_MODE + g.mode * T_MODE_STRIDE)); ty(t, 3, 42); A->draw_rect(A->fb, 0, 40, 16, 48, true);
    dots(20, 40); dots(20, 48);
    uint8_t x;
    if (g.moment) {                                      /* a moment's word: [F] DELETE, [*] UPPERCASE / NUMERIC */
        put_T(t, g.moment == 1u ? T_KEY_F : T_KEY_STAR); x = cap(t, 20, 42);
        put_T(t, g.moment == 1u ? T_DELETE : (uint16_t)(T_MODE + g.mode * T_MODE_STRIDE)); ty(t, x, 42);   /* [*]: the mode as in its box */
    } else if (g.tap_key != 0xFF) {                      /* the key's letters, the one now in a capsule */
        char k[KEYMAP_STRIDE];
        A->asset_read((uint16_t)(KEYMAP + g.tap_key * KEYMAP_STRIDE), k, KEYMAP_STRIDE);
        x = 22;
        for (uint8_t i = 0; k[i] && i < KEYMAP_STRIDE; i++) {
            t[0] = k[i]; t[1] = 0;
            if (i == g.tap_i) x = (uint8_t)(cap(t, (uint8_t)(x - 2u), 42) + 1u); else { ty(t, x, 42); x = (uint8_t)(x + 6u); }
        }
    } else { put_T(t, T_KEY_M); x = cap(t, 20, 42); put_T(t, T_APPLY); ty(t, x, 42); }
    char *o = num(t, g.len); *o++ = '/'; *o++ = '6'; *o = 0; ty(t, (uint8_t)(127u - slen(t, 8) * 4u), 42);
    o = put_s(t, g.line, g.len);
    if (g.len < CALL) { *o++ = g.blink ? ' ' : '_'; *o = 0; }
    ty(t, 0, 50);
}

__attribute__((section(".text.entry"), used))
void blob_main(const app_api_t *api, state_t *st)
{
    A = api; G = st;
    A->display_clear();
    if (g.scr == SCR_SET) draw_set(); else draw_edit();
    A->blit_full();
}
