# BASIN

![BASIN panel](images/BASIN.png)

Quad triangle VCO/LFO with six nonlinear center outputs.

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
| Basin | 0–100% | `k = Basin` (0–1): independently morphs each center equation; also adds mean-field oscillator coupling. |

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
| A, B, C, D | Voice outputs, ±5·L V, hard-limited to ±8 V. |

Let `k = Basin` (0–1). In the center equations below, A–D = voice output / 5 V. Arrows show a linear morph from `k = 0` to `k = 1`.

| Position | Equation |
| --- | --- |
| Top | `max(A,B) + (2k−1)·min(C,D)` |
| West | `\|A+D\| − \|B+C\| → (A+D)·(B+C)` |
| East | `(A+B)² − (C+D)² → (A+B)·(C+D)` |
| Bottom | `max(A,B) + min(C,D) → max(A,D) + min(B,C)` |
| Right | `A·C − B·D → max(A,C)·min(B,D)` |
| Left | `(A−B)·(C−D) → \|A·D\| − \|B·C\|` |

At `k = 0.5` the top equation reduces to `max(A,B)`. The center equations are scaled internally to reach ±5 V at 1× Level and are hard-limited to ±8 V.

## Notes

- Each voice is a triangle. Mod source is the previous voice: A ← D, B ← A, C ← B, D ← C.
- Basin independently morphs all six center equations and adds mean-field phase coupling; at 0 the oscillators run freely.
- All outputs are hard-limited to ±8 V. At 1× Level, the voice and center outputs peak at ±5 V.
- Monophonic.
