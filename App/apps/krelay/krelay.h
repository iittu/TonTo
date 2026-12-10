/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KRelay's state, shared by the app and its screens (screens_blob.c). */
#ifndef KRELAY_H
#define KRELAY_H
#include <stdint.h>
#include <stdbool.h>
#include "app_api.h"
#include "krelay_assets.h"

#define CALL     6u
#define WORDS    36u                     /* 72 bytes: the modem's CRC is right for this length */
#define STATIONS 12u                     /* the stations it relays for: 3 pages of 4 */
#define RECENT   4u                      /* the last frames relayed, on the main screen */
#define SEEN     16u                     /* frames relayed lately: each goes out once */
#define SEEN_MS  1500u                   /* ... within 1.5 s: one hop has no echoes to stop; a sender's retry
                                            (same id, 2 s or more later) must go out again */
#define QUEUE    4u                      /* frames waiting for their turn */
#define STALE_MS 3000u                   /* a frame that could not go within 3 s is dropped: too late */
#define B_RELAYED 48u                    /* frame byte: 1 when relayed; 49-54 the relay's callsign */
enum { K_TEXT = 1, K_ACK = 2, K_PING = 4, K_PONG = 5, F_WIDE = 0x40 };   /* (3: an announcement of KChat 1.x-2.x, not sent by any K3 app) */
enum { SCR_MAIN, SCR_LIST, SCR_SET, SCR_EDIT };
enum { ACT_LIST, ACT_SET };

/* cfg.flags: bits 0-1 RELAY (0 SLOT 1, 1 SLOT 2, 2 OFF), bits 2-3 MIN BATTERY (0 off, 20 30 40 %),
   bits 4-5 TX LIMIT (0 off, 20 40 60 % of a minute), bit 6 LED off, bit 7 SCREEN auto off */
struct cfg { uint8_t ver; char me[CALL]; uint8_t flags; };
#define CF_RELAY(f) ((f) & 3u)
#define CF_MINBAT(f) (((f) >> 2) & 3u)
#define CF_LIMIT(f) (((f) >> 4) & 3u)

typedef struct { char call[CALL]; uint8_t rssi, n; uint32_t t; } st_t;       /* a station: -dBm, frames relayed */
typedef struct { char from[CALL], to[CALL]; uint8_t type; uint32_t t; } rec_t; /* a frame relayed */
typedef struct { char from[CALL]; uint8_t id, type, to0; uint32_t t; } seen_t;
typedef struct { uint16_t w[WORDS]; uint32_t at, t0; } q_t;                  /* a frame to send: when, heard when */

typedef struct {
    uint8_t  n, sel, rxn, rssi, scr, act, setsel, len, tap_key, tap_i, blink, mode, moment, qn, nrec, why, kn, kprev;
    uint8_t  kq[4];                      /* keys pressed while a frame goes out, done after it */
    bool     dirty, running, ledg;
    struct cfg cfg;
    char     line[CALL + 1];
    char     freq[8];
    uint32_t rx_t, tap_t, moment_t, minute_t, last_rx, tx_ms;   /* tx_ms: on the air in this minute */
    uint16_t n_relayed, n_dropped, n_ok, n_bad, n_lost;
    uint8_t  txpct;                      /* last minute's share on the air, % */
    uint16_t rx[WORDS];
    st_t     s[STATIONS];
    rec_t    rec[RECENT];
    seen_t   seen[SEEN];
    q_t      q[QUEUE];
    uint16_t saved[8];
} state_t;
/* why: 0 relaying, 1 RELAY OFF, 2 LOW BAT, 3 TX LIMIT - the status line says it */

typedef void (*blob_t)(const app_api_t *api, state_t *st);
#endif
