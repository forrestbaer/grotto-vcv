# LICHEN

![LICHEN panel](images/LICHEN.png)

Macro waveshaper and logic.

```
X = External X or +1 V
Y = Macro + Macro CV
```

Continuous outputs: `10·tanh(v/10)`. Input voltages are used directly in the expressions.

## Controls

| Control | Range | Function |
| --- | --- | --- |
| Omega (Ω) | 1–π | Rate, gain, and exponent for outputs 5–7. |
| Zeta | −5 to +5 V | Threshold and phase for outputs 8–10. |
| Macro | −5 to +5 V | Sets Y. |

## Inputs

| Jack | Function |
| --- | --- |
| External X | X; normalled to +1 V. |
| Macro CV | Y = Macro + Macro CV. |

## Outputs

| # | Output | Expression |
| --- | --- | --- |
| 1 | Folded ring modulation | `3XY` |
| 2 | Phase-modulated sine | `10·sin(X + Y)` |
| 3 | Folded quadratic | `0.5·X·Y²` |
| 4 | Quantized product | `floor(XY)` |
| 5 | Omega-rate sine | `10·sin(2ΩX + Y)` |
| 6 | Omega-gain fold | `XYΩ²` |
| 7 | Omega power shaper | `10·sign(XY)·(abs(XY)/5)^Ω` |
| 8 | X·Y crossing trigger | 5 V pulse, 5 ms, on sign change of `XY − Zeta` |
| 9 | Z phase-modulated sine | `10·sin(2XY + 2Zeta)` |
| 10 | Z threshold square | +5 V if `XY > Zeta`, else −5 V |

Output 8 is 0 V otherwise; equality of `XY` and `Zeta` does not trigger. Output 10 is a comparator.

## Notes

- Polyphonic, up to 16 channels. Channel count = max(External X, Macro CV).
- The ten output LEDs show |output|; the Macro CV light shows |Y|.
