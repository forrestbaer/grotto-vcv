# RIPPLE

![RIPPLE panel](images/RIPPLE.png)

Tap-tempo quad sine LFO.

```
output[i] = 5·sin(2π(φ + i·spread/4)) V,  i = 0..3
f = mult / interval
```

## Controls

| Control | Range | Function |
| --- | --- | --- |
| Phase spread | 0–1 | Phase step between adjacent outputs = 90°·spread. |
| Tap mult | ×0.5, ×1, ×2 | Frequency multiplier. |

## Inputs

Tap tempo: rising edges update the interval.

## Outputs

Sine 1–4: `output[i]`, i = 0–3. The LEDs mirror the outputs.

## Operation

- The first rising edge arms the measurement; the next sets the interval.
- Rate is `1 / interval` for the first interval, then `1 / mean(latest two intervals)`.
- No output exists until an interval has been measured.
- Phase spread applies immediately to the running phases.
