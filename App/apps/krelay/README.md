# KRelay

[![Build](https://github.com/dobrishinov/uvk1-kchat-suite/actions/workflows/build.yml/badge.svg)](https://github.com/dobrishinov/uvk1-kchat-suite/actions/workflows/build.yml)

A relay for [KChat](../kchat/) and [KLink](../klink/) on the Quansheng UV-K1 and UV-K5 V3 with the
[F4HWN firmware](https://github.com/armel/uv-k1-k5v3-firmware-custom). A radio left on a high spot
repeats every frame it hears **once**, on the same frequency, so two groups that cannot hear each
other can talk. Part of the [KChat suite](../README.md).

![KRelay](docs/screen.png)

## Features

- One hop: every KChat / KLink frame heard directly goes out once more, marked as relayed with the
  relay's callsign (KChat shows `R` and `VIA`); relayed frames are never repeated (no loops).
- Two relays in reach of the same stations: `SLOT 1` and `SLOT 2` keep their copies apart.
- Listen before talk; a queue of 4; a frame that cannot go within 3 s is dropped; the same frame
  is not repeated twice within 1.5 s.
- Messages and PINGs to one station: the addressee's instant answer goes first; once it is heard
  the copy is not needed and is dropped.
- Answers marked "heard directly" are not repeated (less traffic).
- For unattended use: `MIN BATTERY`, `TX LIMIT`, `SCREEN KEYS ONLY`; the receiver restarts after 2
  minutes of silence.
- A blinking `((o))` while it relays; `OFF` until it has a callsign.
- It transmits only where the radio allows it (TX lock, battery): a copy that may not go is dropped.

## Requirements

- Quansheng UV-K1 or UV-K5 V3 with F4HWN that runs overlay apps (App API level 3+).
- A spot both groups reach; the stations on KChat 3.x / KLink 1.8+, the same simplex frequency
  (no TX offset) and bandwidth.

## Install

1. Download `KRelay.app` from the [Releases](https://github.com/dobrishinov/uvk1-kchat-suite/releases).
2. In UV Studio open Apps, connect the radio, install `KRelay.app` from a local file.
3. On the radio: the Apps menu (`F`, then `7`), select KRelay, `MENU`. Leave it open.

## Quick start

**1. Its callsign.** From the boot message; with none KRelay asks first: the keys as in KChat (in
capitals, no space), `MENU` applies, `EXIT` closes KRelay. It relays nothing until it has one.

![The callsign](docs/callsign.png)

**2. Leave it relaying.** `RELAY` on top with a blinking `((o))`: it relays.

![The main screen](docs/main.png)

| Part | Meaning |
|---|---|
| `((o))` | blinking: relaying |
| `RELAY` / `OFF` / `LOW BAT` / `TX LIMIT` | why it does or does not relay (`OFF`: switched off, or no callsign yet) |
| `RELAYED` | frames sent again |
| `DROPPED` | not relayed (a repeat within 1.5 s, the queue full, too late, or the radio does not allow transmitting) |
| `TX` | the last minute's share on the air |
| rows | the last 4 relayed: from > to, what, how long ago |

**3. Whom it relays for.** `F` to `STATIONS`, `MENU`: the last heard on top, `UP` / `DOWN` for more
pages, `EXIT` back.

![Stations](docs/stations.png)

**4. Settings.** `F` to `SETTINGS`, `MENU`.

![Settings](docs/settings.png)

![Statistics](docs/settings-end.png)

| Setting | Values | What it does |
|---|---|---|
| `CALLSIGN` | up to 6 characters | goes in every copy |
| `RELAY` | SLOT 1 / SLOT 2 / OFF | the pause before a copy (0.2-0.5 s / 0.9-1.2 s); OFF stops |
| `MIN BATTERY` | OFF, 20/30/40 % | stops below it, starts again 5 % above |
| `TX LIMIT` | OFF, 20/40/60 % | the most of each minute on the air |
| `LED` | ON / OFF | red sending, green receiving |
| `SCREEN` | ON RELAY / KEYS ONLY | ON RELAY: lit at every relayed frame; KEYS ONLY: only by a key. It goes dark after the radio's own backlight time (with the radio's backlight always on, it stays on) |

![RELAY OFF](docs/off.png)

## Placing it

- **Only when some stations do not hear each other.** A relay that everyone hears makes things worse
  (bench, 6 radios, ALL: every message goes out twice, 9.4 frames a message against 5.5 without it).
- High and clear, heard well by both groups (check with KLink: `VIA <relay> -dBm`).
- A second relay only when it reaches stations the first does not; in reach of the same stations it is
  `SLOT 2` (on the same slot their copies are lost), and it only adds traffic (bench: 7.3 frames a
  message against 4.9 with one relay).
- One hop: a chain of relays does not work.
- Left alone: `MIN BATTERY 30%`, `TX LIMIT 40%`, `SCREEN KEYS ONLY`, and a backlight time on the radio.

## How it works

It hears a frame directly, waits its slot's pause (plus 0.9 s for a frame to one station), never
starts over a frame coming in, and sends the frame again with byte 48 = 1 and its callsign in bytes
49-54. KChat and KLink wait 3.5 s longer while they know a relay. All the details and the bench
results for 2-10 radios: [the manual](../docs/MANUAL.md) ([Български](../docs/MANUAL.bg.md)).

## Limitations

- One hop, at most two relays in reach of the same stations.
- It does not store messages for stations that are away.
- Stations on the two sides cannot hear each other: if they transmit together their frames are
  lost at the relay (bench, two groups of 5 at a calm pace: 85-93 % reach the other side with ONE).

## Build and test

`./build.sh` writes `KRelay.app`. Tests: `node tests/test_krelay.js`, `test_direct.js`,
`test_asym.js`, `test_forget.js`, `test_big.js` ... in the
[UV-K1 app bench](https://github.com/dobrishinov/uvk1-app-bench).

## License

Apache License 2.0, see [LICENSE](../LICENSE).
