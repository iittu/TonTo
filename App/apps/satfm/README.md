# Sat FM

Sat FM is a manual Doppler overlay for one FM satellite pass. It copies the
active memory channel or VFO when it opens, lets those frequencies, the
transmit CTCSS and the squelch be edited, and starts the correction when MENU
is pressed. It
does not store a TLE, it does not know UTC, and it does not predict the next
pass. The acquisition of signal is the press of MENU. The end of signal is
that moment plus the duration on screen.

The frequencies, the offset, the CTCSS and the squelch copied at launch are a
working copy. Editing them does not write the channel. EXIT does not call `vfo_stage`
or `mr`, so the loader programs the BK4819 from the channel or VFO that was
selected before the app opened.

## Prepare the channel

Program the channel the way a repeater is programmed:

- RX frequency: the satellite downlink.
- TX offset and direction: the difference that produces the uplink.
- TX CTCSS: the access tone, or none.
- Bandwidth and power: whatever the pass should use. The app does not change
  them. `tx_prepare` loads that power, and only the synthesizer frequency and
  the transmit tone are overwritten afterwards.

A VFO with the same RX frequency and offset works the same way. Open the app
from that channel. The setup screen shows the copied RX, TX, CTCSS and the
saved squelch. Leave them, or replace them before starting.

## Keys

The screen before the pass has five fields: RX, TX, CTCSS, the duration and
the squelch.

- `*` selects the next field.
- `0`–`9`, on RX or TX, replace that frequency. Six digits are kilohertz, as
  on the main keypad: `145800` is 145.800 MHz. A partial entry is abandoned
  by `*` or cleared by EXIT. `000000` is ignored.
- UP / DOWN, on CTCSS, step through OFF and the 50 standard tones from
  67.0 Hz to 254.1 Hz, the same list as the radio. The field opens on the
  channel's TX CTCSS, or on OFF when that channel has no CTCSS (a DCS code
  included). Holding the key repeats.
- UP / DOWN, on the duration, step from 1 to 20 minutes. The default is 10.
- UP / DOWN, on squelch, step from 0 to 9. 0 is open. The field opens on the
  squelch saved in the radio, and the speaker follows that level at once,
  including before MENU. It is not written back. The overlay has replaced the
  main loop, so the app itself opens the speaker from the squelch indicator.
- MENU starts the correction once both frequencies are set. Until then the
  radio stays on the channel frequency it had at launch.
- PTT, during the pass, transmits on the corrected uplink with the CTCSS
  shown on screen. The uplink frequency stays where it was when PTT went
  down. Releasing it returns to the corrected downlink, including a kilohertz
  step that came due during the transmission.
- EXIT clears a partial frequency, then leaves the app. A transmission still
  in progress is stopped first. The squelch returns with the channel.

During the pass the screen shows the time since MENU (`AOS`), the time left
(`EOS`), the corrected RX and TX frequencies, the CTCSS, the squelch and the
two shifts in hertz (`R` is added to the downlink, `T` to the uplink, so the
signs are opposite). UP / DOWN change the squelch directly, and holding the key repeats.
`END` means the duration has elapsed: the correction stays at its final value
until EXIT. `DENY` means the radio refused the transmission (`tx_state`).

## Doppler

The pass is one cosine. `t` is the time since MENU and `T` is the duration:

```text
k(t) = cos(pi * t / T)
shift = f * 7500 / 299792458 * k(t)
RX = f_rx + shift(f_rx)
TX = f_tx - shift(f_tx)
```

`7500` m/s is the radial speed used for a LEO pass. `k` is `+1` at MENU, `0`
at mid-pass and `-1` at the end, so the downlink is received high while the
satellite approaches and low afterwards. The uplink is the opposite sign, and
each frequency carries its own shift: a 2 m uplink is not corrected by the
70 cm downlink shift.

On 145.800 MHz the full scale is about ±3.6 kHz. On 436.795 MHz it is about
±10.9 kHz. An error of one minute in the start or the duration moves 70 cm by
about 1 to 2 kHz, which is still inside an FM voice channel. It is not
accurate enough for SSB.

The radio has no divide instruction. `299792458 / 7500` is the integer
`39972`, and the shift of a frequency stored in 10 Hz units is that frequency
divided by `39972`, rounded, then multiplied by the cosine. The cosine is one
quadrant in the assets (`cos(i * pi / 2 / 64)`, Q15, `+1` stored as 32767).
The host check is `test/doppler_test.c`: full scale at the start, zero in the
middle, the opposite sign at the end, TX opposite to RX, and the full scale
within 20 Hz of `f * 7500 / c`.

That 10 Hz shift is then rounded to the nearest kilohertz before it is
programmed (500 Hz rounds away from zero). A retune is audible, and the 10 Hz
step happens often enough to be heard on every update, so registers `0x38`
and `0x39` are written only when the rounded kilohertz changes. Register
`0x30` is restarted so the new word is latched. The screen keeps the exact
frequency: the digits down to 1 kHz are bold, and the last two (100 Hz and
10 Hz) stay in the normal face, together with the exact `R` and `T` shifts,
so the calculation can be checked while the radio is still on the previous
kilohertz. Nothing is written to the channel memory. PTT calls
`tx_prepare`, which loads the channel uplink and the channel tone, then the
app overwrites the frequency and the tone: `0x51 = 0` clears CTCSS, and
`0x51 = 0x9040` with the `0x07` control word of `BK4819_SetCTCSSFrequency`
selects the tone on screen. The PA is enabled only after that. The uplink
is not moved again while PTT stays down. Releasing PTT calls `tx_end`
(`RADIO_SetupRegisters`) and the corrected downlink is written again at
once, followed by the squelch chosen on screen, because
`RADIO_SetupRegisters` had just restored the saved one. The speaker then
follows register `0x0C` bit 1 (open while a signal holds the squelch). Level
0 leaves the speaker open.

## Leaving the app

EXIT restores the channel or VFO because the app never stages a new one.
The squelch chosen in the app is restored the same way: only the threshold
registers were changed, and the loader programs the saved level again. A
power-off does not keep the edited frequencies, the squelch or a pass that
was already running: the next launch copies the channel again. The channel
bandwidth and the channel power are used as they stand.
