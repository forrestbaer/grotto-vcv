# SMOKE

![SMOKE panel](images/SMOKE.png)

Three mono multi-tap delays (A, B, C). Each lane:

```
x_k = delayed sample at t_k,  k = 1..3
y_k = LP_k(HP_k(x_k))
out = 0.9·y_1 + 0.6·y_2 + 0.3·y_3
feedback = softclip(g·out)
buffer write = input + feedback
```

`t_k = clamp(tap_k·2^u, 25 ms, 2 s)`; `tap_k` = 50 ms–1 s; `u` = Tap time scale position (−1..+1); `f` = Feedback knob (0–1). With tap tempo active, use `t_k = clamp((tap_k / 0.32 s)·T·2^u, 25 ms, 2 s)` where `T` is the tapped tempo.

`g = 1.6·f / (1.25·Σ_k a_k·P_k)`; `a_k` are the tap gains above and `P_k` is the magnitude of tap k's band-pass at the centre of its band. This divides the feedback send by the loop's estimated gain, so the knob sets the loop gain (up to 1.6) instead of how hard the resonant filter rings.

## Controls

| Control | Range | Mapping |
| --- | --- | --- |
| Center frequency | 80 Hz–8 kHz | Geometric center of each tap's filter band. |
| Width | 0–10 oct | Band width in octaves around the center. |
| Filter resonance | Q 0.01–0.8 | Q of both filters. |
| Tap filter tilt | −2.25 to +2.25 oct | Tap k center × `2^(tilt·(k−2))`; tilt is the displayed octave value. Tap 2 is unchanged. |
| Tap time scale | ×0.5–×2 | `2^u`; multiplies or divides the tapped tempo when one is active. |
| Feedback A/B/C | 0–1 | Target loop gain `1.6·f`, compensated for tap/filter gain. |
| Tap 1–3 time A/B/C | 50 ms–1 s | Defaults 80, 160, 320 ms. With tap tempo active the knob range is 0.156–3.125× tempo, so the defaults are 1/4, 1/2 and 1× tempo. |

## Inputs

| Jack | Function |
| --- | --- |
| A, B, C input | Lane audio input. |
| Center frequency, width, resonance, tilt CV | Add `0.2·CV` to the normalized control. |
| Tap tempo | Rising trigger/gate edges set the delay tempo. Two taps are needed to engage it; the latest two intervals are averaged. |
| Feedback A/B/C CV | Add `0.2·CV` to the lane feedback. |

CV is clamped with its control; 5 V adds 1.0 to the normalized position.

## Outputs

| Jack | Function |
| --- | --- |
| A, B, C output | `clamp(out, ±10 V)`. |

## Notes

- Each tap has its own high-pass then low-pass filter forming a band around the center frequency. With `W` = Width in octaves and `C` = Center frequency, the band edges are `C / 2^(W/2)` and `C · 2^(W/2)`. There is no dry path.
- Width 0 collapses the band to the center frequency. The default 800 Hz center and 10 octave width cover the full 80 Hz–8 kHz range.
- Tap tempo: while a tempo is held, `T` is the measured interval, Tap time scale still multiplies or divides it, and each tap time is a ratio to 0.32 s (defaults 1/4, 1/2 and 1× tempo). The acquired tempo is latched until reset.
- Feedback is loop-gain compensated: the send is scaled by the estimated peak gain of the filter/tap sum, so resonance, width and tilt do not change the loop gain set by the feedback knob.
- Feedback is soft-clipped and written back with the input. Softclip is linear to ±5 V and saturates toward ±10 V.
- Each tap's center is clamped to 80 Hz–8 kHz and the derived cutoff frequencies are clamped to 80 Hz–min(8 kHz, 0.45 × sample rate).
- Monophonic; the three lanes are independent.
- Randomize changes tap times and feedback only. Reset clears the delay lines and the tap tempo.
