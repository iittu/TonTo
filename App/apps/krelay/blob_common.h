/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* For KRelay's screens, code blobs: a helper library (blob_lib.c), loaded first, and a screen part behind it
 * (scr_a.c, scr_b.c), linked against it at that place (blob_lib.ld). The stack holds the library and ONE part. */
#ifndef BLOB_COMMON_H
#define BLOB_COMMON_H
#include "krelay.h"

#define TB (TEXT_MAX + 24u)

/* in the library. The API and the state in ONE object: a function that uses both then needs one address
   in its literal pool, not two - and each such address is also an entry in the parts' relocation lists */
extern struct blob_ctx { const app_api_t *api; state_t *st; } X;
#define A (X.api)
#define G (X.st)
#define g (*X.st)
extern const uint8_t ICON[];
enum { I_ANT = 0, I_AGO = 5, I_BAT = 12, I_UP = 20, I_DOWN = 33 };
uint32_t now(void);
uint8_t slen(const char *s, uint8_t max);
char *put_T(char *o, uint16_t off);
char *put_s(char *o, const char *s, uint8_t max);
char *num(char *o, uint32_t v);
uint32_t udiv(uint32_t a, uint32_t b);
void ty(const char *s, uint8_t x, uint8_t y);
void px(uint8_t x, uint8_t y);
void inv(uint8_t x0, uint8_t x1, uint8_t y0, uint8_t y1);
uint8_t cap(const char *t, uint8_t x, uint8_t y);
void dots(uint8_t x0, uint8_t y);
void icon(uint8_t at, uint8_t w, uint8_t x, uint8_t y);
char *put_Ti(char *o, uint16_t table, uint8_t i);
void status(const char *left);
#endif
