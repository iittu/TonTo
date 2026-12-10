/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KLink's state, shared by the app and its screens (screens_blob.c). */
#ifndef KLINK_H
#define KLINK_H
#include <stdint.h>
#include <stdbool.h>
#include "app_api.h"
#include "klink_assets.h"

#define CALL     6u
#define WORDS    36u                     /* 72 bytes: the modem's CRC is right for this length */
#define STATIONS 12u                     /* 3 pages of 4 */
#define SLOT_MS  760u
#define WAIT_ALL 13500u                  /* PONGs in 16 slots */
#define WAIT_ONE 2500u                   /* one station answers at once */
#define RELAY_MS 3500u                   /* more when a relay is heard (slot 1 or 2: up to 1.8 s each way) */
enum { K_PING = 4, K_PONG = 5, F_NOACK = 0x20, F_WIDE = 0x40 };
enum { SCR_LIST, SCR_DETAIL, SCR_SET, SCR_EDIT };
enum { ACT_ALL, ACT_OPEN, ACT_SET };   /* F on the list (2.2 also had PING <one>: the detail page has it) */
#define SILENT(e) ((e)->via >= 6u)       /* three rounds without an answer */

/* a station: in = how we hear it, out = how it heard our PING (-dBm, 0 none yet: last, best,
   worst), bat 0xFF none, PINGs sent to it and answered, frames heard from it */
typedef struct {
    char     call[CALL];
    uint8_t  in, in_best, in_worst, out, out_best, out_worst, bat, sent, answered, frames,
             pid, ans, fol,              /* the round (a PING and its follow-ups) it was counted in, answered
                                            in, and asked again in */
             via;                        /* bit 0: its last frame came through the relay; bits 1-2: the rounds in a row
                                            it was asked in and did not answer (3: no more follow-ups until it is heard
                                            again) - in one byte: the record stays 24 bytes */
    uint32_t t;
} st_t;

/* cfg.flags: bits 0-2 AUTO PING (0 off, 1-5 15 s 30 s 1 min 2 min 5 min; not kept), bit 3 LED off,
   bit 4 ANSWER PINGS off, bit 5 ORDER first heard (else last heard) */
struct cfg { uint8_t ver; char me[CALL]; uint8_t flags; };

typedef struct {
    uint8_t  n, sel, rxn, rssi, id, scr, act, setsel, len, tap_key, tap_i, need, got, wrongbw, blink, mode, moment,
             round;                      /* the id of the last PING asked by the user or AUTO PING */
    bool     follow;                     /* its follow-ups are going: the ones that did not answer, asked once more */
    bool     dirty, running, wait, pong_on, ledg;
    struct cfg cfg;
    char     line[CALL + 1];
    char     freq[8];
    char     pong_to[CALL];
    uint8_t  pong_id, pong_txt[3], pong_fl;   /* pong_fl: F_DIRECT (0x80) - a PING to everyone heard directly */
    uint32_t rx_t, wait_until, pong_at, auto_at, tap_t, moment_t, other_ping;   /* other_ping: another's PING heard */
    char     relay[CALL];                /* the relay heard (its callsign), zeros: none */
    uint32_t relay_t;                    /* when a relayed frame was last heard (5 minutes without: forgotten) */
    char     via[20];                    /* VIA LZ0RL -95: the relay and its last frame's signal, for the detail */
    uint16_t n_ok, n_bad, n_lost;
    uint16_t rx[WORDS];
    st_t     s[STATIONS];
    uint16_t saved[8];
} state_t;

typedef void (*blob_t)(const app_api_t *api, state_t *st);
#endif
