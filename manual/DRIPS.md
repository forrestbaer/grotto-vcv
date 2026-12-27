# DRIPS

![DRIPS panel](images/DRIPS.png)

Probabilistic clock divider.

```
P(left)  = clamp(0.5 − 0.1·bias, 0, 1)
P(right) = clamp(0.5 + 0.1·bias, 0, 1)
bias = knob + CV   (V)
```

Internal clock, External clock unpatched:

```
f = 0.511·2^(12·r) Hz,  r = Clock rate (0–1)
```

External clock patched: `r` selects one of eleven ratios.

```
÷11  ÷7  ÷5  ÷3  ÷2  ×1  ×2  ×3  ×5  ×7  ×11
```

×1 gives one tick per rising edge. ×N gives one tick per rising edge plus N−1 sub-ticks. ÷N gives one tick per Nth rising edge.

## Controls

| Control | Range | Function |
| --- | --- | --- |
| Bernoulli bias | −5 to +5 V | Sets `bias`. |
| Clock rate | 0.511–2093 Hz | Internal frequency; ratio selector with an external clock. |

## Inputs

| Jack | Function |
| --- | --- |
| Bernoulli bias CV | Added to Bernoulli bias. |
| External clock | Replaces the internal clock. |
| Reset dividers | High: clears pulses and holds count at 0. |

## Outputs

| Jack | Function |
| --- | --- |
| Clock (left), Clock (right) | 10 V gates, 0.5 master periods long. Pass independently with probability P. |
| Upbeat /3, /2, /7, /11 | 10 V gates; fire at count ≡ d−1 (mod d). |
| Downbeat /2, /3, /11, /7 | 10 V gates; fire at count ≡ 0 (mod d). |

For division d, gate length = 0.5·d master periods. Count is master ticks since reset; ticks at count 0 fire all downbeat outputs. Divided outputs ignore the Bernoulli trials.

## Notes

- Monophonic.
- CV shifts probability by 0.1 per volt; 5 V = 50 percentage points.
- While Reset dividers is high, clock and divider outputs are 0 V.
