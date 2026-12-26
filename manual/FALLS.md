# FALLS

Three modal percussion voices.

```
f0 = 73.42, 110, 164.81 Hz       (voices 1–3)
frequency = f0·(12000/f0)^p      (p = Frequency control, 0–1)
decay = 0.035·128^p s            (WIRE: ×0.7)
velocity = clamp(V_trigger/10, 0.15, 1)
```

## Controls

| Control | Range | Mapping |
| --- | --- | --- |
| Decay | 35 ms–4.48 s | Time constant; WIRE ×0.7. |
| Frequency | Home pitch–12 kHz | `frequency` above. |
| Mod 1 (Spread) | 0–1 oct | Mode spread factor `2^(Mod1·(2m/5−1))`, m = 0..5. |
| Mod 2 (Alloy) | 0–100% | Upper-mode stretch; mode-pair detune for beating. |
| Mod 3 (AM Depth) | 0–100% | AM depth 2·Mod3; AM rate = frequency/2. 50% = full tremolo. |
| Character | WIRE, METAL | WIRE ratios 1, 3, 5, 7, 9, 11; METAL 1, 1.593, 2.136, 2.653, 3.156, 4.119. |
| Trigger | Button | Velocity 1. |

Character defaults to METAL. CV adds `CV/10` to the normalized control.

## Inputs

| Jack | Function |
| --- | --- |
| Trigger | Rising edge starts a strike; velocity = clamp(V/10, 0.15, 1). |
| Decay, Frequency, Mod 1, Mod 2, Mod 3 | Control CVs. |

## Outputs

| Jack | Function |
| --- | --- |
| Voice 1–3 | Voice audio, ±5 V. |
| Mod Col A | clamp(10/3·Σ eᵢ·mod1ᵢ, 0, 10) V |
| Mod Col B | clamp(10/3·Σ eᵢ·mod2ᵢ·beatᵢ, 0, 10) V |
| Mod Col C | clamp(10/3·Σ eᵢ·mod3ᵢ·amᵢ, 0, 10) V |

`eᵢ` = voice envelope; `beatᵢ` and `amᵢ` = its modulation phases. Σ is over voices 1–3.

## Notes

- Six modes per voice; higher modes decay faster. Attack fade-in = 3 ms.
- Frequency CV is not 1 V/oct; it offsets the normalized Frequency control.
- Monophonic. Voices and their trigger/CV inputs are independent.
