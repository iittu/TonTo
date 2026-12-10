/* Copyright 2026 Georgi Dobrishinov
 * Licensed under the Apache License, Version 2.0 (see LICENSE). */
/* KChat: what the app and its code blobs (screens kept in the assets) share */
#ifndef KCHAT_H
#define KCHAT_H
#include <stdint.h>
#include <stdbool.h>
#include "app_api.h"                     /* sdk/ here, App/apps/ in the firmware tree */
#include "kchat_assets.h"

#define CALL      6u
#define TXT       32u
#define WORDS     36u                    /* 72 bytes: the BK4829's CRC check is right for this length */
#define HIST      20u                    /* 4 pages of 5: the stack (35 went over it on a radio, from the Apps menu) */
#define HEARD     6u

enum { T_TEXT = 1, T_ACK = 2, T_PING = 4, T_PONG = 5 };   /* frame type, low nibble (3: the announcement of 1.x-2.x, gone) */
enum { F_ACKALL = 0x10, F_NOACK = 0x20, F_WIDE = 0x40, F_DIRECT = 0x80 };   /* frame flags, high nibble (F_ACKALL:
                                                            every receiver answers, in 16 slots; F_WIDE: sent 25 kHz;
                                                            F_DIRECT on an ACK / PONG: heard directly, a relay skips it) */
enum { S_RX, S_WAIT, S_ACK, S_FAIL, S_BLOCKED, S_SENT };
enum { ED_MSG, ED_TO, ED_CALL };
enum { SCR_CHAT, SCR_VIEW, SCR_SET };

/* cfg.flags: bits 0-1 delivery to everyone (0 one, 1 all, 2 off), bits 2-3 repeats when off - 1,
   bit 4 unused (was announce at start), bit 5 sound off, bit 6 LED off (the bandwidth is the VFO's) */
#define CF_ACK(f)   ((f) & 3u)
#define CF_REPS(f)  ((((f) >> 2) & 3u) + 1u)
#define CF_QUIET    0x20u
#define CF_NOLED    0x40u

/* who: the sender, or for ours the (first) station that acknowledged; ackn: how many did */
typedef struct { uint8_t st, id, ackn; char who[CALL]; char to[CALL]; char text[TXT + 1]; uint8_t via; } msg_t;   /* via: through the relay */
typedef struct {                         /* in app_main's stack, outside the overlay */
    msg_t h[HIST]; uint16_t rx[WORDS]; char heard[HEARD][CALL];
    uint16_t saved[8];
    uint16_t n_ok, n_bad, n_lost;        /* frames: good, CRC bad, never ended (the settings show them) */
    char     acked[8][CALL];             /* who delivered our last message (ALL: the first four) */
    char     relay[CALL];                /* the relay heard (its callsign) */
} big_t;

struct cfg { uint8_t ver; char me[CALL]; char last[CALL]; uint8_t flags, id; };   /* id: the last message's; last: unused
                                                            since 2.4 (kept: the layout stays version 2) */

typedef struct {                         /* in app_main's stack too: the overlay's 4 KiB stay code */
    uint8_t  n, sel, page, nheard, rxn, mode, ed, tries, scr, setsel;   /* bytes first: */
    uint8_t  len, tap_key, tap_i, id, wait_id, wait_ix, ack_id, kn, kprev;    /* Thumb byte loads */
    uint8_t  unread, blink, rssi, ack_type;   /* +: -dBm of the frame coming in; T_ACK or T_PONG */
    uint8_t  wrongbw, tmax, need, ttype, relay;   /* ttype: the waiting message's frame type; relay: one heard */        /* a frame came with the other bandwidth; tries of the waiting message;
                                            ALL: the stations heard when it went (all answered: stop waiting) */
    bool     dirty, running, wait, ack_on, ack_grp, ledg;                     /* reach offset 31 */
    uint8_t  kq[4];                      /* keys pressed while busy (a frame going out) */
    big_t   *b;
    uint32_t tap_t, wait_until, ack_at, rx_t;   /* rx_t: when a frame last brought words */
    char     to[CALL];                   /* zeros: everyone */
    char     ack_to[CALL];
    char     ack_txt[3];                 /* a PONG: battery % and -dBm, each + 1 (never NUL) */
    struct cfg cfg;
    char     line[TXT + 1];              /* the edit line */
    char     freq[8];                    /* the frequency the radio is on, as 434.500 */
} state_t;

/* a code blob: key 0xFF draws its screen, any other key is handled by it */
typedef void (*blob_t)(const app_api_t *api, state_t *st, char *t, uint8_t key);
#endif
