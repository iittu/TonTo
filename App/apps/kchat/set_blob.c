/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KChat's settings, a code blob: ACK to everyone (ONE / ALL / OFF), repeats when off (1-3),
 * beep, LED, CLEAR CHAT (last), callsign. UP / DOWN choose, MENU changes (on CALLSIGN: edits it in
 * the chat's edit line), EXIT goes back. Each change is saved at once (it survives a power-off). */
#include "blob_common.h"
#ifndef BLOB_NAME
#define BLOB_NAME blob_main
#endif
#define ITEMS 6u                                         /* then a line and three statistics */

/* items 1-4 as fields: where in cfg.flags, how many values, and where their names start in
   T_SET_VAL: ONE ALL OFF 1 2 3 ON OFF DISABLED; item 5 is CLEAR CHAT */
static const uint8_t SHIFT[4] = { 0, 2, 5, 6 }, NVAL[4] = { 3, 3, 2, 2 }, VBASE[4] = { 0, 3, 6, 6 };   /* GROUP DELIVERY REPEATS SOUND LED */

BLOB_ENTRY
void BLOB_NAME(const app_api_t *api, state_t *st, char *t, uint8_t key)
{
    A = api; G = st;
    uint8_t *f = &g.cfg.flags;
    if (key != 0xFF) {
        if (key == APP_KEY_UP && g.setsel) g.setsel--;  /* as the radio's menu lists */
        else if (key == APP_KEY_DOWN && g.setsel < ITEMS - 1u) g.setsel++;
        else if (key == APP_KEY_EXIT) g.scr = SCR_CHAT;
        else if (key == APP_KEY_MENU) {
            if (!g.setsel) {                             /* the name: in the chat's edit line */
                g.scr = SCR_CHAT; g.ed = ED_CALL; g.mode = 0; g.tap_key = 0xFF;
                g.len = slen(g.cfg.me, CALL); copy(g.line, g.cfg.me, g.len);
                return;
            }
            if (g.setsel == 5u) { if (!g.wait) { g.n = 0; g.sel = 0xFF; } return; }   /* CLEAR CHAT (not while one waits) */
            const uint8_t k = (uint8_t)(g.setsel - 1u), sh = SHIFT[k], m = NVAL[k] == 2u ? 1u : 3u;
            uint8_t *p = f;                              /* the next value, round */
            uint8_t v = (uint8_t)(((*p >> sh) & m) + 1u);
            if (v >= NVAL[k]) v = 0;
            *p = (uint8_t)((*p & ~(m << sh)) | (v << sh));
            A->cfg_save((const uint8_t *)&g.cfg, sizeof g.cfg);
        }
        return;
    }
    put_T(t, T_SETTINGS); status(t);
    const uint8_t top = g.setsel < 4u ? 0u : g.setsel;   /* the last two items scroll the rest in (to a line under them);
                                                            2.0 put the selected one above the screen */
    const uint16_t *n = &g.b->n_ok;
    for (uint8_t r = 0; r < 6u; r++) {
        const uint8_t i = (uint8_t)(top + r), y = (uint8_t)(r * 8u + 1u);
        if (i < ITEMS) {
            put_Ti(t, T_SET_ITEM, i); ty(t, 4, y);
            if (i == 5u) t[0] = 0;                       /* CLEAR CHAT: no value */
            else if (i) { const uint8_t k = (uint8_t)(i - 1u); put_Ti(t, T_SET_VAL, k == 1u && CF_ACK(*f) != 2u ? 8u : (uint8_t)(VBASE[k] + ((*f >> SHIFT[k]) & (NVAL[k] == 2u ? 1u : 3u)))); }
            else put_s(t, g.cfg.me, CALL);
            ty(t, 92, y);
            if (i == g.setsel) inv(0, 127, (uint8_t)(r * 8u), (uint8_t)(r * 8u + 6u));
        } else if (i == ITEMS || i == ITEMS + 4u) hdots(0, 127, (uint8_t)(y + 2u));   /* a line, the statistics, a line */
        else if (i < ITEMS + 4u) {
            put_Ti(t, T_STAT, (uint8_t)(i - ITEMS - 1u)); cap(t, 4, y);
            char *o = A->append_u32(t, n[i - ITEMS - 1u]); *o = 0;
            ty(t, (uint8_t)(126u - slen(t, 6) * 4u), y);
        }
    }
    keys(t, T_KEY_MENU, T_CHANGE);
}
