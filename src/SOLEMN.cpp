/*
 * Grotto SOLEMN: Distortion/Grit + Bitcrusher/Sample-Rate Reducer
 *
 */
#include "plugin.hpp"

namespace {

constexpr int SOLEMN_LANES = 2;
constexpr int SOLEMN_LPF_SECTIONS = 2; // two biquads: 4-pole, 24 dB/octave

constexpr float SOLEMN_TWO_PI = 6.28318530717958647692f;
constexpr float SOLEMN_CONTROL_TIME = 0.005f; // parameter/CV smoothing, seconds
constexpr float SOLEMN_DC_CUTOFF = 10.f;      // distortion DC blocker, Hz

constexpr float SOLEMN_SOFT_KNEE = 5.f; // output soft limiter starts here, volts

constexpr float SOLEMN_RATE_DROP_OCTAVES = 6.f; // full reduction = host rate / 64
constexpr float SOLEMN_MAX_BITS = 16.f;
constexpr float SOLEMN_MIN_BITS = 2.f;
constexpr float SOLEMN_LPF_CUTOFF = 8000.f;
// 4-pole Butterworth low-pass: maximally flat, no resonant peak.
constexpr float SOLEMN_LPF_Q[SOLEMN_LPF_SECTIONS] = {0.5411961f, 1.3065630f};

struct SolemnDistChannel {
  float dcX = 0.f;
  float dcY = 0.f;
};

struct SolemnCrushChannel {
  float holdPhase = 0.f;
  float held = 0.f;
  float rateAmount = 0.f;
  float bitAmount = 0.f;
  dsp::BiquadFilter lowpass[SOLEMN_LPF_SECTIONS];
};

/** Slope-1 limiter with a smooth knee. The output approaches knee * 2. */
inline float solemnSoftClip(float x, float knee) {
  float magnitude = std::fabs(x);
  if (magnitude <= knee)
    return x;
  float y = knee + knee * (1.f - std::exp(-(magnitude - knee) / knee));
  return x < 0.f ? -y : y;
}

inline float solemnSmooth(float current, float target, float coeff) {
  float next = current + (target - current) * coeff;
  // Once the step falls below float precision, land exactly on the target.
  return next == current ? target : next;
}

} // namespace

struct _SOLEMN : Module {
  enum Params {
    KNOB_DIST,
    KNOB_DIRT,
    KNOB_CRUSH_RATE,
    KNOB_CRUSH_BITS,
    KNOB_IN1_GAIN,
    KNOB_IN2_GAIN,
    PARAMS_LEN
  };
  enum Inputs {
    IN_DIST1,
    IN_DIST2,
    IN_CRUSH1,
    IN_CRUSH2,
    CV_CRUSH_RATE,
    CV_CRUSH_BITS,
    INPUTS_LEN
  };
  enum Outputs {
    OUT_DIST1,
    OUT_DIST2,
    OUT_CRUSH1,
    OUT_CRUSH2,
    OUTPUTS_LEN
  };
  enum Lights {
    LED1,
    LED2,
    LED3,
    LED4,
    LED5,
    LED6,
    LED7,
    LED8,
    LIGHTS_LEN
  };

  SolemnDistChannel distState[SOLEMN_LANES][PORT_MAX_CHANNELS];
  SolemnCrushChannel crushState[SOLEMN_LANES][PORT_MAX_CHANNELS];
  float distOut[SOLEMN_LANES][PORT_MAX_CHANNELS] = {};

  int prevDistChannels[SOLEMN_LANES] = {};
  int prevCrushChannels[SOLEMN_LANES] = {};

  float gainSmooth[SOLEMN_LANES] = {};
  float distSmooth = 0.f;
  float dirtSmooth = 0.f;
  float lowpassSampleRate = 0.f;

  _SOLEMN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB_DIST, 0.f, 1.f, 0.3f, "Distortion/CLIP");
    configParam(KNOB_DIRT, 0.f, 1.f, 0.15f, "Dirt/Grit/Nonlinearities");
    configParam(KNOB_CRUSH_RATE, 0.f, 1.f, 0.25f, "Bitcrusher Rate Reduction");
    configParam(KNOB_CRUSH_BITS, 0.f, 1.f, 0.4f, "Bitcrusher Bit Reduction");
    // 0-1 knob position, scaled to 0-10x in process().
    configParam(KNOB_IN1_GAIN, 0.f, 1.f, 0.1f, "IN_DIST1 Gain, 0-10x");
    configParam(KNOB_IN2_GAIN, 0.f, 1.f, 0.1f, "IN_DIST2 Gain, 0-10x");

    configInput(IN_DIST1, "Audio in left");
    configInput(IN_DIST2, "Audio in right");
    configInput(IN_CRUSH1, "If nothing patched, copied from OUT_DIST1");
    configInput(IN_CRUSH2, "If nothing patched, copied from OUT_DIST2");
    configInput(CV_CRUSH_RATE, "Bitcrusher rate CV (0-10 V adds full range)");
    configInput(CV_CRUSH_BITS, "Bitcrusher bit-depth CV (0-10 V adds full range)");

    configOutput(OUT_DIST1, "CH1 Distortion");
    configOutput(OUT_DIST2, "CH2 Distortion");
    configOutput(OUT_CRUSH1, "CH1 Bitcrusher");
    configOutput(OUT_CRUSH2, "CH2 Bitcrusher");

    configLight(LED1, "Distortion input level 1");
    configLight(LED2, "Distortion input level 2");
    configLight(LED3, "Distortion output level 1");
    configLight(LED4, "Distortion clip amount");
    configLight(LED5, "Distortion output level 2");
    configLight(LED6, "Bitcrusher output level 1");
    configLight(LED7, "Bitcrusher sample clock");
    configLight(LED8, "Bitcrusher output level 2");

    resetState();
  }

  void resetState() {
    lowpassSampleRate = 0.f; // rebuild the low-pass coefficients on next process()
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      gainSmooth[lane] = params[KNOB_IN1_GAIN + lane].getValue();
      prevDistChannels[lane] = 0;
      prevCrushChannels[lane] = 0;
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        distState[lane][c] = SolemnDistChannel();
        crushState[lane][c] = SolemnCrushChannel();
        distOut[lane][c] = 0.f;
      }
    }
    distSmooth = params[KNOB_DIST].getValue();
    dirtSmooth = params[KNOB_DIRT].getValue();
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        crushState[lane][c].rateAmount = params[KNOB_CRUSH_RATE].getValue();
        crushState[lane][c].bitAmount = params[KNOB_CRUSH_BITS].getValue();
        crushState[lane][c].holdPhase = 1.f; // capture the first sample immediately
      }
    }
  }

  void updateLowpass(float sampleRate) {
    lowpassSampleRate = sampleRate;
    const float cutoff = std::min(SOLEMN_LPF_CUTOFF, 0.45f * sampleRate);
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        for (int s = 0; s < SOLEMN_LPF_SECTIONS; s++) {
          dsp::BiquadFilter &filter = crushState[lane][c].lowpass[s];
          filter.setParameters(dsp::BiquadFilter::LOWPASS, cutoff / sampleRate, SOLEMN_LPF_Q[s], 1.f);
          filter.reset();
        }
      }
    }
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    resetState();
  }

  void process(const ProcessArgs &args) override {
    const float dt = args.sampleTime;
    const float sr = args.sampleRate;
    const float controlCoeff = 1.f - std::exp(-dt / SOLEMN_CONTROL_TIME);
    const float dcCoeff = std::exp(-SOLEMN_TWO_PI * SOLEMN_DC_CUTOFF * dt);

    if (sr != lowpassSampleRate)
      updateLowpass(sr);

    // Shared distortion controls, smoothed at audio rate to avoid zipper noise.
    distSmooth = solemnSmooth(distSmooth, params[KNOB_DIST].getValue(), controlCoeff);
    dirtSmooth = solemnSmooth(dirtSmooth, params[KNOB_DIRT].getValue(), controlCoeff);

    const float dist = clamp(distSmooth, 0.f, 1.f);
    const float dirt = clamp(dirtSmooth, 0.f, 1.f);
    const float drive = 1.f + 39.f * dist * dist; // 1x at clean, 40x at full clip
    const float bias = 0.6f * dirt;
    const float biasTanh = std::tanh(bias);
    const float deadzone = 0.15f * dirt;
    const float quantLevels = dsp::exp2_taylor5(16.f - 12.f * dirt);
    // Quantisation step range for the bitcrusher's 16-to-2-bit control.
    const float minBitStep = 10.f / dsp::exp2_taylor5(SOLEMN_MAX_BITS);
    const float maxBitStep = 10.f / dsp::exp2_taylor5(SOLEMN_MIN_BITS);

    float inputPeak[SOLEMN_LANES] = {};
    float distPeak[SOLEMN_LANES] = {};
    float crushPeak[SOLEMN_LANES] = {};
    float crushClock = 0.f;
    float clipAmount = 0.f;

    // --- Distortion section -------------------------------------------------
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      const int inIdx = IN_DIST1 + lane;
      const int outIdx = OUT_DIST1 + lane;
      const bool connected = inputs[inIdx].isConnected();

      gainSmooth[lane] = solemnSmooth(gainSmooth[lane], params[KNOB_IN1_GAIN + lane].getValue(), controlCoeff);
      const float gain = 10.f * clamp(gainSmooth[lane], 0.f, 1.f);

      int channels = inputs[inIdx].getChannels();
      channels = clamp(channels, 1, PORT_MAX_CHANNELS);

      // A polyphonic cable getting wider starts its new voices from voice 0.
      for (int c = std::max(1, prevDistChannels[lane]); c < channels; c++)
        distState[lane][c] = distState[lane][0];
      prevDistChannels[lane] = channels;

      for (int c = 0; c < channels; c++) {
        const float in = connected ? inputs[inIdx].getPolyVoltage(c) : 0.f;
        const float x = in * gain;
        inputPeak[lane] = std::max(inputPeak[lane], std::fabs(x));

        // CLIP: tanh drive in a normalised (±1 = ±5 V) domain, then mix dry.
        const float clipped = std::tanh(x * drive * 0.2f) * 5.f;
        const float y = x + dist * (clipped - x);

        // DIRT: asymmetric bias, crossover dead zone and bit reduction.
        float shaped = std::tanh(y * 0.2f + bias) - biasTanh;
        shaped = clamp(shaped, -1.f, 1.f);
        float magnitude = std::fabs(shaped);
        magnitude = std::max(magnitude - deadzone, 0.f) / (1.f - deadzone);
        shaped = shaped < 0.f ? -magnitude : magnitude;
        const float quantized = std::round(shaped * quantLevels * 0.5f) * (2.f / quantLevels);
        const float z = y + dirt * (quantized * 5.f - y);

        // Remove the DC that asymmetric dirt produces.
        SolemnDistChannel &dc = distState[lane][c];
        const float dcOut = z - dc.dcX + dcCoeff * dc.dcY;
        dc.dcX = z;
        dc.dcY = dcOut;

        const float out = solemnSoftClip(dcOut, SOLEMN_SOFT_KNEE);
        outputs[outIdx].setVoltage(out, c);
        distOut[lane][c] = out;

        distPeak[lane] = std::max(distPeak[lane], std::fabs(out));
        clipAmount = std::max(clipAmount, clamp(std::fabs(out - x) * 0.2f, 0.f, 1.f));
      }
      outputs[outIdx].setChannels(channels);
    }

    // --- Bitcrusher section -------------------------------------------------
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      const int inIdx = IN_CRUSH1 + lane;
      const int outIdx = OUT_CRUSH1 + lane;
      const bool connected = inputs[inIdx].isConnected();

      // Unpatched bitcrusher inputs are normaled from the distortion outputs.
      int channels = connected ? inputs[inIdx].getChannels() : inputs[IN_DIST1 + lane].getChannels();
      channels = clamp(channels, 1, PORT_MAX_CHANNELS);

      for (int c = std::max(1, prevCrushChannels[lane]); c < channels; c++)
        crushState[lane][c] = crushState[lane][0];
      prevCrushChannels[lane] = channels;

      const bool rateCvConnected = inputs[CV_CRUSH_RATE].isConnected();
      const bool bitCvConnected = inputs[CV_CRUSH_BITS].isConnected();

      for (int c = 0; c < channels; c++) {
        const float cvRate = rateCvConnected ? inputs[CV_CRUSH_RATE].getPolyVoltage(c) : 0.f;
        const float cvBits = bitCvConnected ? inputs[CV_CRUSH_BITS].getPolyVoltage(c) : 0.f;
        const float rateTarget = clamp(params[KNOB_CRUSH_RATE].getValue() + cvRate * 0.1f, 0.f, 1.f);
        const float bitTarget = clamp(params[KNOB_CRUSH_BITS].getValue() + cvBits * 0.1f, 0.f, 1.f);

        SolemnCrushChannel &cs = crushState[lane][c];
        cs.rateAmount = solemnSmooth(cs.rateAmount, rateTarget, controlCoeff);
        cs.bitAmount = solemnSmooth(cs.bitAmount, bitTarget, controlCoeff);

        const float in = connected ? inputs[inIdx].getPolyVoltage(c) : distOut[lane][c];

        // Sample-and-hold clock. At rateAmount = 0 it runs at the host rate.
        const float heldRate = sr * dsp::exp2_taylor5(-SOLEMN_RATE_DROP_OCTAVES * cs.rateAmount);
        cs.holdPhase += heldRate * dt;
        if (cs.holdPhase >= 1.f) {
          cs.holdPhase -= 1.f;
          cs.held = in;
          crushClock = 1.f;
        }

        // Quantise the held sample. A ±5 V signal spans the 16-bit range.
        // A linear-in-bits map spends most of the knob in the practically
        // clean 16-10 bit range, so the step grows with amount squared:
        // 25% is about 6 bits, 50% about 4 bits, 75% about 2.8 bits.
        const float step = minBitStep + (maxBitStep - minBitStep) * cs.bitAmount * cs.bitAmount;
        float out = std::round(cs.held / step) * step;

        // Fixed 4-pole Butterworth low-pass at 8 kHz, just before the output.
        for (int s = 0; s < SOLEMN_LPF_SECTIONS; s++)
          out = cs.lowpass[s].process(out);

        outputs[outIdx].setVoltage(out, c);
        crushPeak[lane] = std::max(crushPeak[lane], std::fabs(out));
      }
      outputs[outIdx].setChannels(channels);
    }

    // --- Lights -------------------------------------------------------------
    // LED1/2: distortion input (post gain), LED3/5: distortion output,
    // LED4: distortion coloration, LED6/8: bitcrusher output, LED7: crush clock.
    lights[LED1].setSmoothBrightness(clamp(inputPeak[0] * 0.2f, 0.f, 1.f), dt);
    lights[LED2].setSmoothBrightness(clamp(inputPeak[1] * 0.2f, 0.f, 1.f), dt);
    lights[LED3].setSmoothBrightness(clamp(distPeak[0] * 0.2f, 0.f, 1.f), dt);
    lights[LED4].setSmoothBrightness(clamp(clipAmount, 0.f, 1.f), dt);
    lights[LED5].setSmoothBrightness(clamp(distPeak[1] * 0.2f, 0.f, 1.f), dt);
    lights[LED6].setSmoothBrightness(clamp(crushPeak[0] * 0.2f, 0.f, 1.f), dt);
    lights[LED8].setSmoothBrightness(clamp(crushPeak[1] * 0.2f, 0.f, 1.f), dt);
    lights[LED7].setSmoothBrightness(crushClock, dt);
  }
};

struct _SOLEMNWidget : ModuleWidget {
  _SOLEMNWidget(_SOLEMN *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/SOLEMN.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan2PSWhite>(Vec(90, 166.9), module, _SOLEMN::KNOB_DIST));
    addParam(createParamCentered<Rogan1PWhite>(Vec(90, 108), module, _SOLEMN::KNOB_DIRT));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(90, 240.7), module, _SOLEMN::KNOB_CRUSH_RATE));
    addParam(createParamCentered<Rogan1PWhite>(Vec(90, 301.3), module, _SOLEMN::KNOB_CRUSH_BITS));
    addParam(createParamCentered<Rogan1PWhite>(Vec(29.7, 52.7), module, _SOLEMN::KNOB_IN1_GAIN));
    addParam(createParamCentered<Rogan1PWhite>(Vec(150.3, 52.7), module, _SOLEMN::KNOB_IN2_GAIN));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 108), module, _SOLEMN::IN_DIST1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 108), module, _SOLEMN::IN_DIST2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 218.4), module, _SOLEMN::IN_CRUSH1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 218.4), module, _SOLEMN::IN_CRUSH2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 273.7), module, _SOLEMN::CV_CRUSH_RATE));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 273.7), module, _SOLEMN::CV_CRUSH_BITS));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(29.7, 163.2), module, _SOLEMN::OUT_DIST1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150.3, 163.2), module, _SOLEMN::OUT_DIST2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(29.7, 328.9), module, _SOLEMN::OUT_CRUSH1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150.3, 328.9), module, _SOLEMN::OUT_CRUSH2));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(29.7, 78.3), module, _SOLEMN::LED1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(150.3, 78.3), module, _SOLEMN::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(29.7, 190.8), module, _SOLEMN::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(90, 203.8), module, _SOLEMN::LED4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(150.3, 190.8), module, _SOLEMN::LED5));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(29.7, 303.4), module, _SOLEMN::LED6));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(90, 333.9), module, _SOLEMN::LED7));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(150.3, 303.4), module, _SOLEMN::LED8));
  }
};

Model *model_SOLEMN = createModel<_SOLEMN, _SOLEMNWidget>("SOLEMN");
