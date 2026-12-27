/*
 * Grotto FALLS - three struck, inharmonic modal voices.
 *
 *   DECAY      length of the modal ring (CV 0-10 V adds up to full range)
 *   FREQUENCY  voice tuning, from its home pitch up to 12 kHz
 *   MOD 1      SPREAD: fans the six oscillator frequencies over +/-1 octave
 *   MOD 2      STRETCH: upper-mode stretch and beating detune
 *   MOD 3      AM DEPTH: clean through full tremolo into overmodulation
 *   CHARACTER  PLUCK (aggressively folded odd-harmonic square-pluck) or
 *              BELL (dense inharmonic bell/plate modes)
 *
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

constexpr int FALLS_VOICES = 3;
constexpr int FALLS_MODES = 6;
constexpr int FALLS_CONTROL_INTERVAL = 16;
constexpr float FALLS_MAX_FREQ = 12000.f;
constexpr float FALLS_ATTACK_TIME = 0.003f; // smoothstep fade-in, seconds
const grotto::ExponentialRange FALLS_DECAY_RANGE(0.035f, 4.48f);

// D-A-E home pitches: each voice's Frequency control starts here at zero
// and rises exponentially to FALLS_MAX_FREQ at full scale.
constexpr float FALLS_BASE_FREQ[FALLS_VOICES] = {73.42f, 110.f, 164.81f};
const grotto::ExponentialRange FALLS_FREQ_RANGE[FALLS_VOICES] = {
    {FALLS_BASE_FREQ[0], FALLS_MAX_FREQ},
    {FALLS_BASE_FREQ[1], FALLS_MAX_FREQ},
    {FALLS_BASE_FREQ[2], FALLS_MAX_FREQ},
};

constexpr float FALLS_WIRE_RATIO[FALLS_MODES] = {1.f, 3.f, 5.f, 7.f, 9.f, 11.f};
constexpr float FALLS_METAL_RATIO[FALLS_MODES] = {1.f, 1.593f, 2.136f, 2.653f, 3.156f, 4.119f};
constexpr float FALLS_WIRE_WEIGHT[FALLS_MODES] = {1.f, 0.333333333f, 0.20f, 0.142857143f, 0.111111111f, 0.090909091f};
constexpr float FALLS_METAL_WEIGHT[FALLS_MODES] = {1.f, 0.56f, 0.40f, 0.29f, 0.22f, 0.16f};

constexpr float FALLS_AM_COS[FALLS_MODES] = {1.000000000f, 0.453596121f, -0.588501117f, -0.987479770f, -0.307332870f, 0.708669774f};
constexpr float FALLS_AM_SIN[FALLS_MODES] = {0.000000000f, 0.891207360f, 0.808496404f, -0.157745694f, -0.951602074f, -0.705540326f};

inline uint32_t fallsSeed(int voice) {
  // Fixed per-voice seeds make reset/regression behavior deterministic.
  uint32_t seed = 0x9E3779B9u ^ (uint32_t)(voice + 1) * 0x85EBCA6Bu;
  return seed ? seed : 1u;
}

struct FallsVoice {
  dsp::SchmittTrigger trigger;
  dsp::SchmittTrigger buttonTrigger;
  dsp::BiquadFilter filter;
  uint32_t rng = 0x9E3779B9u;

  float reA[FALLS_MODES] = {};
  float imA[FALLS_MODES] = {};
  float reB[FALLS_MODES] = {};
  float imB[FALLS_MODES] = {};

  float cosA[FALLS_MODES] = {};
  float sinA[FALLS_MODES] = {};
  float cosB[FALLS_MODES] = {};
  float sinB[FALLS_MODES] = {};
  float damp[FALLS_MODES] = {};

  float envelope = 0.f;
  float envelopeCoeff = 1.f;

  float mod1 = 0.f;
  float mod2 = 0.f;
  float mod3 = 0.f;
  float preGain = 0.8f;
  float amDepth = 0.f;
  float attackGain = 0.f;
  float attackPhase = 0.f;
  float attackStep = 0.f;

  float amPhase = 0.f;
  float amInc = 0.f;
  float shimPhase = 0.f;
  float shimInc = 0.f;

  bool metal = true;
  int controlCountdown = 0;
};

void resetFallsVoice(FallsVoice &voice, int index) {
  voice = FallsVoice();
  voice.rng = fallsSeed(index);
  voice.trigger.reset();
}

void triggerFallsVoice(FallsVoice &voice, float velocity, bool metal) {
  voice.envelope = velocity;
  voice.attackPhase = 0.f;
  voice.attackGain = 0.f;
  voice.amPhase = 0.f;
  voice.shimPhase = 0.f;
  voice.metal = metal;

  const float strikePhase = metal ? 0.f : grotto::randomUnit(voice.rng) * grotto::TWO_PI;
  for (int p = 0; p < FALLS_MODES; p++) {
    const float phase = metal ? grotto::randomUnit(voice.rng) * grotto::TWO_PI : strikePhase * FALLS_WIRE_RATIO[p];
    const float re = velocity * std::cos(phase);
    const float im = velocity * std::sin(phase);
    voice.reA[p] = re;
    voice.imA[p] = im;
    voice.reB[p] = re;
    voice.imB[p] = im;
  }

  voice.controlCountdown = 0;
}

void updateFallsVoice(FallsVoice &voice, int voiceIndex, const Module::ProcessArgs &args, float decayPos, float frequencyPos, float mod1, float mod2, float mod3, bool metal) {
  const float dt = args.sampleTime;

  voice.mod1 = mod1;
  voice.mod2 = mod2;
  voice.mod3 = mod3;
  voice.metal = metal;
  voice.attackStep = clamp(dt / FALLS_ATTACK_TIME, 0.f, 1.f);

  // Decay is the base ring time. BELL rings for around 4.5 s at the top;
  // PLUCK is deliberately shorter and punchier, with its upper harmonics
  // dying quickly into a hard plucked tail.
  const float baseTau = FALLS_DECAY_RANGE.valueAt(decayPos);
  const float tau = metal ? baseTau : baseTau * 0.70f;
  voice.envelopeCoeff = std::exp(-dt / std::max(tau, 1e-4f));

  // Frequency rises exponentially from the voice's D-A-E home pitch to
  // 12 kHz. Modes are clamped to the same 12 kHz ceiling (and below Nyquist
  // on unusually low sample rates) so the top of the range stays playable.
  const float baseFrequency = FALLS_FREQ_RANGE[voiceIndex].valueAt(frequencyPos);
  const float maxFrequency = std::min(FALLS_MAX_FREQ, 0.45f / dt);
  const float *ratios = metal ? FALLS_METAL_RATIO : FALLS_WIRE_RATIO;
  const float partialSlope = metal ? 0.10f : 0.32f;

  const float amRate = clamp(baseFrequency * 0.5f, 0.25f, 8192.f);
  voice.amInc = clamp(amRate * dt, 0.f, 0.25f);
  voice.amDepth = 2.f * mod3;
  const float depthEnergy = 1.f - voice.amDepth + voice.amDepth * voice.amDepth / 3.f;
  voice.preGain = 0.85f / std::sqrt(depthEnergy);

  const float spreadOctaves = mod1;

  float beatFrequency = 0.f;

  for (int p = 0; p < FALLS_MODES; p++) {
    const float spreadPosition = 2.f * (float)p / (float)(FALLS_MODES - 1) - 1.f;
    const float spread = dsp::exp2_taylor5(spreadPosition * spreadOctaves);
    const float ratio = ratios[p] * spread * (1.f + 0.07f * mod2 * (float)p);
    const float split = mod2 * (metal ? 0.006f : 0.008f) * (1.f + 0.12f * (float)p);
    const float frequency = baseFrequency * ratio;
    const float freqA = clamp(frequency * (1.f + split), 5.f, maxFrequency);
    const float freqB = clamp(frequency * (1.f - split), 5.f, maxFrequency);
    const float angleA = grotto::TWO_PI * freqA * dt;
    const float angleB = grotto::TWO_PI * freqB * dt;

    voice.cosA[p] = std::cos(angleA);
    voice.sinA[p] = std::sin(angleA);
    voice.cosB[p] = std::cos(angleB);
    voice.sinB[p] = std::sin(angleB);

    const float partialTau = tau / (1.f + (float)p * partialSlope);
    voice.damp[p] = std::exp(-dt / std::max(partialTau, 1e-4f));

    if (p == 2) {
      beatFrequency = 0.5f * (freqA - freqB);
    }
  }

  const float filterCutoff = clamp(baseFrequency * (metal ? 2.5f : 1.75f), 20.f, maxFrequency);
  voice.filter.setParameters(metal ? dsp::BiquadFilter::LOWPASS : dsp::BiquadFilter::HIGHPASS, filterCutoff * dt, 0.70710678f, 1.f);

  // The detuned pair's amplitude envelope moves at |fA - fB| / 2.
  voice.shimInc = clamp(beatFrequency * dt, 0.f, 0.25f);
  voice.controlCountdown = FALLS_CONTROL_INTERVAL;
}

} // namespace

struct _FALLS : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    VOICE1_DECAY,
    VOICE1_FREQUENCY,
    VOICE1_MOD1,
    VOICE1_MOD2,
    VOICE1_MOD3,
    VOICE2_DECAY,
    VOICE2_FREQUENCY,
    VOICE2_MOD1,
    VOICE2_MOD2,
    VOICE2_MOD3,
    VOICE3_DECAY,
    VOICE3_FREQUENCY,
    VOICE3_MOD1,
    VOICE3_MOD2,
    VOICE3_MOD3,
    VOICE1_CHARACTER,
    VOICE2_CHARACTER,
    VOICE3_CHARACTER,
    VOICE1_TRIGGER_BUTTON,
    VOICE2_TRIGGER_BUTTON,
    VOICE3_TRIGGER_BUTTON,
    PARAMS_LEN
  };
  enum Inputs {
    VOICE1_TRIGGER_INPUT,
    VOICE1_DECAY_INPUT,
    VOICE1_FREQUENCY_INPUT,
    VOICE1_MOD1_INPUT,
    VOICE1_MOD2_INPUT,
    VOICE1_MOD3_INPUT,
    VOICE2_TRIGGER_INPUT,
    VOICE2_DECAY_INPUT,
    VOICE2_FREQUENCY_INPUT,
    VOICE2_MOD1_INPUT,
    VOICE2_MOD2_INPUT,
    VOICE2_MOD3_INPUT,
    VOICE3_TRIGGER_INPUT,
    VOICE3_DECAY_INPUT,
    VOICE3_FREQUENCY_INPUT,
    VOICE3_MOD1_INPUT,
    VOICE3_MOD2_INPUT,
    VOICE3_MOD3_INPUT,
    INPUTS_LEN
  };
  enum Outputs {
    VOICE1_OUT,
    VOICE2_OUT,
    VOICE3_OUT,
    MOD_COLUMN_A_OUT,
    MOD_COLUMN_B_OUT,
    MOD_COLUMN_C_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    VOICE1_ENVELOPE_LIGHT,
    VOICE1_MOD1_LIGHT,
    VOICE1_MOD2_LIGHT,
    VOICE1_MOD3_LIGHT,
    VOICE1_OUT_LIGHT,
    VOICE1_OUT_RED_LIGHT,
    VOICE2_ENVELOPE_LIGHT,
    VOICE2_MOD1_LIGHT,
    VOICE2_MOD2_LIGHT,
    VOICE2_MOD3_LIGHT,
    VOICE2_OUT_LIGHT,
    VOICE2_OUT_RED_LIGHT,
    VOICE3_ENVELOPE_LIGHT,
    VOICE3_MOD1_LIGHT,
    VOICE3_MOD2_LIGHT,
    VOICE3_MOD3_LIGHT,
    VOICE3_OUT_LIGHT,
    VOICE3_OUT_RED_LIGHT,
    LIGHTS_LEN
  };

  // Voice-indexed views of the control IDs.
  static const int VOICE_DECAY_PARAM[FALLS_VOICES];
  static const int VOICE_FREQUENCY_PARAM[FALLS_VOICES];
  static const int VOICE_MOD1_PARAM[FALLS_VOICES];
  static const int VOICE_MOD2_PARAM[FALLS_VOICES];
  static const int VOICE_MOD3_PARAM[FALLS_VOICES];
  static const int VOICE_TRIGGER_INPUT[FALLS_VOICES];
  static const int VOICE_DECAY_INPUT[FALLS_VOICES];
  static const int VOICE_FREQUENCY_INPUT[FALLS_VOICES];
  static const int VOICE_MOD1_INPUT[FALLS_VOICES];
  static const int VOICE_MOD2_INPUT[FALLS_VOICES];
  static const int VOICE_MOD3_INPUT[FALLS_VOICES];
  static const int VOICE_TRIGGER_BUTTON[FALLS_VOICES];
  static const int VOICE_CHARACTER_SWITCH[FALLS_VOICES];
  static const int VOICE_OUTPUT[FALLS_VOICES];
  static const int VOICE_ENVELOPE_LIGHT[FALLS_VOICES];
  static const int VOICE_MOD1_LIGHT[FALLS_VOICES];
  static const int VOICE_MOD2_LIGHT[FALLS_VOICES];
  static const int VOICE_MOD3_LIGHT[FALLS_VOICES];
  static const int VOICE_OUT_LIGHT[FALLS_VOICES];

  _FALLS() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    for (int v = 0; v < FALLS_VOICES; v++) {
      const std::string prefix = string::f("Voice %d ", v + 1);

      configParam(VOICE_DECAY_PARAM[v], 0.f, 1.f, 0.f, prefix + "Decay", " s", FALLS_DECAY_RANGE.ratio(), FALLS_DECAY_RANGE.minimum);
      configParam(VOICE_FREQUENCY_PARAM[v], 0.f, 1.f, 0.f, prefix + "Frequency", " Hz", FALLS_FREQ_RANGE[v].ratio(), FALLS_BASE_FREQ[v]);
      configParam(VOICE_MOD1_PARAM[v], 0.f, 1.f, 0.f, prefix + "Spread", " oct", 0.f, 1.f);
      configParam(VOICE_MOD2_PARAM[v], 0.f, 1.f, 0.f, prefix + "Stretch", "%", 0.f, 100.f);
      configParam(VOICE_MOD3_PARAM[v], 0.f, 1.f, 0.f, prefix + "AM depth", "%", 0.f, 100.f);
      configButton(VOICE_TRIGGER_BUTTON[v], string::f("Trigger Voice %d", v + 1));
      configSwitch(VOICE_CHARACTER_SWITCH[v], 0.f, 1.f, 1.f, prefix + "Character", {"PLUCK", "BELL"});

      configInput(VOICE_TRIGGER_INPUT[v], prefix + "Trigger");
      configInput(VOICE_DECAY_INPUT[v], prefix + "Decay");
      configInput(VOICE_FREQUENCY_INPUT[v], prefix + "Frequency");
      configInput(VOICE_MOD1_INPUT[v], prefix + "Spread");
      configInput(VOICE_MOD2_INPUT[v], prefix + "Stretch");
      configInput(VOICE_MOD3_INPUT[v], prefix + "AM depth");

      configOutput(VOICE_OUTPUT[v], string::f("Voice %d", v + 1));

      configLight(VOICE_ENVELOPE_LIGHT[v], prefix + "Envelope");
      configLight(VOICE_MOD1_LIGHT[v], prefix + "Spread");
      configLight(VOICE_MOD2_LIGHT[v], prefix + "Stretch");
      configLight(VOICE_MOD3_LIGHT[v], prefix + "AM depth");
      configLight(VOICE_OUT_LIGHT[v], prefix + "Out");
    }

    configOutput(MOD_COLUMN_A_OUT, "Mod Col A");
    configOutput(MOD_COLUMN_B_OUT, "Mod Col B");
    configOutput(MOD_COLUMN_C_OUT, "Mod Col C");

    resetVoices();
  }

  FallsVoice voices[FALLS_VOICES];

  void resetVoices() {
    for (int v = 0; v < FALLS_VOICES; v++)
      resetFallsVoice(voices[v], v);
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    resetVoices();
  }

  void onSampleRateChange(const SampleRateChangeEvent &e) override {
    Module::onSampleRateChange(e);
    for (int v = 0; v < FALLS_VOICES; v++)
      voices[v].controlCountdown = 0;
  }

  void process(const ProcessArgs &args) override {
    // The module is deliberately monophonic. An Output starts at zero
    // channels (unconnected), so set its channel count on every step.
    for (int i = 0; i < OUTPUTS_LEN; i++)
      outputs[i].setChannels(1);

    float columnA = 0.f;
    float columnB = 0.f;
    float columnC = 0.f;

    for (int v = 0; v < FALLS_VOICES; v++) {
      FallsVoice &voice = voices[v];

      const float triggerVoltage = inputs[VOICE_TRIGGER_INPUT[v]].getVoltage();
      const bool metal = params[VOICE_CHARACTER_SWITCH[v]].getValue() > 0.5f;
      const bool inputTriggered = voice.trigger.process(triggerVoltage, 0.1f, 1.f);
      const bool buttonTriggered = voice.buttonTrigger.process(params[VOICE_TRIGGER_BUTTON[v]].getValue(), 0.1f, 0.5f);
      if (inputTriggered || buttonTriggered) {
        // An input strike keeps its voltage-controlled velocity; pressing a
        // front-panel trigger button is always a full-velocity hit.
        const float velocity = inputTriggered ? clamp(triggerVoltage * 0.1f, 0.15f, 1.f) : 1.f;
        triggerFallsVoice(voice, velocity, metal);
      }

      if (voice.controlCountdown <= 0) {
        const float decayPos = clamp(params[VOICE_DECAY_PARAM[v]].getValue() + inputs[VOICE_DECAY_INPUT[v]].getVoltage() * 0.1f, 0.f, 1.f);
        const float frequencyPos = clamp(params[VOICE_FREQUENCY_PARAM[v]].getValue() + inputs[VOICE_FREQUENCY_INPUT[v]].getVoltage() * 0.1f, 0.f, 1.f);
        const float mod1 = clamp(params[VOICE_MOD1_PARAM[v]].getValue() + inputs[VOICE_MOD1_INPUT[v]].getVoltage() * 0.1f, 0.f, 1.f);
        const float mod2 = clamp(params[VOICE_MOD2_PARAM[v]].getValue() + inputs[VOICE_MOD2_INPUT[v]].getVoltage() * 0.1f, 0.f, 1.f);
        const float mod3 = clamp(params[VOICE_MOD3_PARAM[v]].getValue() + inputs[VOICE_MOD3_INPUT[v]].getVoltage() * 0.1f, 0.f, 1.f);
        updateFallsVoice(voice, v, args, decayPos, frequencyPos, mod1, mod2, mod3, metal);
      }
      voice.controlCountdown--;

      if (voice.attackPhase < 1.f) {
        voice.attackPhase = std::min(1.f, voice.attackPhase + voice.attackStep);
        const float a = voice.attackPhase;
        voice.attackGain = a * a * (3.f - 2.f * a);
      }

      const float amAngle = grotto::TWO_PI * voice.amPhase;
      const float amCos = std::cos(amAngle);
      const float amSin = std::sin(amAngle);

      float modeSignal = 0.f;
      const float *weights = voice.metal ? FALLS_METAL_WEIGHT : FALLS_WIRE_WEIGHT;
      for (int p = 0; p < FALLS_MODES; p++) {
        const float aRe = voice.reA[p] * voice.cosA[p] - voice.imA[p] * voice.sinA[p];
        const float aIm = voice.reA[p] * voice.sinA[p] + voice.imA[p] * voice.cosA[p];
        const float bRe = voice.reB[p] * voice.cosB[p] - voice.imB[p] * voice.sinB[p];
        const float bIm = voice.reB[p] * voice.sinB[p] + voice.imB[p] * voice.cosB[p];

        voice.reA[p] = aRe * voice.damp[p];
        voice.imA[p] = aIm * voice.damp[p];
        voice.reB[p] = bRe * voice.damp[p];
        voice.imB[p] = bIm * voice.damp[p];

        const float amWave = 0.5f + 0.5f * (amCos * FALLS_AM_COS[p] - amSin * FALLS_AM_SIN[p]);
        const float amGain = 1.f - voice.amDepth * (1.f - amWave);
        modeSignal += weights[p] * amGain * 0.5f * (voice.imA[p] + voice.imB[p]);
      }

      const float pre = modeSignal * voice.preGain;
      float rawOut = voice.metal ? 5.f * std::tanh(pre) : 5.f * std::sin(pre * 3.2f);
      if (!std::isfinite(rawOut))
        rawOut = 0.f;

      const float filtered = voice.filter.process(rawOut * voice.attackGain);
      const float out = std::isfinite(filtered) ? 5.f * std::tanh(filtered * 0.2f) : 0.f;
      outputs[VOICE_OUTPUT[v]].setVoltage(out);

      voice.amPhase += voice.amInc;
      if (voice.amPhase >= 1.f)
        voice.amPhase -= std::floor(voice.amPhase);
      voice.shimPhase += voice.shimInc;
      if (voice.shimPhase >= 1.f)
        voice.shimPhase -= std::floor(voice.shimPhase);

      const float amPulse = 0.5f + 0.5f * amCos;
      const float beat = 0.5f + 0.5f * std::cos(grotto::TWO_PI * voice.shimPhase);
      const float spreadMod = voice.mod1 * voice.envelope;
      const float alloyMod = voice.mod2 * voice.envelope * beat;
      const float amDepthMod = voice.mod3 * voice.envelope * amPulse;

      columnA += spreadMod;
      columnB += alloyMod;
      columnC += amDepthMod;

      lights[VOICE_ENVELOPE_LIGHT[v]].setSmoothBrightness(clamp(voice.envelope, 0.f, 1.f), args.sampleTime);
      lights[VOICE_MOD1_LIGHT[v]].setSmoothBrightness(clamp(spreadMod, 0.f, 1.f), args.sampleTime);
      lights[VOICE_MOD2_LIGHT[v]].setSmoothBrightness(clamp(alloyMod, 0.f, 1.f), args.sampleTime);
      lights[VOICE_MOD3_LIGHT[v]].setSmoothBrightness(clamp(amDepthMod, 0.f, 1.f), args.sampleTime);
      grotto::setSignedLight(this, VOICE_OUT_LIGHT[v], out * 0.2f, args.sampleTime);

      voice.envelope *= voice.envelopeCoeff;
    }

    outputs[MOD_COLUMN_A_OUT].setVoltage(clamp(columnA * (10.f / 3.f), 0.f, 10.f));
    outputs[MOD_COLUMN_B_OUT].setVoltage(clamp(columnB * (10.f / 3.f), 0.f, 10.f));
    outputs[MOD_COLUMN_C_OUT].setVoltage(clamp(columnC * (10.f / 3.f), 0.f, 10.f));
  }
};

const int _FALLS::VOICE_DECAY_PARAM[FALLS_VOICES] = {
    _FALLS::VOICE1_DECAY, _FALLS::VOICE2_DECAY, _FALLS::VOICE3_DECAY};
const int _FALLS::VOICE_FREQUENCY_PARAM[FALLS_VOICES] = {
    _FALLS::VOICE1_FREQUENCY, _FALLS::VOICE2_FREQUENCY, _FALLS::VOICE3_FREQUENCY};
const int _FALLS::VOICE_MOD1_PARAM[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD1, _FALLS::VOICE2_MOD1, _FALLS::VOICE3_MOD1};
const int _FALLS::VOICE_MOD2_PARAM[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD2, _FALLS::VOICE2_MOD2, _FALLS::VOICE3_MOD2};
const int _FALLS::VOICE_MOD3_PARAM[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD3, _FALLS::VOICE2_MOD3, _FALLS::VOICE3_MOD3};
const int _FALLS::VOICE_TRIGGER_INPUT[FALLS_VOICES] = {
    _FALLS::VOICE1_TRIGGER_INPUT, _FALLS::VOICE2_TRIGGER_INPUT, _FALLS::VOICE3_TRIGGER_INPUT};
const int _FALLS::VOICE_DECAY_INPUT[FALLS_VOICES] = {
    _FALLS::VOICE1_DECAY_INPUT, _FALLS::VOICE2_DECAY_INPUT, _FALLS::VOICE3_DECAY_INPUT};
const int _FALLS::VOICE_FREQUENCY_INPUT[FALLS_VOICES] = {
    _FALLS::VOICE1_FREQUENCY_INPUT, _FALLS::VOICE2_FREQUENCY_INPUT, _FALLS::VOICE3_FREQUENCY_INPUT};
const int _FALLS::VOICE_MOD1_INPUT[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD1_INPUT, _FALLS::VOICE2_MOD1_INPUT, _FALLS::VOICE3_MOD1_INPUT};
const int _FALLS::VOICE_MOD2_INPUT[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD2_INPUT, _FALLS::VOICE2_MOD2_INPUT, _FALLS::VOICE3_MOD2_INPUT};
const int _FALLS::VOICE_MOD3_INPUT[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD3_INPUT, _FALLS::VOICE2_MOD3_INPUT, _FALLS::VOICE3_MOD3_INPUT};
const int _FALLS::VOICE_TRIGGER_BUTTON[FALLS_VOICES] = {
    _FALLS::VOICE1_TRIGGER_BUTTON, _FALLS::VOICE2_TRIGGER_BUTTON, _FALLS::VOICE3_TRIGGER_BUTTON};
const int _FALLS::VOICE_CHARACTER_SWITCH[FALLS_VOICES] = {
    _FALLS::VOICE1_CHARACTER, _FALLS::VOICE2_CHARACTER, _FALLS::VOICE3_CHARACTER};
const int _FALLS::VOICE_OUTPUT[FALLS_VOICES] = {
    _FALLS::VOICE1_OUT, _FALLS::VOICE2_OUT, _FALLS::VOICE3_OUT};
const int _FALLS::VOICE_ENVELOPE_LIGHT[FALLS_VOICES] = {
    _FALLS::VOICE1_ENVELOPE_LIGHT, _FALLS::VOICE2_ENVELOPE_LIGHT, _FALLS::VOICE3_ENVELOPE_LIGHT};
const int _FALLS::VOICE_MOD1_LIGHT[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD1_LIGHT, _FALLS::VOICE2_MOD1_LIGHT, _FALLS::VOICE3_MOD1_LIGHT};
const int _FALLS::VOICE_MOD2_LIGHT[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD2_LIGHT, _FALLS::VOICE2_MOD2_LIGHT, _FALLS::VOICE3_MOD2_LIGHT};
const int _FALLS::VOICE_MOD3_LIGHT[FALLS_VOICES] = {
    _FALLS::VOICE1_MOD3_LIGHT, _FALLS::VOICE2_MOD3_LIGHT, _FALLS::VOICE3_MOD3_LIGHT};
const int _FALLS::VOICE_OUT_LIGHT[FALLS_VOICES] = {
    _FALLS::VOICE1_OUT_LIGHT, _FALLS::VOICE2_OUT_LIGHT, _FALLS::VOICE3_OUT_LIGHT};

struct _FALLSWidget : ModuleWidget {
  _FALLSWidget(_FALLS *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/FALLS.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 95.1), module, _FALLS::VOICE1_DECAY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(141, 100.8), module, _FALLS::VOICE1_FREQUENCY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 50.8), module, _FALLS::VOICE1_MOD1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(258, 50.8), module, _FALLS::VOICE1_MOD2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 50.8), module, _FALLS::VOICE1_MOD3));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 196.4), module, _FALLS::VOICE2_DECAY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(141, 202), module, _FALLS::VOICE2_FREQUENCY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 152), module, _FALLS::VOICE2_MOD1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(258, 152), module, _FALLS::VOICE2_MOD2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 152), module, _FALLS::VOICE2_MOD3));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 297.2), module, _FALLS::VOICE3_DECAY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(141, 303.2), module, _FALLS::VOICE3_FREQUENCY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 253.3), module, _FALLS::VOICE3_MOD1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(258, 253.3), module, _FALLS::VOICE3_MOD2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 253.3), module, _FALLS::VOICE3_MOD3));

    addParam(createLightParamCentered<VCVLightButton<VCVBezelLight<WhiteLight>>>(Vec(101.4, 70), module, _FALLS::VOICE1_TRIGGER_BUTTON, _FALLS::VOICE1_ENVELOPE_LIGHT));
    addParam(createLightParamCentered<VCVLightButton<VCVBezelLight<WhiteLight>>>(Vec(101.4, 171.5), module, _FALLS::VOICE2_TRIGGER_BUTTON, _FALLS::VOICE2_ENVELOPE_LIGHT));
    addParam(createLightParamCentered<VCVLightButton<VCVBezelLight<WhiteLight>>>(Vec(101.4, 273), module, _FALLS::VOICE3_TRIGGER_BUTTON, _FALLS::VOICE3_ENVELOPE_LIGHT));

    /* SWITCHES */
    addParam(createParamCentered<CKSS>((Vec(346.9, 49)), module, _FALLS::VOICE1_CHARACTER));
    addParam(createParamCentered<CKSS>((Vec(346.9, 151.8)), module, _FALLS::VOICE2_CHARACTER));
    addParam(createParamCentered<CKSS>((Vec(346.9, 253)), module, _FALLS::VOICE3_CHARACTER));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 50.6), module, _FALLS::VOICE1_TRIGGER_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 50.6), module, _FALLS::VOICE1_DECAY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 103.4), module, _FALLS::VOICE1_FREQUENCY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 88.9), module, _FALLS::VOICE1_MOD1_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 88.9), module, _FALLS::VOICE1_MOD2_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 88.9), module, _FALLS::VOICE1_MOD3_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 151.8), module, _FALLS::VOICE2_TRIGGER_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 151.8), module, _FALLS::VOICE2_DECAY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 204.7), module, _FALLS::VOICE2_FREQUENCY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 190.2), module, _FALLS::VOICE2_MOD1_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 190.2), module, _FALLS::VOICE2_MOD2_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 190.2), module, _FALLS::VOICE2_MOD3_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 253), module, _FALLS::VOICE3_TRIGGER_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 253), module, _FALLS::VOICE3_DECAY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 305.9), module, _FALLS::VOICE3_FREQUENCY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 291.4), module, _FALLS::VOICE3_MOD1_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 291.4), module, _FALLS::VOICE3_MOD2_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 291.4), module, _FALLS::VOICE3_MOD3_INPUT));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 88.9), module, _FALLS::VOICE1_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 190.2), module, _FALLS::VOICE2_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 291.4), module, _FALLS::VOICE3_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(181, 338.1), module, _FALLS::MOD_COLUMN_A_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(236.4, 338.1), module, _FALLS::MOD_COLUMN_B_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(291.4, 338.1), module, _FALLS::MOD_COLUMN_C_OUT));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(181, 113.8), module, _FALLS::VOICE1_MOD1_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(236.2, 113.8), module, _FALLS::VOICE1_MOD2_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(291.4, 113.8), module, _FALLS::VOICE1_MOD3_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(346.9, 113.8), module, _FALLS::VOICE1_OUT_LIGHT));

    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(181, 214.3), module, _FALLS::VOICE2_MOD1_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(236.2, 214.3), module, _FALLS::VOICE2_MOD2_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(291.4, 214.3), module, _FALLS::VOICE2_MOD3_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(346.9, 214.3), module, _FALLS::VOICE2_OUT_LIGHT));

    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(181, 315.5), module, _FALLS::VOICE3_MOD1_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(236.2, 315.5), module, _FALLS::VOICE3_MOD2_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(291.4, 315.5), module, _FALLS::VOICE3_MOD3_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(346.9, 315.5), module, _FALLS::VOICE3_OUT_LIGHT));
  }
};

Model *model_FALLS = createModel<_FALLS, _FALLSWidget>("FALLS");
