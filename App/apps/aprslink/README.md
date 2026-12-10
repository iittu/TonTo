# APRS Link: receive and send APRS without leaving the screen

APRS Link is a family of three overlay apps for the F4HWN Labs firmware
(v6.3.0, API level 3) on the Quansheng UV-K1 / UV-K5 v3. It joins APRS
reception and transmission: you stay on the receiver screen, press PTT, and
the radio sends your beacon and comes back to listening by itself, without
going through the Apps menu.

| App | Menu name | File | Role |
|---|---|---|---|
| `aprslink/` | APRS Link | `APRSLink.app` | The receiver you stay on; sends on PTT / MENU |
| [`aprslinktx/`](../aprslinktx/README.md) | APRS Link TX | `APRSLinkTX.app` | Sends the frame, then hands back; settings screen |
| [`aprslinked/`](../aprslinked/README.md) | APRS Link Ed | `APRSLinkEd.app` | Edits the beacon profile (callsign, position, path, symbol, comment) |

**Install all three.** The apps find each other by their menu names.

The apps are copies of armel's APRS RX 1.0, APRS TX 1.7 and APRS Edit 1.2
(firmware v6.3.0) with the changes described below. They do not replace them:
the original APRS RX, APRS TX and APRS Edit can stay installed next to them,
and the two families keep separate profiles and settings.

> [!CAUTION]
> Transmit only on frequencies, power levels and modes permitted by your
> licence and local regulations.

## Why three apps

An overlay app runs from a 4 KiB RAM window. APRS RX alone takes 3592 B of it,
APRS TX 3296 B, so the receiver and the transmitter cannot share one app
without dropping most of the receiver's screen (Mic-E decoding, symbols,
history). APRS Link keeps the full receiver and hands off to the transmitter
for the second it takes to send, using the firmware's app-to-app hand-off.

## First use

1. Install `APRSLink.app`, `APRSLinkTX.app` and `APRSLinkEd.app`.
2. **Set your profile first.** Open APRS Link, press `0` (APRS Link TX
   settings), press `0` again (APRS Link Ed). Enter at least your callsign
   (or leave it `AUTO` to use the boot-message callsign), SSID and **position**.
   The bundled profile carries an example position (48°50.90' N 2°16.25' E)
   and comment: your beacon would report that position until you change it.
   `EXIT` saves and returns to APRS Link TX, `EXIT` again returns to APRS Link.
3. Set the VFO to the APRS frequency, FM (144.800 MHz in IARU Region 1), with a
   **non-zero squelch** (see below).

## APRS Link (the receiver)

The screen, the decoder and the keys are APRS RX's: the last five frames, one
at a time, Mic-E and plain positions decoded, the station's symbol, the
frequency, and the RSSI of the frame shown on the bottom row. See the
original APRS RX README for the details of the demodulator and the display.

Added keys:

| Key | Action |
|---|---|
| `PTT` or `MENU` | Send your beacon (see "Sending") |
| `0` | APRS Link TX settings (tone level, twist, view, profile editor); its `EXIT` comes back here |
| `EXIT` | Cancels a waiting send; otherwise quits |

Unchanged keys: `UP`/`DOWN` (held) scroll the frame, pressed again at an end
show the newer / older frame (UV-K1: `LEFT`/`RIGHT`) · `*` normal / compact
view · `1` speaker on/off · `2` clear the history.

### Sending

1. `PTT` or `MENU`: `TX WAIT` appears on the bottom row.
2. APRS Link waits until the channel is clear: no APRS frame being received
   and the squelch closed, for a random 100-227 ms (as APRS DIGI does), so it
   does not transmit over another station.
3. APRS Link TX opens, shows `TRANSMIT` while the frame is on the air (about
   one second), then APRS Link opens again by itself.
4. The bottom row shows the result for a few seconds:

| Text | Meaning |
|---|---|
| `TX WAIT` | Waiting for a clear channel. There is no timeout: `EXIT` cancels |
| `TX SENT` | The frame was sent |
| `TX DENIED` | The radio refused to transmit on this VFO (e.g. a TX-locked frequency) |
| `NO CALLSIGN` | No valid callsign in the profile or the boot message |
| `NO LINK TX` | APRS Link TX is not installed |

When no result is shown, the bottom row shows the `YCE fix` label.

Each send restarts APRS Link, so the frame history starts empty again
afterwards, and the receiver is deaf around the transmission (an estimated
1-2 s, not measured).

### Squelch

The channel counts as busy while the squelch is open. With **SQL 0** the
squelch never closes and a send request waits forever (`TX WAIT`): use a
squelch setting above 0, as APRS DIGI requires. If `TX WAIT` stays on, raise
the squelch or press `EXIT`.

## Known issue

Holding `PTT` down on the APRS Link screen sometimes sends the beacon twice;
the longer the hold, the more likely. The cause is not known. A short press
avoids it.

## Changes from the original apps

| | Original | APRS Link family |
|---|---|---|
| Receiver | APRS RX: receive only | APRS Link: `PTT`/`MENU` send with a clear-channel wait, `0` settings, result on the bottom row |
| Transmitter | APRS TX: stays open, beacon timer (key 3) | APRS Link TX: sends on request and hands back; settings screen returns to APRS Link; **no beacon timer** |
| Editor | APRS Edit: edits APRS TX's profile | APRS Link Ed: edits APRS Link TX's profile; otherwise unchanged |
| Screen titles | `APRS RX` / `APRS TX` / `APRS EDIT` | `LINK RX` / `LINK TX` / `LINK EDIT`, plus the `YCE fix` label |

The hand-off protocol and the shared names are in
[`../aprslink_profile.h`](../aprslink_profile.h).

## Build

From the repository root, with Docker:

```bash
./compile-app.sh aprslink aprslinktx aprslinked
```

The `.app` files land in `build/Apps/`. Sizes (v0.1): APRS Link 4020 B,
APRS Link TX 3144 B, APRS Link Ed 3396 B, out of 4096 B each.

## Credits and licence

APRS Link modifications by TA6YCE, based on APRS RX, APRS TX and APRS Edit
by Armel F4HWN (<https://github.com/armel/uv-k1-k5v3-firmware-custom>),
Apache License 2.0; the changes are under the same licence.
