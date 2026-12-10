# Ch Spectrum 2.0

Channel scanner for the F4HWN firmware overlay-app platform (UV-K1, 4 KiB overlay).
It sweeps your **memory channels** (all of them, or one scan list), draws one signal
bar per channel and stops on the first channel above the squelch to play it, in the
spirit of the "spectrum channel scan" of kamilsss655's K5 firmware.

Tested on a UV-K1. Needs a firmware with overlay apps (app API level 4).

## Screen

```
L:ALL SQ-100      433.52500        RX  FM       <- status bar
 3/12          M3 Repeater           -112dB     <- position, channel, level
  ▂ ▃ ▅ █ ▃ ▂ ▂ ▃ ▅ █ ▃ ▂ ▂ ▃ ▅ █               <- bars, one per channel
  - - - - - - - - - - - - - - - -               <- dashed line = squelch
  ▔▔▔ ▔▔▔ ...                                   <- tick = one channel
12:PG 3*:LST 5:MON 0:MOD 9#:SQ                  <- keys
```

- **Status bar:** scan list (`L:ALL`, `L:3`), squelch, frequency of the cursor
  channel, `RX` while a signal is being listened to or `MON` in monitor mode, and the
  demodulation (`FM`/`AM`).
- **Top row:** cursor position / channels on the page, channel number and name,
  signal level of the cursor channel in dBm.
- **Bars:** one column per channel, spread over the full width (at most 16 px per
  column). Above 64 channels the page is split into two rows. The bar scale follows
  the noise floor of the page, so noise visibly moves and strong signals still fit.
  The tick under a column marks a channel even when it has no signal, so you can see
  how many channels are watched. The mark under the cursor column shows the
  selected channel.
- A page holds up to 128 channels. Longer lists are split into pages.

## Keys

| Key | Function |
| --- | --- |
| Left / right (UP / DOWN) | Move the cursor one channel. Held: it keeps running. Wraps around at both ends of the list and flips pages. |
| `1` / `2` | Previous / next page (lists with more than 128 channels). |
| `3` / `*` | Previous / next scan list (ALL, 1 to 24). Empty lists are skipped. |
| `#` / `9` | Squelch up / down, 2 dB steps. |
| `0` | Switch demodulation FM / AM. |
| `5` | Monitor: stay on the cursor channel with the audio always open. Press again to scan. |
| `MENU` | Select the cursor channel on the VFO and leave. |
| `EXIT` | Leave. |

## Scanning

- The sweep runs over the current page. When a channel reaches the squelch level it
  stops there, opens the audio and moves the cursor to that channel (`RX`).
- About a quarter of a second after the signal has gone, the audio is muted and the
  sweep goes on with the next channel.
- Changing the page or the scan list ends a stop.
- The scan list, the squelch and the demodulation are stored in the app slot and
  come back at the next start.

## Notes and limits

- Only the **current page** is scanned. Use `1` / `2` for the other pages of a long list.
- The demodulation is the one chosen with `0` (or the VFO's at the first start),
  not the demodulation stored with each channel.
- Switching between FM and AM writes the radio chip's demodulation registers, plus
  receive filter and AGC threshold values taken from the K5 firmware code (the K1
  driver sets these slightly differently). The registers are not stored permanently
  and are reset by the radio; the app puts the VFO's own demodulation back when it
  leaves. If the reception seems odd afterwards, switch the radio off and on once.
  AM noise-floor readings may look lower than in FM.
- The squelch is based on the signal level (RSSI) only.

## Build from source

The app is built against the app API of the F4HWN firmware
([armel/uv-k1-k5v3-firmware-custom](https://github.com/armel/uv-k1-k5v3-firmware-custom)).

1. Clone the F4HWN repository.
2. Copy `chscan_app.c`, `build.sh` and `app.ld` from this repository into a new folder
   `App/apps/chscan/` of the F4HWN repository.
3. In the root of the F4HWN repository run `./compile-app.sh chscan` (needs Docker).
   The result is `build/Apps/ChSpectrum.app`.

Without Docker you can also run `./build.sh` inside `App/apps/chscan/`. That needs
`arm-none-eabi-gcc` (in the `PATH`) and Python 3, and produces `ChSpectrum.app` in
that folder. The code and the data must fit into the 4 KiB overlay together; the
build fails with an error message if they do not.

The version shown in UV Studio is `APP_VER` in `build.sh`.

## Version history

- **2.0** Memory-channel pages of up to 128 channels in two rows, scan stop with
  audio, FM/AM switch, scan-list switching, adjustable squelch, monitor mode,
  noise-floor-relative bar scale, cursor wrap-around, redesigned screen.
- **1.0** First version.

Licensed under the Apache License, Version 2.0.
