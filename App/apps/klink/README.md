# KLink

[![Build](https://github.com/dobrishinov/uvk1-kchat-suite/actions/workflows/build.yml/badge.svg)](https://github.com/dobrishinov/uvk1-kchat-suite/actions/workflows/build.yml)

Who is around, and how well: a radio check for the
[F4HWN firmware](https://github.com/armel/uv-k1-k5v3-firmware-custom) on the Quansheng UV-K1 and
UV-K5 V3. KLink PINGs the stations on the frequency and lists them with the signal both ways, the
battery and how often they answer. Part of the [KChat suite](../README.md) with
[KChat](../kchat/) and [KRelay](../krelay/).

![KLink](docs/screen.png)

## Features

- A list of up to 12 stations (3 pages of 4): how long ago heard, battery, the signal from me (how
  it heard my PING) and to me (how I hear it).
- PING ALL (answers in 16 slots), then a follow-up PING to each station that did not answer (one that
  was silent in three rounds is left out until it is heard again).
- PING one station (from its detail page); AUTO PING every 15 s - 5 min (with a random 0-4 s,
  waiting for other KLinks).
- A station in detail: S units and dBm both ways with bars, best / worst, how many PINGs it
  answered, its battery, frames heard.
- KChat radios answer PINGs too and are listed from the chat; through [KRelay](../krelay/) a
  station heard only through the relay shows `VIA <relay> <-dBm>`.

## Requirements

- Quansheng UV-K1 or UV-K5 V3 with F4HWN that runs overlay apps (App API level 3+).
- The other radios: KChat or KLink open, the same simplex frequency (no TX offset) and bandwidth (W/N).

## Install

1. Download `KLink.app` from the [Releases](https://github.com/dobrishinov/uvk1-kchat-suite/releases).
2. In UV Studio open Apps, connect the radio, install `KLink.app` from a local file.
3. On the radio: the Apps menu (`F`, then `7`), select KLink, `MENU`.

## Quick start

**1. Your callsign.** From the boot message; with none KLink asks first: the keys as in KChat (in
capitals, no space), `MENU` applies (an empty field stays), `EXIT` closes KLink. Until it has a callsign
KLink answers no PING.

![The callsign](docs/callsign.png)

**2. PING ALL.** `MENU` (the action shown at the bottom). `PINGING` blinks at the right of the bottom row and `WAIT n` counts the answers; then each
station that did not answer is asked once more on its own (one silent for three rounds is left out
until it is heard again). With 6+ stations ping two or three
times at the start: the first PING finds only part (answers collide, and unknown stations cannot
be asked again).

![PING ALL](docs/wait.png)

**3. The list.**

![The list](docs/list.png)

| Column | Meaning |
|---|---|
| station | its callsign |
| ago | since last heard (`7S`, `2M`, `1H`) |
| battery | from its PONG (`-` not known yet) |
| ↑ | how it heard my PING (dBm) |
| ↓ | how I hear it (dBm; `-` heard only through a relay) |

**4. One station.** `F` turns the action to `OPEN`, `MENU` opens the selected station.

![Detail](docs/detail.png)

![Through a relay](docs/detail-via.png)

![The list with a relay](docs/list-relay.png)

**5. Settings.** `F` to `SETTINGS`, `MENU`.

![Settings](docs/settings.png)

![Statistics](docs/settings-end.png)

| Setting | Values | What it does |
|---|---|---|
| `CALLSIGN` | up to 6 characters | goes with every PING |
| `AUTO PING` | OFF, 15S, 30S, 1M, 2M, 5M | a PING ALL at that pace (off at every start) |
| `ANSWER PINGS` | ON / OFF | answer other KLinks' PINGs |
| `LED` | ON / OFF | red sending, green receiving |
| `ORDER` | LAST HEARD / FIRST HEARD | newest on top, or rows that stay |
| `CLEAR LIST` | - | empties the list |

## Keys

| Key | List | Detail | Settings |
|---|---|---|---|
| `F` | the action: PING ALL, OPEN (the detail; `MENU` there pings that station), SETTINGS | - | - |
| `MENU` | do it | PING this station | change |
| `UP` / `DOWN` | select a station (pages) | - | choose |
| `EXIT` | quit | back | back |

## How it works

A PING to everyone is answered in one of 16 slots of 0.76 s (13.5 s, 17 s through a relay); a PING
to one station at once (2.5 s, 6 s through a relay). A PONG carries the answerer's battery and the
signal it heard the PING with. A radio holds one answer at a time. All the details and timings:
[the manual](../docs/MANUAL.md) ([Български](../docs/MANUAL.bg.md)).

## Limitations

- The first PING after starting finds only part of a group of 6+ (bench: 6 radios 80 %, 10 radios
  37 %); later PINGs and the follow-ups bring the rest (96-100 % by the 4th).
- Every PING is up to 16 answers on the air: in a chatting net use AUTO PING 2M or slower.
- The list holds 12 stations.
- The VFO must have no TX offset: KLink does not check it.

## Build and test

`./build.sh` writes `KLink.app`. Tests: `node tests/test_klink.js`, `test_interop.js`,
`test_matrix.js` ... in the [UV-K1 app bench](https://github.com/dobrishinov/uvk1-app-bench).

## License

Apache License 2.0, see [LICENSE](../LICENSE).
