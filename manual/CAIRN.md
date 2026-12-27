# CAIRN

![CAIRN panel](images/CAIRN.png)

8-stage shift register.

```
on rising CLOCK:  state ← ((state << 1) | bit) & 0xFF;  bit = (DATA > 1 V)
Data n = 10·((state >> (n−1)) & 1) V,  n = 1..8
Stepped = −5 + 10·state/255 V
```

Data 1 is the newest bit and least significant; Data 8 is the oldest and most significant.

## Inputs

| Jack | Function |
| --- | --- |
| DATA | Bit sampled on a rising CLOCK edge. |
| CLOCK | Rising edge shifts the register. |

## Outputs

| Jack | Function |
| --- | --- |
| Data 1–8 | Stage bits, 0 or 10 V. |
| Stepped | Bipolar value of all eight bits. |

## Notes

- Polyphonic, up to 16 channels. Channel count = max(DATA, CLOCK); one register per channel.
- LEDs show channel 1.
- Reset: `state = 0`; Data 1–8 = 0 V, Stepped = −5 V.
