# Thermo

[![Build](https://github.com/dobrishinov/uvk1-thermo/actions/workflows/build.yml/badge.svg)](https://github.com/dobrishinov/uvk1-thermo/actions/workflows/build.yml)

An overlay app for the [F4HWN firmware](https://github.com/armel/uv-k1-k5v3-firmware-custom) that shows the **room temperature** on the Quansheng UV-K1 and UV-K5 V3, from the temperature sensor inside the radio's microcontroller, corrected for the radio's own warm-up.

![Thermo](docs/screen.png)

**The manual** - every page, key and setting, how it works, accuracy, situations, limits,
troubleshooting, testing: [English](docs/MANUAL.md) · [Български](docs/MANUAL.bg.md).

## Features

- The room temperature in big digits, smoothed over about 8 seconds, in °C or °F.
- How fast it changes: an arrow and the rate in degrees per hour (`+0.6/H`), or `= STABLE` under 0.3 °C per hour.
- The lowest and highest temperature since the app started.
- A graph of the last 20, 59 or 118 minutes (a point every 10, 30 or 60 seconds), which keeps its history when you change to a longer interval.
- Corrects for the heat the radio makes itself, with a model measured on both radios, counted from the moment the radio was switched on: the reading is right even when the app is opened later.
- Notices when the radio was switched on while still warm (or cold) and corrects for that too.
- An offset to match a reference thermometer, saved with the other settings.
- Nothing is transmitted and nothing is written except the app's own settings.

## Requirements

- A Quansheng UV-K1 or UV-K5 V3 with F4HWN firmware that runs overlay apps (App API level 3 or newer), for example F4HWN Fusion v7.0.0.
- Developed on F4HWN Fusion v7.0.0 (App API level 4).

## Install

1. Download `Thermo.app` from the [Releases](https://github.com/dobrishinov/uvk1-thermo/releases) page.
2. In UV Studio, open Apps, connect the radio and install `Thermo.app` from a local file.
3. On the radio, open the Apps menu (`F` then `7`), select Thermo and press `MENU`.

## Quick start

**1. Tell it which radio it is in.** The first time, Thermo asks for the model, because the two radios warm up differently. Press `1` for the UV-K1 or `2` for the UV-K5 V3 (it can be changed later in SETUP).

![Choosing the radio](docs/select.png)

**2. Give it ten minutes.** For the first 10 minutes after the radio is switched on, the top line counts them: `SETTLING 4/10 MIN`. The temperature is shown from the start, but the radio is still warming up quickly, and in these minutes Thermo also checks whether the radio was already warm when it was switched on.

![The first ten minutes](docs/settling.png)

**3. Read the temperature.** The big number is the room temperature. Below it, the trend; at the bottom, the lowest and highest values. `*` resets MIN and MAX.

![The temperature page](docs/temp.png)

| Item | Example | Meaning |
|---|---|---|
| temperature | `22.3°C` | the room temperature, smoothed over about 8 s, with your offset |
| trend | `▲+0.6/H` | the change in degrees per hour, from a 2-minute and an 8-minute average; `= STABLE` under 0.3 °C/h |
| `MIN` / `MAX` | `MIN 22.0` | the lowest / highest temperature since the app started (or since `*`) |

**4. A warm start.** If the radio was switched off and on again while still warm, the warm-up model starts from zero but the radio does not. Thermo measures the difference between minutes 3 and 10 and takes it off. The top line shows how much of it is still in the reading (`WARM START +4.1C`, or `COLD START` for a radio that was colder than the room); the message goes away when the correction drops under 1 °C, usually within an hour.

![A warm start](docs/warm.png)

![A cold start](docs/cold.png)

**5. The graph.** `MENU` shows the graph. `#` (the `F` key) changes the interval: 10 s (20 minutes on screen), 30 s (59 minutes) or 60 s (118 minutes). Going to a longer interval keeps the history; going back from 60 s to 10 s starts a new graph, because there are no finer points to show. `*` clears the graph.

![The graph](docs/graph.png)

![A longer interval](docs/graph30.png)

| Item | Example | Meaning |
|---|---|---|
| `MAX` / `MIN` | `MAX 23.3` | the highest / lowest point of the graph |
| span | `118M/60S` | the time the graph covers / the interval between points |
| `NOW` | `NOW 23.2C` | the temperature now |

The points are kept in 0.05 °C steps. If the temperature moves too far for that (more than about 6 °C), all the points switch to 0.1, 0.2 and then 0.4 °C steps, instead of the line leaving the graph.

**6. Settings.** `MENU` again shows SETUP.

![SETUP](docs/setup.png)

![In °F](docs/temp_f.png)

| Item | Example | Meaning |
|---|---|---|
| `CHIP/HEAT` | `30.8/-8.2C` | the sensor's own reading, and the warm-up heat taken off it |
| `ACTUAL TEMP` | `22.6C` | the temperature shown: CHIP + HEAT + OFFSET |
| `OFFSET` | `+0.0C` | your correction, -5.0 to +5.0 °C in 0.1 °C steps (UP / DOWN) |
| `MODEL` | `UV-K1` | the radio, for the warm-up model (`0` switches) |
| `UPTIME` | `70 MIN` | minutes since the radio was switched on |

## How to leave the radio

The radio's own heat is what Thermo corrects, so how it was switched on matters. In every case: still air,
out of the sun, away from heat and hands, no transmitting, no key presses you do not need.

| Situation | What to expect | What to do |
|---|---|---|
| Switched on after 2 h off | `SETTLING` 10 min; close from the start | nothing; no keys or TX in minutes 3-10 |
| Opened while the radio has been on | right at once (the model counts from power-on) | nothing; MIN/MAX and the graph start empty |
| Off and on again while warm | `WARM START`, fading, gone within about an hour | leave it still in minutes 3-10, or leave it off 2 h |
| Switched off with Thermo open | Thermo comes back by itself at power-on | as one of the two rows above, by how long it was off |
| Left and opened again | right at once; the warm-start correction reused after minute 10 | nothing |
| After transmitting | too high for some minutes | read before, or wait |
| From the cold / a hot car | `COLD` / `WARM START`, the trend moving while the case catches up | 30 min or more |
| Outdoors | low in wind, high in sun | shelter it |
| Charging | probably high (not measured) | read off the charger |

Every case explained: [the manual, section 8](docs/MANUAL.md#8-how-to-leave-the-radio-situation-by-situation).

## Keys

| Key | TEMP | GRAPH | SETUP |
|---|---|---|---|
| `MENU` | next page | next page | next page |
| `*` | reset MIN / MAX | clear the graph | |
| `#` (`F`) | | interval 10 / 30 / 60 s | |
| UP / DOWN | | | offset (hold to repeat) |
| `0` | | | radio model |
| `1` | | | °C / °F |
| `EXIT` | quit | quit | quit |

The offset, the model, the unit and the graph interval are saved.

## Calibrating

The sensor and its factory calibration are good to about 1 °C, but each microcontroller is a little different. To match a thermometer you trust:

1. Leave the radio switched on, untouched, in still air next to the thermometer, out of the sun and away from your hands, for at least 30 minutes.
2. Open SETUP and set `OFFSET` with UP / DOWN until `ACTUAL TEMP` matches the thermometer.

A key press lights the backlight, which warms the radio a little: read again a minute later.

## How it works

**The sensor.** The PY32F071 has a temperature sensor, and the factory stores two readings of it in system memory: `TS_CAL1` at 25 °C (address `0x1FFF3228`) and `TS_CAL2` at 85 °C (`0x1FFF3230`). Every second Thermo takes 16 readings of the sensor and 16 of the internal reference voltage (`VREFINT`, 1.2 V), works out what the sensor would read at 3.3 V (the voltage of the factory calibration) and turns that into °C on the line through the two calibration points.

**The warm-up.** That is the temperature of the chip, and the chip is inside a radio that warms itself. Measured on the radios, the warm-up after switching on has two parts, a fast one and a slow one:

| Radio | fast part | slow part | total |
|---|---|---|---|
| UV-K1 | 3.6 °C, time constant 78 s | 5.2 °C, time constant 28 min | 8.8 °C |
| UV-K5 V3 | 1.8 °C, time constant 78 s | 5.4 °C, time constant 28 min | 7.2 °C |

Thermo runs this model from the moment the radio was switched on (the radio's uptime), not from the moment the app was opened, and takes it off the chip temperature. After about two hours the radio is at its working temperature and the correction no longer changes.

**Warm and cold starts.** Between minutes 3 and 10, Thermo fits the readings to the slow part of the model, `y = c0 + c1·e^(-t/28 min)`, which tells how much heat the radio already had at power-on (limited to ±15 °C). Readings within a minute of a key press are left out of the fit. The result is saved, and used again if the app is reopened later and the reading still agrees with it.

**The numbers.** The display is smoothed over about 8 seconds. The trend compares a 128-second and a 512-second average: on a steady change they are 384 seconds apart, which gives the rate per hour. The graph's points are averages over their interval. The offset is applied only when a temperature is shown, so changing it never changes the stored history.

**Memory.** The app has 4 KiB for its code and its small state; the graph's 118 points live in the stack, outside that space.

## Limitations

- The model assumes the radio was only switched on since power-on. After transmitting, the radio is warmer, and the reading is too high until it cools down.
- Wind or a draught cools the radio faster than the model expects, and the reading comes out low (about 2 °C has been seen outdoors at 12 °C).
- Below 25 °C the sensor's reading is extrapolated from the factory points at 25 and 85 °C, and the reference voltage is taken as exactly 1.2 V; both can shift the reading by a degree or two, mostly as a constant error that the offset corrects.
- If the room temperature changes between minutes 3 and 10 after power-on (the radio carried into another room, the heating switched on), the warm-start check can take the change for a warm or cold start and correct wrongly until the correction fades, within about an hour. Switch the radio on where it will stay.
- Reopening the app between minutes 3 and 10 of the same power-on starts the warm-start check again, which may then have too few readings and make no correction.
- In °F, a chip temperature above 100 °F makes the `CHIP/HEAT` line reach the label.

## Build

To build: `arm-none-eabi-gcc` (13.2 tested) on the `PATH`, Python 3 and bash.

```
./build.sh                 # writes Thermo.app
tools/tscal/build.sh       # writes tools/tscal/TSCal.app
```

Set `PYTHON` if your Python 3 is not called `python3`, for example `PYTHON=python ./build.sh`.

The app SDK of F4HWN (`app_api.h`, `app_overlay.h`, `pack_app.py`, `app_assets.py`) is in `sdk/`, copied from the firmware at the version the app was tested with, so the build always gives the same app (see `sdk/README.md`). The folder can also be copied to `App/apps/thermo/` in the firmware tree; it then builds with the firmware's own SDK, with `./compile-app.sh thermo` from the firmware root.

## Tests

In the [UV-K1 app bench](https://github.com/dobrishinov/uvk1-app-bench) (Node.js; clone it next to
this repository, or `WEB=<bench>/web`): `node tests/test_thermo.js` runs every page in a modelled
room and compares the screens with `tests/golden-1.1.json`. `node tools/doc/capture.js` and
`python3 tools/doc/make_pics.py` make the pictures in `docs/` again.

## TS Cal

`tools/tscal/` holds TS Cal, the tool used to find the calibration words and to measure the warm-up of the radios: [tools/tscal/README.md](tools/tscal/README.md) explains how to repeat the measurements on your own radio.

## License

Apache License 2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The app is built against the overlay-app SDK of the F4HWN firmware, which is included in `sdk/`.

The screenshots were made with the app running in the [UV-K1 app bench](https://github.com/dobrishinov/uvk1-app-bench), a browser emulator for F4HWN overlay apps. Try Thermo there without a radio: [the bench online](https://dobrishinov.github.io/uvk1-app-bench/), Apps -> Add an app -> Community -> Thermo (or install `Thermo.app`), and set the room in the Sensors tab.
