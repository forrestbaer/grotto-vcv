# SMOKE

Three mono multi-tap delays (A, B, C). Each lane:

```
x_k = delayed sample at t_k,  k = 1..3
y_k = LP_k(HP_k(x_k))
out = 0.5·y_1 + 0.3·y_2 + 0.2·y_3
feedback = softclip(1.5·f·out)
buffer write = input + feedback
```

`t_k = clamp(tap_k·2^u, 2.5 ms, 2 s)`; `tap_k` = 5 ms–1 s; `u` = Tap time scale position (−1..+1); `f` = Feedback knob (0–1).

## Controls

| Control | Range | Mapping |
| --- | --- | --- |
| Low-pass cutoff | 80 Hz–12 kHz | Base LP cutoff. |
| High-pass cutoff | 20 Hz–8 kHz | Base HP cutoff; clamped to the LP cutoff. |
| Filter resonance | Q 0.1–1.6 | Q of both filters. |
| Tap filter tilt | −2.25 to +2.25 oct | Tap k cutoff × `2^(tilt·(k−2))`; tilt is the displayed octave value. Tap 2 is unchanged. |
| Tap time scale | ×0.5–×2 | `2^u`. |
| Feedback A/B/C | 0–1 | Gain `1.5·f`. |
| Tap 1–3 time A/B/C | 5 ms–1 s | Defaults 80, 160, 320 ms. |

## Inputs

| Jack | Function |
| --- | --- |
| A, B, C input | Lane audio input. |
| Low-pass, high-pass, resonance, tilt, time CV | Add `0.2·CV` to the normalized control. |
| Feedback A/B/C CV | Add `0.2·CV` to the lane feedback. |

CV is clamped with its control; 5 V adds 1.0 to the normalized position.

## Outputs

| Jack | Function |
| --- | --- |
| A, B, C output | `clamp(out, ±10 V)`. |

## Notes

- Each tap has its own high-pass then low-pass filter. There is no dry path.
- Feedback is soft-clipped and written back with the input. Softclip is linear to ±5 V and saturates toward ±10 V.
- The LP cutoff is capped at 0.45 × sample rate.
- Monophonic; the three lanes are independent.
- Randomize changes tap times and feedback only. Reset clears the delay lines.
