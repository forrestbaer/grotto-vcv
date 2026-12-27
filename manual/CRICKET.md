# CRICKET

![CRICKET panel](images/CRICKET.png)

Dual low-pass gate.

Each section has one filter and VCA driven by a decay envelope.

```
Bang rising edge:  e ← 1
e(t) = exp(−t·ln(1000) / T)
cutoff = 80·100^e Hz  (clamped to 0.45 × sample rate)
out = filter(Signal·Pre-gain, cutoff)·e
```

`T = 0.01·200^d` s, where `d` = Decay knob (0–1); T = 10 ms–2 s.

## Controls

| Control | Range | Function |
| --- | --- | --- |
| Pre-gain | 0–2× | Input gain. Default 0. |
| Decay | 10 ms–2 s | Decay time to −60 dB. |
| Resonant | on/off | Off: non-resonant. On: resonant low-pass, Q = 1.8. |

The resonant path is crossfaded over 20 ms and does not self-oscillate.

## Inputs

| Jack | Function |
| --- | --- |
| Signal | Audio or CV input. |
| Bang | Rising edge sets `e = 1`. |

## Outputs

| Jack | Function |
| --- | --- |
| Signal | Filtered signal × envelope. |

## Notes

- Polyphonic, up to 16 channels per section. Channel count = max(Signal, Bang).
- The sections are independent. Pre-gain and Decay have no CV inputs.
- Signal LED = post-gain input level; envelope LED = `e`; Resonant LED = resonance blend.
