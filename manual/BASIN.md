# BASIN

![BASIN panel](images/BASIN.png)

Quad triangle VCO/LFO with wavefolder.

```
A  B
D  C
modulation: A → B → C → D → A
```

Each voice has its own Rate, Phase, Level, and Mod controls.

## Controls

| Control | Range | Mapping |
| --- | --- | --- |
| Rate | −12 to +4 oct | `f = 261.63·2^(rate + CV_rate)` Hz; 1 V/oct. |
| Phase | 0–360° | Offset = Phase + 36°·CV_phase. |
| Level | 0–2× | `L = knob·0.2·CV_level`, clamp ±2; CV normalled +5 V. |
| Mod | Phase, Off, Amp | Previous voice `m` (normalized ±1): Phase adds 0.25·m turns; Amp × `(0.5 + 0.5·m)`. |
| Basin | 0–100% | Wavefold gain `1 + 4·b` (b = Basin, 0–1); oscillator coupling. |

## Inputs

| Jack | Function |
| --- | --- |
| A–D rate CV | 1 V/oct; B, C, D normalled to A. |
| A–D phase CV | 36° per volt (10 V = 360°). |
| A–D level CV | 0.2 per volt; normalled to +5 V (×1). |
| Basin CV | 10 V = 100%. |
| Reset/Sync | Rising edge resets all four core phases to 0. |

## Outputs

| Jack | Function |
| --- | --- |
| A, B, C, D | Voice outputs, ±5·L V. |
| A+B sum (top) | 0.5·(A+B) |
| A+D sum (left) | 0.5·(A+D) |
| B+C sum (right) | 0.5·(B+C) |
| C+D sum (bottom) | 0.5·(C+D) |
| A+C ringmod (diagonal) | A·C |
| B+D ringmod (diagonal) | B·D |

Center pair functions are level-normalized and folded by Basin.

In the center rows, A–D = voice output / 5 V. The pair result is level-normalized, folded, then multiplied by 5 V.

## Notes

- Each voice is a triangle. Mod source is the previous voice: A ← D, B ← A, C ← B, D ← C.
- Basin adds mean-field phase coupling; at 0 the oscillators run freely.
- Monophonic.
