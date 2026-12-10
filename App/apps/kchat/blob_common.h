/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* For KChat's screens, code blobs: a screen (only its own static data, no libgcc calls) is kept
 * in the assets with the list of its absolute addresses; the app copies the helper library
 * (blob_lib.c) and the screen behind it into the stack, moves the addresses to where they run
 * and calls the screen. */
#ifndef BLOB_COMMON_H
#define BLOB_COMMON_H
#include "kchat.h"
#define g (*G)
/* in the library (blob_lib.c) */
extern const app_api_t *A;
extern state_t *G;
uint8_t slen(const char *s, uint8_t max);
char *put_T(char *o, uint16_t off);
char *put_s(char *o, const char *s, uint8_t max);
void ty(const char *s, uint8_t x, uint8_t y);
void copy(char *d, const char *s, uint8_t n);
void hdots(uint8_t x0, uint8_t x1, uint8_t y);
void inv(uint8_t x0, uint8_t x1, uint8_t y0, uint8_t y1);   /* frame pixels inverted, the corners left out */
char *put_Ti(char *o, uint16_t table, uint8_t i);         /* string i of a packed table */
uint8_t cap(const char *t, uint8_t x, uint8_t y);           /* t in a tiny capsule, text row y; the next x */
void status(const char *t);                                 /* the status line: t in a capsule, MESSAGE / WAIT n / WRONG BW */
char *put_u(char *o, uint32_t v);
void frac(char *o, uint32_t a, uint32_t b);                 /* "a/b" */
void keys(char *t, uint16_t k1, uint16_t l1);              /* the bottom line: [k1] l1 ... [EXIT] BACK at the right */
#ifndef BLOB_ENTRY
#define BLOB_ENTRY __attribute__((section(".text.entry"), used))
#endif
#endif
