# APRS Link TX

The transmitter of the APRS Link family. Start with the main README:
[APRS Link](../aprslink/README.md). Install all three apps.

APRS Link TX is a copy of armel's APRS TX 1.7 (firmware v6.3.0). The frame,
the AFSK modulator, the tone level and the twist are unchanged; see the
original APRS TX README for how it transmits and how to adjust level and twist.

## Two modes

The mode depends on how the app was opened:

| Opened by | Mode |
|---|---|
| APRS Link, `PTT` / `MENU` | **Send**: sends one frame (`TRANSMIT` in the status bar), hands the result back to APRS Link and closes. Nothing to press |
| APRS Link `0`, APRS Link Ed's `EXIT`, or the Apps menu | **Settings** screen, below |

## Settings screen

| Key | Action |
|---|---|
| `PTT` or `MENU` | Send one test frame now (no clear-channel wait), stay on this screen |
| `1` / `F` then `1` | Tone level (deviation) up / down |
| `2` / `F` then `2` | Twist up / down |
| `*` | Scroll view / compact view |
| `UP` / `DOWN` (held) | Scroll the frame (UV-K1: `LEFT` / `RIGHT`) |
| `0` | APRS Link Ed (profile editor); its `EXIT` comes back here |
| `EXIT` | Save level, twist and view, and go back to APRS Link (the Apps menu if APRS Link is not installed) |

Level, twist and view are saved in this app's own settings, separate from the
original APRS TX's. The beacon profile (callsign, SSID, position, path, symbol,
comment) is stored in this app and edited with APRS Link Ed.

## Changes from APRS TX 1.7

- Send mode (above), used by APRS Link.
- `EXIT` returns to APRS Link instead of the Apps menu.
- **No beacon timer**: key `3` and the countdown are gone. APRS Link sends on
  request only. For periodic beacons, use the original APRS TX.
- `0` opens APRS Link Ed instead of APRS Edit.
- Screen title `LINK TX`, and the `YCE fix` label in the status bar (hidden
  while transmitting).

APRS Link modifications by TA6YCE, based on APRS TX by Armel F4HWN.
Licence: Apache License 2.0, as the original.
