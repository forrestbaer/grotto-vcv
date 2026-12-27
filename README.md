# Grotto

My VCVR2 modules

- 12/27/26 - I've been working on each of these modules for the past year entirely in affinity designer & pure-data through various iterations of each. I have had them without labels until just the last couple days but finally decided to add labels. There is some helper junk python DS provided which makes my PNG panels + components images for the manual, but it's not worth including, maybe a secondary tool for that kind of thing.

## [BASIN](manual/BASIN.md) — 22 hp

![BASIN panel](manual/images/BASIN.png)

- four triangle voices, A–D, in a modulation ring
- rate, phase, level, mod per voice
- mod takes phase or amplitude from the previous voice
- center outputs: adjacent sums, diagonal ring mods
- basin: wavefold and coupling; reset/sync

## [CAIRN](manual/CAIRN.md) — 3 hp

![CAIRN panel](manual/images/CAIRN.png)

- 8-stage shift register
- data sampled on rising clock
- data 1 newest → data 8 oldest
- stepped: 8-bit state as bipolar voltage
- up to 16 channels; leds show channel 1; reset clears

## [CRICKET](manual/CRICKET.md) — 8 hp

![CRICKET panel](manual/images/CRICKET.png)

- two independent low-pass gates
- each: filter, vca, decay envelope from bang
- pre-gain, decay
- resonant switch: Q 1.8, 20 ms crossfade, no self-oscillation
- up to 16 channels per section

## [DRIPS](manual/DRIPS.md) — 10 hp

![DRIPS panel](manual/images/DRIPS.png)

- probabilistic clock divider
- internal clock, or external clock with ×/÷ ratios
- two clock outputs pass pulses by chance; bias shifts odds
- upbeat and downbeat divisions: 2, 3, 7, 11
- reset clears count; monophonic

## [FALLS](manual/FALLS.md) — 26 hp

![FALLS panel](manual/images/FALLS.png)

- three independent modal percussion voices
- six resonant modes per voice
- decay, frequency, spread, stretch, am depth per voice
- pluck/bell character, trigger input and button
- mod col A/B/C from envelopes; monophonic

## [GLYPH](manual/GLYPH.md) — 4 hp

![GLYPH panel](manual/images/GLYPH.png)

- three 1-to-2 switches
- source → A or B
- rising edge at switch, or manual switch press, toggles route
- normalled sources: 1 → +10 V, 2 → B1, 3 → B2
- state per channel, up to 16; reset → all A

## [LICHEN](manual/LICHEN.md) — 10 hp

![LICHEN panel](manual/images/LICHEN.png)

- macro waveshaper and logic
- inputs: X (normalled +1 V), Y (macro + macro cv)
- Omega (1–π), Zeta, macro controls
- ten outputs: fold, phase, ring, quantize, compare, pulse
- up to 16 channels

## [RIPPLE](manual/RIPPLE.md) — 3 hp

![RIPPLE panel](manual/images/RIPPLE.png)

- tap-tempo quad sine lfo
- four sine outputs, spaced by phase spread
- tap tempo: rising edges set the interval
- tap mult: ×0.5, ×1, ×2
- silent until a tempo is measured; leds mirror outputs

## [SKITTER](manual/SKITTER.md) — 20 hp

![SKITTER panel](manual/images/SKITTER.png)

- dual semi-random attack/decay envelope
- loop, trigger, gate modes
- attack, decay, amplitude, shape, deviation per side
- smooth random traverse; cv inputs; manual trigger
- envelope, end triggers, traverse/inverted traverse; 16 channels

## [SMOKE](manual/SMOKE.md) — 12 hp

![SMOKE panel](manual/images/SMOKE.png)

- three mono multi-tap delays, lanes A/B/C
- three filtered taps per lane, 50/30/20 mix
- shared center frequency, width, filter resonance, tap filter tilt
- per-lane tap times and feedback; tap time scale
- soft-clipped feedback; no dry path

## [SOLEMN](manual/SOLEMN.md) — 12 hp

![SOLEMN panel](manual/images/SOLEMN.png)

- two channels: distortion → bitcrusher
- distortion: clip, dirt, per-channel gain
- bitcrusher: rate, bits; 4-pole 8 kHz low-pass
- distortion output normalled to bitcrusher input
- shared controls and cv; up to 16 channels

## ai assistance disclosure

all module design, functionality, layout and art, other than the default VCV componentLibrary were created **without** use of llms.

Deepseek 4.1-Flash has assisted in the development of the software internals, at my discretion and review.

## license

Grotto is licensed under the [GNU General Public License v3.0 or later](LICENSE-GPLv3.txt) (GPL-3.0-or-later).
