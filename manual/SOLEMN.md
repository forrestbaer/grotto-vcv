# SOLEMN

![SOLEMN panel](images/SOLEMN.png)

Two-channel distortion and bitcrusher.

```
Audio in 1/2 → distortion 1/2 → Distortion output
                      └─ normalled ─→ bitcrusher 1/2 → Bitcrusher output
Bitcrusher input 1/2 (patched) ─────────────↑
```

## Controls

| Control | Range | Mapping |
| --- | --- | --- |
| Distortion/clip | 0–1 | Drive `1 + 39·c²`; blends clean and clipped paths. |
| Dirt/grit/nonlinearities | 0–1 | Bias `0.6·d`, dead zone `0.15·d`, `2^(16−12·d)` levels. |
| Bitcrusher rate reduction | 0–1 | `f_hold = f_s·2^(−6r)` Hz. |
| Bitcrusher bit reduction | 0–1 | `step = 10/2^16 + (10/4 − 10/2^16)·b²` V; 16-bit at 0, 2-bit at 1. |
| Distortion 1, 2 gain | 0–10× | Input gain; default 1×. |

In these mappings, `c` and `d` are the row's control value.

## Inputs

| Jack | Function |
| --- | --- |
| Audio in 1, Audio in 2 | Distortion inputs. |
| Bitcrusher input 1, Bitcrusher input 2 | Bitcrusher inputs; normalled from Distortion 1, 2. |
| Bitcrusher rate CV | `r ← clamp(r + 0.1·CV)`. |
| Bitcrusher bit-depth CV | `b ← clamp(b + 0.1·CV)`. |

## Outputs

| Jack | Function |
| --- | --- |
| Distortion 1, Distortion 2 | Distortion-stage outputs. |
| Bitcrusher 1, Bitcrusher 2 | Bitcrusher-stage outputs. |

## Notes

- Distortion chain: gain → clip blend → dirt → 10 Hz DC blocker → soft limiter.
- Bitcrusher chain: sample-and-hold → quantizer → fixed 4-pole low-pass at 8 kHz (≤ 0.45 × sample rate).
- Rate 0 = host rate; bits 0 = 16-bit. `f_s` = sample rate.
- Polyphonic, up to 16 channels. Distortion channel count follows its audio input; an unpatched bitcrusher input uses the corresponding distortion channel count.
- Both lanes share the four processing controls and two CVs.
