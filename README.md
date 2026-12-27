# Grotto

Grotto is a collection of VCV Rack 2 modules by Forrest Baer. Each module heading links to its manual; the full manual index is [manual/plugin.md](manual/plugin.md).

## [BASIN](manual/BASIN.md) — 22 HP

![BASIN panel](manual/images/BASIN.png)

BASIN is a four-voice triangle VCO/LFO with a wavefolder. Its voices are labeled A through D; each has controls for rate, phase, and level, and can apply phase or amplitude modulation to the next voice in the ring. The center outputs provide pair sums and diagonal ring modulations, while the Basin control sets wavefold amount and voice coupling. Reset/Sync restarts all four phases.

## [CAIRN](manual/CAIRN.md) — 3 HP

![CAIRN panel](manual/images/CAIRN.png)

CAIRN is an eight-stage shift register. DATA is sampled on each rising CLOCK edge and shifted through the stage outputs, from newest to oldest; Stepped gives the full register as a bipolar voltage. The register is polyphonic up to 16 channels, and a reset clears it. The LEDs show channel 1.

## [CRICKET](manual/CRICKET.md) — 8 HP

![CRICKET panel](manual/images/CRICKET.png)

CRICKET contains two independent low-pass gates. In each section, a decay envelope triggered from Bang drives a low-pass filter and VCA, with its own pre-gain and Decay controls and a Resonant switch. Each section is polyphonic up to 16 channels.

## [DRIPS](manual/DRIPS.md) — 10 HP

![DRIPS panel](manual/images/DRIPS.png)

DRIPS is a probabilistic clock divider. It can run from its internal clock or follow an external clock through selectable multipliers and divisions. The two Clock outputs pass pulses with a probability set by a shared bias control, while the upbeat and downbeat outputs mark divided beats. Reset clears the pulse stream and count.

## [FALLS](manual/FALLS.md) — 26 HP

![FALLS panel](manual/images/FALLS.png)

FALLS contains three independent modal percussion voices. Each voice has six resonant modes and its own decay, frequency, spread, stretch, and AM depth controls, a PLUCK/BELL Character switch, a trigger input, and a trigger button. The three modulation-column outputs are derived from the voice envelopes. The module is monophonic.

## [GLYPH](manual/GLYPH.md) — 4 HP

![GLYPH panel](manual/images/GLYPH.png)

GLYPH contains three 1-to-2 switches. Each section routes its Source to either A or B; a rising edge at Switch or a press of Manual Switch toggles the route. The sources are normalled for chaining, state is tracked per polyphonic channel, and reset returns every section to A.

## [LICHEN](manual/LICHEN.md) — 10 HP

![LICHEN panel](manual/images/LICHEN.png)

LICHEN is a macro waveshaper and logic module. Its X and Y inputs feed ten outputs that cover folding, phase and ring modulation, quantization, crossing detection, and threshold comparison; Omega and Zeta shape the response. It is polyphonic up to 16 channels.

## [RIPPLE](manual/RIPPLE.md) — 3 HP

![RIPPLE panel](manual/images/RIPPLE.png)

RIPPLE is a tap-tempo quad sine LFO. Rising edges at Tap tempo measure the interval, the Tap mult switch scales the resulting rate, and Phase spread sets the phase offset between the four sine outputs. It produces no output until a tempo has been measured.

## [SKITTER](manual/SKITTER.md) — 20 HP

![SKITTER panel](manual/images/SKITTER.png)

SKITTER contains two semi-random attack/decay envelope generators. Each side has LOOP, TRIGGER, and GATE modes, amplitude, shape, and deviation controls, a smooth random traverse, CV inputs, and a manual trigger. It provides envelope, end-of-stage trigger, and traverse outputs, with independent random streams on up to 16 polyphonic channels.

## [SMOKE](manual/SMOKE.md) — 12 HP

![SMOKE panel](manual/images/SMOKE.png)

SMOKE is a three-lane mono multi-tap delay. Each lane mixes three filtered taps of its input, with shared filter controls for center frequency, width, tilt, and resonance, plus per-lane feedback and tap times. Feedback is soft-clipped, and there is no dry path.

## [SOLEMN](manual/SOLEMN.md) — 12 HP

![SOLEMN panel](manual/images/SOLEMN.png)

SOLEMN pairs two distortion channels with two bitcrushers. The distortion section provides clip and dirt shaping with per-channel gain, and the bitcrusher provides rate and bit-depth reduction. Each distortion output is normalled to its bitcrusher input, and the two lanes share the processing controls.

## AI Assistance Disclosure

All module design, functionality, layout and art other than the default VCV components were created *without* use of LLMs.

Deepseek 4.1-Flash has assisted in the development of the software internals, at my discretion and review.
