# GLYPH

![GLYPH panel](images/GLYPH.png)

Three 1-to-2 switches.

Each section routes Source to A (state `s = 0`) or B (`s = 1`). Each rising edge at Switch and each Manual Switch press toggles `s`.

```
outA = s ? 0 : in
outB = s ? in : 0
```

## Connections

| Connection | Function |
| --- | --- |
| Source 1–3 | Signal. Source 1 is normalled to +10 V; Source 2 to B1; Source 3 to B2. |
| Switch 1–3 | Rising edge toggles `s`. |
| 1A, 1B, 2A, 2B, 3A, 3B | `outA` and `outB`. |
| Manual Switch 1–3 | Press toggles `s`. |

## Normalization

```
Source 1 = +10 V if unpatched
Source 2 = B1 if unpatched
Source 3 = B2 if unpatched
```

## Notes

- Polyphonic, up to 16 channels. Channel count = max(source, Switch); one state per channel.
- Manual Switch toggles all channels.
- Reset: all sections to A.
- A/B LEDs show channel 1. The button light indicates a switch event.
