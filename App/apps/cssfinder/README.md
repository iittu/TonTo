# CSS Finder: find the CTCSS tone or DCS code of a signal

CSS Finder is an overlay app for the F4HWN Labs firmware (v6.3.0, API level 3)
on the Quansheng UV-K1 / UV-K5 v3. It listens on the selected VFO, shows the
CTCSS tone or DCS code the station is using, keeps the last tones it heard,
and writes the one you pick to the VFO, for RX and TX or for TX only.

Typical use: you hear a repeater or a group on a frequency and want to know
which sub-audio tone or code to set to talk to it, or to filter it.

CSS Finder only receives. [CSS Finder RL](../cssfinderrl/README.md) is the same
app with a repeater trigger test (hold PTT to transmit with a test tone and
see whether the repeater opens). Both can be installed side by side.

## Use

1. Set the VFO to the frequency, FM, with the squelch above 0.
2. Launch **CSS Finder** and wait for a transmission.
3. The tone appears in big digits, and in the list below.
4. Press `MENU` to write it to the VFO (RX and TX), or `*` for TX only. The app
   closes and the main screen shows the VFO with its new tone.

## Screen

```
[CSS FINDER] YCE 🔈         battery    (speaker icon while the speaker is on)
        88.5 Hz               the live result (big)
   CTCSS  meas 88.4           what it is
> 88.5 Hz        x3   F:KEYS  the last tones heard, newest first,
  D023N          x1           with how many times each was heard
-87dBm            145.50000   RSSI, frequency
```

| Live result | Meaning |
|---|---|
| `88.5 Hz` | A CTCSS tone, the nearest standard tone. The line below shows the frequency the chip measured (`meas 88.4`) |
| `D023N` | A DCS code. The line below shows its inverted alias (`= D047I`) |
| `NO TONE` | The squelch is open but no tone or code was found |
| `----` | No signal (squelch closed) |

The live result stays on screen for 2 s after the last reading. The backlight
turns on when a signal opens the squelch, then times out as usual.

## Keys

| Key | Action |
|---|---|
| `UP` / `DOWN` | Select a tone in the list (UV-K1: `LEFT` / `RIGHT`). Without a choice, the newest tone is selected |
| `MENU` | Write the selected tone to the VFO, **RX and TX**, and close |
| `*` | Write the selected tone to the VFO, **TX only** (repeater access; RX is unchanged), and close |
| `1` | Speaker on / off (saved; the squelch gates it) |
| `2` | Clear the list |
| `F` | Key map panel: each key in a capsule with what it does, in the normal font. `UP`/`DOWN` or `F` turn the page (`KEYS 1/2` in the status bar), any other key closes it; detection goes on. `F:KEYS` on the main screen recalls it |
| `EXIT` | Close without writing |

The write goes to the current VFO as a keypad entry would; the rest of the VFO
(frequency, offset, power, bandwidth...) is kept.

## How it works

The detector is the BK4819's own CTCSS/DCS scan, the one the firmware's R_CTCS
and R_DCS scan uses: the app sets the chip in scan mode and reads the result
every 200 ms while the squelch is open.

- **CTCSS:** a tone is reported after two equal readings in a row, as the
  firmware's scan does, and only if it is within 5 Hz of a standard tone.
- **DCS:** the received code word must be a valid Golay code word.
- **Normal and inverted DCS codes cannot be told apart on the air:** every
  inverted code sends the same bit stream as a normal one (D023N is D047I).
  The code is shown as the normal one, with its inverted alias; either setting
  works with the station.

The decoders are checked on a computer against the firmware's own `dcs.c`
logic: all 104 DCS codes at all 23 rotations, their aliases, the CTCSS
matching, and the tone list (`test/run.sh`, Docker).

## Notes

- **Any FM transmission with a sub-audio tone works**, not only repeaters:
  simplex stations, PMR446 and business radios ("channel 3 code 12" is a
  CTCSS tone or a DCS code), repeater outputs. A station that sends no tone
  shows `NO TONE`. FM only.
- **Repeaters:** CSS Finder hears the repeater's *output*. Most repeaters
  send their access tone on the output too: write it with `*` (TX only). Some
  send no tone or another one; then tune the VFO to the repeater's *input*
  (output ± offset) and listen to a user close enough to be heard directly.
- Very short transmissions can be missed: a CTCSS tone needs two readings
  (about 0.4-0.6 s), a DCS code one full code word. A normal call is plenty.
- Needs a non-zero squelch: results are read only while it is open. Weak,
  noisy signals may not decode.
- The radio registers are restored when the app closes.
- Writing to the VFO uses the firmware's VFO staging service (Labs builds).
  If it is not available, the line under the result shows `VFO write failed`.

## Build

```bash
./compile-app.sh cssfinder
```

`build/Apps/CSSFinder.app`, 2872 B of 4096 B (v0.1), plus 133 B of assets (the key map texts, `gen_assets.py`).

## Credits and licence

CSS Finder by TA6YCE. The detection registers and the CTCSS/DCS tables follow
the F4HWN firmware by Armel F4HWN
(<https://github.com/armel/uv-k1-k5v3-firmware-custom>). Apache License 2.0.
