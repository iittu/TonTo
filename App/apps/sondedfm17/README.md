# Sonde DFM17

Receive-only Fusion overlay application for Graw DFM17 (and DFM09) radiosondes.
It samples the BK4829 AF output on PA4 at 19.2 kHz, demodulates the 2500 chips/s
Manchester stream, applies Hamming(8,4) forward error correction and
deinterleaving, and displays the serial number, GPS position, altitude, vertical
speed, horizontal speed, heading, air temperature, and battery voltage.

## Status

Version 0.1 supports:

- Graw DFM17 and DFM09 telemetry (both normal `0x9A995A55` and inverted
  `0x6566A5AA` sync polarities, regardless of radio IF polarity);
- standard GPS (`posmode <= 2`) and XDATA/alternate (`posmode 3/4`) DAT layouts;
- Hamming(8,4) 1-bit error correction and 2-bit error detection on `CONF`
  (`L = 7`) and `DAT1`/`DAT2` (`L = 13`, up to 4 corrected bits per block);
- serial number assembly (`D` + decimal SN from `CONF` channels `0xA`–`0xD`);
- air temperature from the EPCOS B57540G0502 NTC thermistor using the `CONF`
  ratio channels and Steinhart-Hart lookup table (`Rf = 332 kΩ` for DFM17,
  `220 kΩ` for DFM09), plus battery voltage (`0.1 V`);
- non-blocking LCD refresh via `lcd_feed` so continuous 224 ms subframes are not
  clipped during SPI screen updates;
- GeoNav hand-off on `MENU` (returning with the last frame on `EXIT`) and
  QR Map hand-off on `7`.

## Radio setup

1. Tune the VFO to the sonde frequency in FM wide mode (400–406 MHz
   meteorological band).
2. Launch **Sonde DFM17** from the Fusion application list.

```
DFM17 RF -> BK4829 RAW, wide IF -> AF bypass -> PA4 ADC at 19.2 kHz
         -> 2 hysteresis slicers with second-order DPLLs
         -> Manchester 2500 chips/s -> deinterleave + Hamming(8,4) -> telemetry
```

## Keys

| Key | Action |
|---|---|
| `1` | Toggle the speaker |
| `2` / `F`+`2` | Tune +5 / -5 kHz, up to +/-50 kHz, saved |
| `3` / `F`+`3` | Cycle 0/6/15/27 dB and bypass attenuation forward / backward |
| `4` | Reset the frequency offset |
| `5` | Toggle the valid-frame beep |
| `7` | Open QR Map once a position is decoded |
| `MENU` | Open GeoNav once a position is decoded; `EXIT` in GeoNav returns here |
| `EXIT` | Quit |

## Build and tests

From the repository root:

```bash
./compile-app.sh sondedfm17
```

Output: `build/Apps/SondeDFM17.app` (fits inside the 4 KiB overlay budget, API level 3+).

Host unit tests:

```bash
App/apps/sondedfm17/test/run_tests.sh
```

Radio-path model (sweeps audio high-pass 30–1500 Hz, +/-3% sample clock error,
noise, both polarities, and 20 s noise-only false-sync check):

```bash
python3 -B App/apps/sondedfm17/test/model_rx.py
```

Synthetic Flipper Zero bench files (433.650 MHz SRD bench band):

```bash
python3 -B App/apps/sondedfm17/test/flipper_dfm17.py App/apps/sondedfm17/test/flipper
```

| File | Expected display |
|---|---|
| `dfm17_valid.sub` | `D23038743`, `48.8000N 2.3000E`, `ALT 1200m VS+5.2`, `HS 9m/s HDG 110`, `T 24.1C BAT 2.9V` |
| `dfm17_normal.sub` | Same fields in non-inverted polarity |
| `dfm17_nopos.sub` | `D23038743`, `no position`, `T 24.1C BAT 2.9V`, `FRAME` increments |
| `dfm17_badhamming.sub` | Rejected by Hamming(8,4): `FRAME` must not increment |

## Version

Current: **v0.1**.
