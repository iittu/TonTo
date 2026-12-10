/* APRS Link fork: copy of aprs_profile.h from upstream armel/uv-k1-k5v3-firmware-custom
 * v6.3.0 (App/apps/aprs_profile.h). See notes/APRS_LINK_PLAN.md for what differs.
 * APRS Link changes: Copyright 2026 TA6YCE, Apache License 2.0. */
#ifndef APPS_APRSLINK_PROFILE_H
#define APPS_APRSLINK_PROFILE_H

/* Mutable APRS TX asset block.  APRS Edit owns the UI; APRS TX only consumes
 * this fixed layout when it builds a frame. Bump the marker whenever a field
 * gains values an older APRS TX would reject: the configuration proxy then
 * finds no target and APRS Edit shows "TX/FW MISMATCH" instead of saving. */
#define APRS_PROFILE_MAGIC        0x37435041u /* "APC7": path 3 = ARISS */
#define APRS_PROFILE_LEN          117u
#define APRS_COMMENT_MAX          89u
#define APRS_POS_DIGITS           13u
#define APRS_CALL_MAX             6u

#define APRS_PROFILE_COMMENT_LEN  4u
#define APRS_PROFILE_ROUTE        5u  /* path in bits 5:4, SSID in bits 3:0 */
#define APRS_PROFILE_SYMBOL       6u
#define APRS_PROFILE_HEMI         7u
#define APRS_PROFILE_POS          8u
#define APRS_PROFILE_COMMENT      21u
#define APRS_PROFILE_CALL_LEN     110u
#define APRS_PROFILE_CALL         111u

/* APRS overlay hand-off protocol.  TX asks the editor to return after saving;
 * the profile itself stays in the configuration proxy, not in the mailbox. */
#define APRS_LINK_APP_NAME        "APRS Link"
#define APRS_TX_APP_NAME          "APRS Link TX"
#define APRS_EDIT_APP_NAME        "APRS Link Ed"
#define APRS_HANDOFF_EDIT_RETURN  1u

/* The label the three APRS Link apps show (3x5 font, 4 px per character).
 * At most 7 characters: APRS Link TX has 28 px free in its status bar. */
#define APRS_LINK_BRAND           "YCE fix"
#define APRS_LINK_BRAND_W         (4u * (sizeof APRS_LINK_BRAND - 1u))
_Static_assert(sizeof APRS_LINK_BRAND - 1u <= 7u, "APRS Link label too long");

/* APRS Link hand-off protocol (notes/APRS_LINK_PLAN.md).
 * APRS Link -> APRS Link TX: one command byte. No message (or a menu launch)
 * opens the settings screen.
 * APRS Link TX -> APRS Link: after LINK_CMD_SEND, two bytes {result, tx_state
 * denial code}; from the settings screen, an empty message. */
#define LINK_CMD_SEND             1u
#define LINK_RET_SENT             0u  /* == APRS Link TX ST_IDLE   */
#define LINK_RET_DENIED           2u  /* == APRS Link TX ST_DENIED */
#define LINK_RET_NOCALL           3u  /* == APRS Link TX ST_NOCALL */
#define LINK_RET_LEN              2u

_Static_assert(APRS_PROFILE_POS + APRS_POS_DIGITS == APRS_PROFILE_COMMENT &&
               APRS_PROFILE_COMMENT + APRS_COMMENT_MAX == APRS_PROFILE_CALL_LEN &&
               APRS_PROFILE_CALL + APRS_CALL_MAX == APRS_PROFILE_LEN,
               "APRS profile layout must match its declared length");

#endif
