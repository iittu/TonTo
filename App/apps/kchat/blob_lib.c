/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* The helpers the three screens use, kept once in the assets: the app loads this library in front
 * of a screen's code, which is linked against it at that place (blob_lib.ld). */
#include "blob_common.h"
const app_api_t *A;
state_t *G;
uint8_t slen(const char *s, uint8_t max) { uint8_t n = 0; while (n < max && s[n]) n++; return n; }
char *put_T(char *o, uint16_t off) { A->asset_read(off, o, TEXT_MAX); while (*o) o++; return o; }
char *put_s(char *o, const char *s, uint8_t max) { while (max-- && *s) *o++ = *s++; *o = 0; return o; }
void ty(const char *s, uint8_t x, uint8_t y) { A->print_tiny(s, x, y, false, true); }
void copy(char *d, const char *s, uint8_t n) { while (n--) *d++ = *s++; }
void hdots(uint8_t x0, uint8_t x1, uint8_t y)
{
    uint8_t *p = A->fb[y >> 3];
    const uint8_t bit = (uint8_t)(1u << (y & 7u));
    for (uint8_t x = x0; x <= x1; x += 2) p[x] |= bit;
}
/* a capsule: frame pixels x0-x1, y0-y1 inverted, the corners left out */
void inv(uint8_t x0, uint8_t x1, uint8_t y0, uint8_t y1)
{
    for (uint8_t x = x0; x <= x1; x++)
        for (uint8_t y = y0; y <= y1; y++)
            if (!((x == x0 || x == x1) && (y == y0 || y == y1))) A->fb[y >> 3][x] ^= (uint8_t)(1u << (y & 7u));
}
char *put_Ti(char *o, uint16_t table, uint8_t i)     /* string i of a packed table */
{
    uint8_t k;
    A->asset_read((uint16_t)(table + i), &k, 1);
    A->asset_read((uint16_t)(table + k), o, PACKED_MAX);
    while (*o) o++;
    return o;
}
uint8_t cap(const char *t, uint8_t x, uint8_t y)
{
    const uint8_t w = (uint8_t)(slen(t, 12) * 4u);
    ty(t, (uint8_t)(x + 2u), y);
    inv(x, (uint8_t)(x + w + 2u), (uint8_t)(y - 1u), (uint8_t)(y + 5u));
    return (uint8_t)(x + w + 5u);                        /* where the next one may go */
}
/* the status line, on every screen: t in a capsule; by the battery (2 pixels from it) MESSAGE
   while something is unread (blinking), WAIT n (seconds till a message may go) or WRONG BW */
void status(const char *t)
{
    A->status_clear();
    A->draw_battery();                                   /* first: where it begins (100% is a digit wider) */
    uint8_t end = 64;
    while (end < 127u && !A->status_line[end]) end++;
    A->print_inverse(t, 2, 0, true, true, (uint8_t)(slen(t, 18) * 4u + 3u));
    char m[12];
    m[0] = 0;
    if (g.unread && !g.blink) put_T(m, T_NEW_MSG);
    else if (g.wait) {
        const int32_t left = (int32_t)(g.wait_until - A->ticks_ms());
        put_u(put_T(m, T_WAIT), left > 0 ? (uint32_t)(left + 1023) >> 10 : 0u);   /* seconds (ms / 1024: near enough) */
    } else if (g.wrongbw) put_T(m, T_WRONG_BW);
    if (m[0]) {
        const uint8_t w = (uint8_t)(slen(m, 12) * 4u);
        end = (uint8_t)(end - 3u);                       /* the capsule ends 2 pixels before the battery */
        A->print_inverse(m, (uint8_t)(end - w - 1u), 0, true, true, end);
    }
    A->blit_status();
}
char *put_u(char *o, uint32_t v) { o = A->append_u32(o, v); *o = 0; return o; }
void frac(char *o, uint32_t a, uint32_t b) { o = put_u(o, a); *o++ = '/'; put_u(o, b); }   /* "a/b" */

/* the bottom line of a screen: [k1] l1 on the left, [EXIT] BACK on the right (one copy, here) */
void keys(char *t, uint16_t k1, uint16_t l1)
{
    put_T(t, k1);         const uint8_t x = cap(t, 1, 49);
    put_T(t, l1);         ty(t, x, 49);
    put_T(t, T_KEY_EXIT); cap(t, 89, 49);
    put_T(t, T_BACK);     ty(t, 111, 49);
}
