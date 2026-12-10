# APRS Link Ed

The beacon profile editor of the APRS Link family. Start with the main README:
[APRS Link](../aprslink/README.md). Install all three apps.

APRS Link Ed is a copy of armel's APRS Edit 1.2 (firmware v6.3.0). The fields,
the screens and the keys are unchanged; see the original APRS Edit README.

It edits the profile stored in **APRS Link TX** (callsign, SSID, position,
path, symbol, comment), not the original APRS TX's: the two families keep
separate profiles. The firmware writes the profile into APRS Link TX when
the editor exits (configuration proxy, Labs v6.2.0 or later).

## Opening and leaving

| Opened from | `EXIT` at the top level |
|---|---|
| APRS Link TX settings, key `0` (APRS Link → `0` → `0`) | Saves and returns to APRS Link TX |
| The Apps menu | Saves and returns to the Apps menu |

If APRS Link TX is not installed, the editor stays read-only and reports the
mismatch, as APRS Edit does without APRS TX.

## Changes from APRS Edit 1.2

- Edits and returns to APRS Link TX instead of APRS TX.
- Screen title `LINK EDIT`, and the `YCE fix` label in the status bar.

APRS Link modifications by TA6YCE, based on APRS Edit by Armel F4HWN.
Licence: Apache License 2.0, as the original.
