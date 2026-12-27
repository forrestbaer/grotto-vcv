# SKITTER

![SKITTER panel](images/SKITTER.png)

Dual semi-random attack/decay envelope generator.

```
time = 0.001·8000^p s
traverse rate = 0.02·800^p Hz
shaped = u                                      (s = 0)
shaped = (exp((1 + 4s)·u) − 1) / (exp(1 + 4s) − 1)   (s > 0)
```

`p` = knob position (0–1); `u` = linear envelope (0–1); `s` = Shape (0–1). `time` applies to Attack and Decay.

## Modes

| Mode | Behavior |
| --- | --- |
| LOOP | Free-running attack → decay; trigger restarts. |
| TRIGGER | One-shot; trigger starts, stops at zero. |
| GATE | High: attack → hold. Low: decay. Trigger restarts. |

Default: TRIGGER.

## Controls

| Control | Range |
| --- | --- |
| Attack, Decay | 1 ms–8 s |
| Amplitude | 0–100% |
| Deviation | 0–100% |
| Shape | 0–1 |
| Manual Trigger | Button |
| Traverse rate | 0.02–16 Hz |

Output level = 8·A·shaped V, where A = Amplitude. Manual Trigger starts an attack.

## Inputs

| Jack | Function |
| --- | --- |
| Left/right trigger or gate | Trigger edge; gate for GATE mode. |
| Left/right attack, decay, amplitude, deviation CV | Add `0.1·CV` to the normalized control. |
| Traverse rate CV | Add `0.1·CV` to the normalized control. |

CV is clamped with its control; 10 V adds 1.0 to the normalized position. Shape has no CV.

## Outputs

| Jack | Function |
| --- | --- |
| Left/right envelope | 8·A·shaped V |
| Left end-of-rise trigger | 10 V, 1 ms at left peak |
| Right end-of-fall trigger | 10 V, 1 ms at right zero |
| Traverse | 10·t V |
| Inverted traverse | −10·t V |

`t` = traverse (0–1), a smoothstep interpolation between random targets. Target rate = Traverse rate. Each channel has its own traverse.

## Deviation

`D` = Deviation (0–1); `t` = Traverse (0–1).

- Per cycle: attack and decay × `2^(D·r)` with r ∈ [−1,1]; level × `(1 − 0.5·D·r)` with r ∈ [0,1].
- Left: attack × `2^(3D(t−0.5))`, decay × `2^(3D(0.5−t))`, level × `(1 − 0.5·D·t)`.
- Right: same with `1 − t` in place of `t`.

At D = 0 the envelopes are deterministic.

## Notes

- Shape applies after stage logic; triggers and stage changes use the unshaped level.
- In GATE mode, Manual Trigger acts as a gate: the envelope holds while the button is held and decays when released. It is ORed with the gate at the input jack.
- Polyphonic, up to 16 channels. Channel count = max(all inputs); each channel has independent envelope, traverse, and random streams. Manual Trigger starts all channels.
