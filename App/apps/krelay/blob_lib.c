/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* The helpers of KRelay's screens, kept once in the assets: the app loads this library in front of a screen's part. */
#include "blob_common.h"
struct blob_ctx X;

/* icons, columns (rows 1-5): an antenna, an arrow going back round, a battery, an arrow up with
   bars (from me), an arrow down with bars (to me) */
const uint8_t ICON[] = {
    0x02, 0x24, 0x3E, 0x24, 0x02,
    0x1C, 0x22, 0x22, 0x22, 0x2A, 0x2C, 0x0E,
    0x3E, 0x22, 0x22, 0x22, 0x22, 0x22, 0x3E, 0x1C,
    0x08, 0x04, 0x3E, 0x04, 0x08, 0x00, 0x30, 0x00, 0x38, 0x00, 0x3C, 0x00, 0x3E,
    0x08, 0x10, 0x3E, 0x10, 0x08, 0x00, 0x30, 0x00, 0x38, 0x00, 0x3C, 0x00, 0x3E,
};

uint32_t now(void) { return A->ticks_ms(); }
uint8_t slen(const char *s, uint8_t max) { uint8_t n = 0; while (n < max && s[n]) n++; return n; }
char *put_T(char *o, uint16_t off) { A->asset_read(off, o, TEXT_MAX); while (*o) o++; return o; }
char *put_s(char *o, const char *s, uint8_t max) { while (max-- && *s) *o++ = *s++; *o = 0; return o; }
char *num(char *o, uint32_t v) { o = A->append_u32(o, v); *o = 0; return o; }
uint32_t udiv(uint32_t a, uint32_t b) { return (uint32_t)A->uidivmod(a, b); }
void ty(const char *s, uint8_t x, uint8_t y) { A->print_tiny(s, x, y, false, true); }
void px(uint8_t x, uint8_t y) { A->fb[y >> 3][x] |= (uint8_t)(1u << (y & 7u)); }
void inv(uint8_t x0, uint8_t x1, uint8_t y0, uint8_t y1)   /* frame pixels inverted, the corners left out */
{
    for (uint8_t x = x0; x <= x1; x++)
        for (uint8_t y = y0; y <= y1; y++)
            if (!((x == x0 || x == x1) && (y == y0 || y == y1))) A->fb[y >> 3][x] ^= (uint8_t)(1u << (y & 7u));
}
uint8_t cap(const char *t, uint8_t x, uint8_t y)  /* t in a tiny capsule, text row y; the next x */
{
    const uint8_t w = (uint8_t)(slen(t, 16) * 4u);
    ty(t, (uint8_t)(x + 2u), y);
    inv(x, (uint8_t)(x + w + 2u), (uint8_t)(y - 1u), (uint8_t)(y + 5u));
    return (uint8_t)(x + w + 5u);
}
void dots(uint8_t x0, uint8_t y) { for (uint8_t x = x0; x < 128u; x += 2u) px(x, y); }
void icon(uint8_t at, uint8_t w, uint8_t x, uint8_t y)   /* an icon's rows 1-5 at frame row y */
{
    for (uint8_t i = 0; i < w; i++)
        for (uint8_t b = 1; b < 6u; b++) if (ICON[at + i] >> b & 1u) px((uint8_t)(x + i), (uint8_t)(y + b - 1u));
}
char *put_Ti(char *o, uint16_t table, uint8_t i)   /* string i of a packed table (offsets first) */
{
    uint8_t off;
    A->asset_read((uint16_t)(table + i), &off, 1);
    return put_T(o, (uint16_t)(table + off));
}
/* the status line: t on the left; by the battery RELAY, OFF, LOW BAT or TX LIMIT */
void status(const char *left)
{
    char t[TB];
    A->status_clear();
    A->draw_battery();                                   /* first: where it begins (100% is a digit wider) */
    uint8_t x = 64;
    while (x < 127u && !A->status_line[x]) x++;
    x = (uint8_t)(x - 3u);                               /* capsules end 2 pixels before it */
    A->print_inverse(left, 2, 0, true, true, (uint8_t)(slen(left, 16) * 4u + 3u));
    put_Ti(t, T_WHY, g.why);
    const uint8_t x0 = (uint8_t)(x - slen(t, 16) * 4u - 1u);
    A->print_inverse(t, x0, 0, true, true, x);
    if (!g.why && g.blink) {                            /* relaying: a ball sending waves before RELAY, blinking */
        static const uint8_t ICON[15] = { 0x1C, 0x22, 0, 0x1C, 0x22, 0, 0x1C, 0x1C, 0x1C, 0, 0x22, 0x1C, 0, 0x22, 0x1C };   /* (( ball )) */
        for (uint8_t i = 0; i < 15u; i++) A->status_line[x0 - 19u + i] |= ICON[i];   /* 4 px before the capsule */
    }
    A->blit_status();
}
