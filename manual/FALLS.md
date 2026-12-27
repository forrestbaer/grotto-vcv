# FALLS

![FALLS panel](images/FALLS.png)

Three modal percussion voices.

```
f0 = 73.42, 110, 164.81 Hz       (voices 1–3)
frequency = f0·(12000/f0)^p      (p = Frequency control, 0–1)
decay = 0.035·128^p s            (PLUCK: ×0.7)
velocity = clamp(V_trigger/10, 0.15, 1)
```

## Controls

| Control | Range | Mapping |
| --- | --- | --- |
| Decay | 35 ms–4.48 s | Time constant; PLUCK ×0.7. |
| Frequency | Home pitch–12 kHz | `frequency` above. |
| Spread | 0–1 oct | Mode spread factor `2^(Spread·(2m/5−1))`, m = 0..5. |
| Stretch | 0–100% | Upper-mode stretch; mode-pair detune for beating. |
| AM depth | 0–100% | AM depth = 2 × control; AM rate = frequency/2. 50% = full tremolo. |
| Character | PLUCK, BELL | PLUCK ratios 1, 3, 5, 7, 9, 11; BELL 1, 1.593, 2.136, 2.653, 3.156, 4.119. |
| Trigger | Button | Velocity 1. |

Character defaults to BELL. CV adds `CV/10` to the normalized control.

## Inputs

| Jack | Function |
| --- | --- |
| Trigger | Rising edge starts a strike; velocity = clamp(V/10, 0.15, 1). |
| Decay, Frequency, Spread, Stretch, AM depth | Control CVs. |

## Outputs

| Jack | Function |
| --- | --- |
| Voice 1–3 | Voice audio, ±5 V. |
| Mod Col A | clamp(10/3·Σ eᵢ·spreadᵢ, 0, 10) V |
| Mod Col B | clamp(10/3·Σ eᵢ·alloyᵢ·beatᵢ, 0, 10) V |
| Mod Col C | clamp(10/3·Σ eᵢ·amDepthᵢ·amᵢ, 0, 10) V |

`eᵢ` = voice envelope; `beatᵢ` and `amᵢ` = its modulation phases. Σ is over voices 1–3.

## Notes

- Six modes per voice; higher modes decay faster. Attack fade-in = 3 ms.
- Frequency CV is not 1 V/oct; it offsets the normalized Frequency control.
- Monophonic. Voices and their trigger/CV inputs are independent.
