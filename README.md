# Grotto

My VCVR2 modules

- 12/27/26 - I've been working on each of these modules for the past year entirely in affinity designer & pure-data through various iterations of each. I have had them without labels until just the last couple days but finally decided to add labels. There is some helper junk python DS provided which makes my PNG panels + components images for the manual, but it's not worth including, maybe a secondary tool for that kind of thing.

## [BASIN](manual/BASIN.md) — 22 hp

![BASIN panel](manual/images/BASIN.png)

- four triangle voices, A–D, in a modulation ring

## [CAIRN](manual/CAIRN.md) — 3 hp

![CAIRN panel](manual/images/CAIRN.png)

- 8-stage shift register
- stepped: 8-bit state as bipolar voltage

## [CRICKET](manual/CRICKET.md) — 8 hp

![CRICKET panel](manual/images/CRICKET.png)

- two independent low-pass gates
- resonant switch, no self-oscillation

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
- mod col A/B/C from envelopes; monophonic

## [GLYPH](manual/GLYPH.md) — 4 hp

![GLYPH panel](manual/images/GLYPH.png)

- three 1-to-2 switches
- 1 normalled → +10 V, 2 → B1, 3 → B2

## [LICHEN](manual/LICHEN.md) — 10 hp

![LICHEN panel](manual/images/LICHEN.png)

- macro waveshaper and logic
- ten outputs: fold, phase, ring, quantize, compare, pulse

## [RIPPLE](manual/RIPPLE.md) — 3 hp

![RIPPLE panel](manual/images/RIPPLE.png)

- tap-tempo quad sine lfo
- four sine outputs up to p+90deg phase spread
- tap mult: ×0.5, ×1, ×2

## [SKITTER](manual/SKITTER.md) — 20 hp

![SKITTER panel](manual/images/SKITTER.png)

- semi-random attack/decay envelopes
- loop, trigger, gate modes

## [SMOKE](manual/SMOKE.md) — 12 hp

![SMOKE panel](manual/images/SMOKE.png)

- feedback tool, chain/parallel, multiple effects
- three mono multi-tap delays
- three variable bandpass filtered taps per lane
- soft-clipped feedback; no dry path

## [SOLEMN](manual/SOLEMN.md) — 12 hp

![SOLEMN panel](manual/images/SOLEMN.png)

- gain+distortion into bitcrusher/srr
- each section can be used independently, shared tonal controls

## ai assistance disclosure

all module design, functionality, layout and art, other than the default VCV componentLibrary were created **without** use of llms.

Deepseek 4.1-Flash has assisted in the development of the software internals, at my discretion and review.

## license

Grotto is licensed under the [GNU General Public License v3.0 or later](LICENSE-GPLv3.txt) (GPL-3.0-or-later).
