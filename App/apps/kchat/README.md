# KChat

[![Build](https://github.com/dobrishinov/uvk1-kchat-suite/actions/workflows/build.yml/badge.svg)](https://github.com/dobrishinov/uvk1-kchat-suite/actions/workflows/build.yml)

Text chat between radios for the [F4HWN firmware](https://github.com/armel/uv-k1-k5v3-firmware-custom)
on the Quansheng UV-K1 and UV-K5 V3: messages of up to 32 characters to everyone or to one
station, with delivery reports, over the radio's FSK modem on the frequency the radio is on.
Part of the [KChat suite](../README.md) with [KLink](../klink/) and [KRelay](../krelay/).

![KChat](docs/screen.png)

## Features

- Messages to everyone or to one station; a station's answer (ACK) shows the message as delivered.
- Three ways to deliver to everyone: **ONE** (one answer is enough), **ALL** (everyone answers;
  you see how many and the first four names), **OFF** (no answers, sent 1-3 times).
- Messages to one station are always acknowledged at once; up to 3 tries.
- Multi-tap writing in capitals, small letters or digits, with the key's letters shown as you type.
- A history of 20 messages in pages of 5; open any message: REPLY to a received one, RESEND one of
  yours.
- Works through [KRelay](../krelay/): longer waits once a relay is heard, `R` and `VIA` marks.
- Answers [KLink](../klink/)'s PINGs (battery and signal).
- Sound, LEDs, `WRONG BW` when a radio uses the other bandwidth, statistics of the frames heard.
- Frames start `K3`: KChat 3.x, KLink 1.8+ and KRelay 1.1+ work together.

## Requirements

- Quansheng UV-K1 or UV-K5 V3 with F4HWN that runs overlay apps (App API level 3+); developed on
  F4HWN Fusion v7.0.0 (App API level 4).
- Every radio of the net: KChat (or KLink / KRelay) open, the same simplex frequency (no TX
  offset on the VFO), the same bandwidth (W/N).

## Install

1. Download `KChat.app` from the [Releases](https://github.com/dobrishinov/uvk1-kchat-suite/releases).
2. In UV Studio open Apps, connect the radio, install `KChat.app` from a local file.
3. On the radio: the Apps menu (`F`, then `7`), select KChat, `MENU`.

## Quick start

**1. Your callsign.** KChat takes it from the radio's boot message (CHIRP: *Message Line 1*). With
none, it asks first (`SET CALLSIGN`): type it - the keys as for a message, in capitals, no space - and
`MENU` applies and saves it, then shows the settings; `EXIT` there closes KChat. Until it has a callsign
KChat answers nothing. Changing it later (`CALLSIGN` in the settings) looks the same: the history is
hidden meanwhile, `MENU` applies, `EXIT` leaves the old one.

![The callsign](docs/callsign.png)

**2. Write.** Digit keys write letters as on a phone (press again within 1 s for the next letter),
`*` changes ABC / abc / 123, `F` deletes.

![Typing](docs/typing.png)

**3. Send.** `MENU` sends to the `TO:` in the hint row. On an empty line `F` turns `TO:` round:
`ALL`, `?` (type a callsign), the stations heard. `WAIT n` counts the answers' window; a check
shows a delivered message.

![The chat](docs/chat.png)

![Waiting for the answers](docs/wait.png)

**4. Read.** `UP` / `DOWN` select a message, `MENU` opens it.

![Selected](docs/select.png)

![A received message](docs/view-received.png)

![Your message](docs/view-sent.png)

**5. Send it again.** On one of your messages `MENU` = RESEND: its text and `TO:` come back to the
edit line.

![RESEND](docs/resend.png)

**6. Settings.** `MENU` on an empty line.

![Settings](docs/settings.png)

![GROUP DELIVERY](docs/settings-all.png)

![Statistics](docs/settings-end.png)

| Setting | Values | What it does |
|---|---|---|
| `CALLSIGN` | up to 6 characters | yours, in every frame |
| `GROUP DELIVERY` | ONE / ALL / OFF | how messages to everyone are answered |
| `REPEATS` | 1 / 2 / 3 | sends of a message to everyone with OFF (DISABLED otherwise) |
| `SOUND` | ON / OFF | two short tones for a new message |
| `LED` | ON / OFF | red sending, green receiving, a blink for unread |
| `CLEAR CHAT` | - | empties the history |

**7. Through a relay.** Messages that came through [KRelay](../krelay/) show `R`; the view says
`RECEIVED VIA` / `DELIVERED VIA` the relay.

![Through a relay](docs/relay-chat.png)

![Received via](docs/view-via.png)

![Delivered via](docs/view-delivered-via.png)

## Keys

| Key | Writing | A message selected | Message open | Settings |
|---|---|---|---|---|
| `0`-`9` | multi-tap | - | - | - |
| `*` | ABC / abc / 123 | - | - | - |
| `F` | delete; empty line: next `TO:` | - | - | - |
| `UP` / `DOWN` | select | older / newer | - | choose |
| `MENU` | send; empty line: settings | open | REPLY / RESEND | change |
| `PTT` | send | open | - | - |
| `EXIT` | quit (empty line) | leave the selection | back | back |

## How it works

72-byte frames at 1200 baud FSK (0.57 s), driven as "SMS for fun" drives the BK4819 modem. A
message to one station is answered at once (window 2 s); to everyone: ONE - 8 slots of 0.76 s
(7.4 s), the others stay quiet once they hear one answer (a spoilt frame no longer stops them: 3.4); ALL - 16 slots (13.5 s), ending early once every
station heard has answered; OFF - no answers, 1.2 s between repeats. No answer: sent again twice.
Through a relay every wait is 3.5 s longer, until 5 minutes after the last relayed frame. All the
details, timings and net set-ups: [the manual](../docs/MANUAL.md) ([Български](../docs/MANUAL.bg.md)).

## Limitations

- A radio receives only while KChat is open; the history (20 messages) is lost when it closes.
- One frequency, one frame at a time: big groups and fast writing mean collisions (see the
  manual's tables for 2-10 radios).
- ONE in big groups: a message may arrive while its answer is lost (`!` though delivered): about 4 % of the
  messages with 10 radios in the bench.
- A radio holds one waiting answer: in ALL the count of answers is exact only when nobody else writes in
  the next 13 seconds. ALL for announcements, ONE for a conversation.
- The VFO must have no TX offset: KChat does not check it (the radio would hear the net and transmit
  elsewhere).
- 20 messages of history, not more: on a radio the firmware has used 0.8 KiB of the stack before the app
  starts (3.0-3.3 kept 35 and ran over it from the Apps menu).
- The code uses 4092 of its 4096 bytes and the assets 3839 of 3840: new features need something removed.

## Build and test

`./build.sh` (arm-none-eabi-gcc 13.2, Python 3, bash) writes `KChat.app`; the same source gives the
same file. Tests run in the [UV-K1 app bench](https://github.com/dobrishinov/uvk1-app-bench) with
Node.js (clone it next to this repository, or `WEB=<bench>/web`): `node tests/golden.js check
tests/golden-3.4.json`, `node tests/test_features.js`, ... - the list is in the manual.

## License

Apache License 2.0, see [LICENSE](../LICENSE).
