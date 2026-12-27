/*
 * Grotto SOLEMN - distortion/grit + bitcrusher/sample-rate reducer.
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

constexpr int SOLEMN_LANES = 2;
constexpr int SOLEMN_LPF_SECTIONS = 2; // two biquads: 4-pole, 24 dB/octave

constexpr float SOLEMN_CONTROL_TIME = 0.005f; // parameter/CV smoothing, seconds
constexpr float SOLEMN_DC_CUTOFF = 10.f;      // distortion DC blocker, Hz

constexpr float SOLEMN_SOFT_KNEE = 5.f; // output soft limiter starts here, volts
constexpr float SOLEMN_CV_SCALE = 0.1f; // 10 V spans a normalized control range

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

inline float solemnSmooth(float current, float target, float coeff) {
  float next = current + (target - current) * coeff;
  // Once the step falls below float precision, land exactly on the target.
  return next == current ? target : next;
}

} // namespace

struct _SOLEMN : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    DIST_AMOUNT,
    DIRT_AMOUNT,
    CRUSH_RATE,
    CRUSH_BITS,
    DIST1_GAIN,
    DIST2_GAIN,
    PARAMS_LEN
  };
  enum Inputs {
    DIST1_INPUT,
    DIST2_INPUT,
    CRUSH1_INPUT,
    CRUSH2_INPUT,
    CRUSH_RATE_CV,
    CRUSH_BITS_CV,
    INPUTS_LEN
  };
  enum Outputs {
    DIST1_OUTPUT,
    DIST2_OUTPUT,
    CRUSH1_OUTPUT,
    CRUSH2_OUTPUT,
    OUTPUTS_LEN
  };
  enum Lights {
    DIST1_INPUT_LIGHT,
    DIST1_INPUT_RED_LIGHT,
    DIST2_INPUT_LIGHT,
    DIST2_INPUT_RED_LIGHT,
    DIST1_OUTPUT_LIGHT,
    DIST1_OUTPUT_RED_LIGHT,
    DIST_CLIP_LIGHT,
    DIST2_OUTPUT_LIGHT,
    DIST2_OUTPUT_RED_LIGHT,
    CRUSH1_OUTPUT_LIGHT,
    CRUSH1_OUTPUT_RED_LIGHT,
    CRUSH_CLOCK_LIGHT,
    CRUSH2_OUTPUT_LIGHT,
    CRUSH2_OUTPUT_RED_LIGHT,
    LIGHTS_LEN
  };

  // Lane-indexed views of the per-lane controls and matching status lights.
  static const int DIST_GAIN_PARAM[SOLEMN_LANES];
  static const int DIST_INPUT[SOLEMN_LANES];
  static const int DIST_OUTPUT[SOLEMN_LANES];
  static const int CRUSH_INPUT[SOLEMN_LANES];
  static const int CRUSH_OUTPUT[SOLEMN_LANES];
  static const int DIST_INPUT_LIGHT[SOLEMN_LANES];
  static const int DIST_OUTPUT_LIGHT[SOLEMN_LANES];
  static const int CRUSH_OUTPUT_LIGHT[SOLEMN_LANES];

  SolemnDistChannel distState[SOLEMN_LANES][PORT_MAX_CHANNELS];
  SolemnCrushChannel crushState[SOLEMN_LANES][PORT_MAX_CHANNELS];
  float distOut[SOLEMN_LANES][PORT_MAX_CHANNELS] = {};

  int prevDistChannels[SOLEMN_LANES] = {};
  int prevCrushChannels[SOLEMN_LANES] = {};

  float gainSmooth[SOLEMN_LANES] = {};
  float distSmooth = 0.f;
  float dirtSmooth = 0.f;
  float sampleRate = 0.f;

  _SOLEMN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(DIST_AMOUNT, 0.f, 1.f, 0.3f, "Distortion/clip");
    configParam(DIRT_AMOUNT, 0.f, 1.f, 0.15f, "Dirt/grit/nonlinearities");
    configParam(CRUSH_RATE, 0.f, 1.f, 0.25f, "Bitcrusher rate reduction");
    configParam(CRUSH_BITS, 0.f, 1.f, 0.4f, "Bitcrusher bit reduction");
    // 0-1 knob position, scaled to 0-10x in process().
    configParam(DIST1_GAIN, 0.f, 1.f, 0.1f, "Distortion 1 gain (0-10x)");
    configParam(DIST2_GAIN, 0.f, 1.f, 0.1f, "Distortion 2 gain (0-10x)");

    configInput(DIST1_INPUT, "Audio in 1");
    configInput(DIST2_INPUT, "Audio in 2");
    configInput(CRUSH1_INPUT, "Bitcrusher input 1 (normalled from distortion 1)");
    configInput(CRUSH2_INPUT, "Bitcrusher input 2 (normalled from distortion 2)");
    configInput(CRUSH_RATE_CV, "Bitcrusher rate CV (0-10 V adds full range)");
    configInput(CRUSH_BITS_CV, "Bitcrusher bit-depth CV (0-10 V adds full range)");

    configOutput(DIST1_OUTPUT, "Distortion 1");
    configOutput(DIST2_OUTPUT, "Distortion 2");
    configOutput(CRUSH1_OUTPUT, "Bitcrusher 1");
    configOutput(CRUSH2_OUTPUT, "Bitcrusher 2");

    configLight(DIST1_INPUT_LIGHT, "Distortion input level 1");
    configLight(DIST2_INPUT_LIGHT, "Distortion input level 2");
    configLight(DIST1_OUTPUT_LIGHT, "Distortion output level 1");
    configLight(DIST_CLIP_LIGHT, "Distortion clip amount");
    configLight(DIST2_OUTPUT_LIGHT, "Distortion output level 2");
    configLight(CRUSH1_OUTPUT_LIGHT, "Bitcrusher output level 1");
    configLight(CRUSH_CLOCK_LIGHT, "Bitcrusher sample clock");
    configLight(CRUSH2_OUTPUT_LIGHT, "Bitcrusher output level 2");

    resetState();
  }

  void resetState() {
    distSmooth = params[DIST_AMOUNT].getValue();
    dirtSmooth = params[DIRT_AMOUNT].getValue();
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      gainSmooth[lane] = params[DIST_GAIN_PARAM[lane]].getValue();
      prevDistChannels[lane] = 0;
      prevCrushChannels[lane] = 0;
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        distState[lane][c] = SolemnDistChannel();
        crushState[lane][c] = SolemnCrushChannel();
        crushState[lane][c].rateAmount = params[CRUSH_RATE].getValue();
        crushState[lane][c].bitAmount = params[CRUSH_BITS].getValue();
        crushState[lane][c].holdPhase = 1.f; // capture the first sample immediately
        distOut[lane][c] = 0.f;
      }
    }
    if (sampleRate > 0.f)
      updateLowpass(sampleRate);
  }

  void updateLowpass(float rate) {
    const float cutoff = std::min(SOLEMN_LPF_CUTOFF, 0.45f * rate);
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        for (int s = 0; s < SOLEMN_LPF_SECTIONS; s++) {
          dsp::BiquadFilter &filter = crushState[lane][c].lowpass[s];
          filter.setParameters(dsp::BiquadFilter::LOWPASS, cutoff / rate, SOLEMN_LPF_Q[s], 1.f);
          filter.reset();
        }
      }
    }
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    resetState();
  }

  void onSampleRateChange(const SampleRateChangeEvent &e) override {
    Module::onSampleRateChange(e);
    sampleRate = e.sampleRate;
    updateLowpass(sampleRate);
  }

  void process(const ProcessArgs &args) override {
    const float dt = args.sampleTime;
    const float sr = args.sampleRate;
    const float controlCoeff = 1.f - std::exp(-dt / SOLEMN_CONTROL_TIME);
    const float dcCoeff = std::exp(-grotto::TWO_PI * SOLEMN_DC_CUTOFF * dt);

    // Shared distortion controls, smoothed at audio rate to avoid zipper noise.
    distSmooth = solemnSmooth(distSmooth, params[DIST_AMOUNT].getValue(), controlCoeff);
    dirtSmooth = solemnSmooth(dirtSmooth, params[DIRT_AMOUNT].getValue(), controlCoeff);

    const float dist = clamp(distSmooth, 0.f, 1.f);
    const float dirt = clamp(dirtSmooth, 0.f, 1.f);
    const float drive = 1.f + 39.f * dist * dist; // 1x at clean, 40x at full clip
    const float bias = 0.6f * dirt;
    const float biasTanh = std::tanh(bias);
    const float deadzone = 0.15f * dirt;
    const float quantLevels = dsp::exp2_taylor5(16.f - 12.f * dirt);
    // Quantization step range for the bitcrusher's 16-to-2-bit control.
    const float minBitStep = 10.f / dsp::exp2_taylor5(SOLEMN_MAX_BITS);
    const float maxBitStep = 10.f / dsp::exp2_taylor5(SOLEMN_MIN_BITS);

    float inputPeak[SOLEMN_LANES] = {};
    float distPeak[SOLEMN_LANES] = {};
    float crushPeak[SOLEMN_LANES] = {};
    float crushClock = 0.f;
    float clipAmount = 0.f;

    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      const int inIdx = DIST_INPUT[lane];
      const int outIdx = DIST_OUTPUT[lane];
      const bool connected = inputs[inIdx].isConnected();

      gainSmooth[lane] = solemnSmooth(gainSmooth[lane], params[DIST_GAIN_PARAM[lane]].getValue(), controlCoeff);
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
        if (std::fabs(x) > std::fabs(inputPeak[lane]))
          inputPeak[lane] = x;

        // CLIP: tanh drive in a normalized (+/-1 = +/-5 V) domain, then mix dry.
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

        const float out = grotto::softClip(dcOut, SOLEMN_SOFT_KNEE);
        outputs[outIdx].setVoltage(out, c);
        distOut[lane][c] = out;

        if (std::fabs(out) > std::fabs(distPeak[lane]))
          distPeak[lane] = out;
        clipAmount = std::max(clipAmount, clamp(std::fabs(out - x) * 0.2f, 0.f, 1.f));
      }
      outputs[outIdx].setChannels(channels);
    }

    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      const int inIdx = CRUSH_INPUT[lane];
      const int outIdx = CRUSH_OUTPUT[lane];
      const bool connected = inputs[inIdx].isConnected();

      // Unpatched bitcrusher inputs are normalled from the distortion outputs.
      int channels = connected ? inputs[inIdx].getChannels() : inputs[DIST_INPUT[lane]].getChannels();
      channels = clamp(channels, 1, PORT_MAX_CHANNELS);

      for (int c = std::max(1, prevCrushChannels[lane]); c < channels; c++)
        crushState[lane][c] = crushState[lane][0];
      prevCrushChannels[lane] = channels;

      for (int c = 0; c < channels; c++) {
        const float cvRate = inputs[CRUSH_RATE_CV].getPolyVoltage(c);
        const float cvBits = inputs[CRUSH_BITS_CV].getPolyVoltage(c);
        const float rateTarget = clamp(params[CRUSH_RATE].getValue() + cvRate * SOLEMN_CV_SCALE, 0.f, 1.f);
        const float bitTarget = clamp(params[CRUSH_BITS].getValue() + cvBits * SOLEMN_CV_SCALE, 0.f, 1.f);

        SolemnCrushChannel &cs = crushState[lane][c];
        cs.rateAmount = solemnSmooth(cs.rateAmount, rateTarget, controlCoeff);
        cs.bitAmount = solemnSmooth(cs.bitAmount, bitTarget, controlCoeff);

        const float in = connected ? inputs[inIdx].getPolyVoltage(c) : distOut[lane][c];

        // Sample-and-hold clock. At rateAmount = 0 it runs at the host rate.
        const float heldRate = grotto::expRange(sr, -SOLEMN_RATE_DROP_OCTAVES, cs.rateAmount);
        cs.holdPhase += heldRate * dt;
        if (cs.holdPhase >= 1.f) {
          cs.holdPhase -= 1.f;
          cs.held = in;
          crushClock = 1.f;
        }

        // Quantize the held sample. A +/-5 V signal spans the 16-bit range.
        // A linear-in-bits map spends most of the knob in the practically
        // clean 16-10 bit range, so the step grows with amount squared:
        // 25% is about 6 bits, 50% about 4 bits, 75% about 2.8 bits.
        const float step = minBitStep + (maxBitStep - minBitStep) * cs.bitAmount * cs.bitAmount;
        float out = std::round(cs.held / step) * step;

        // Fixed 4-pole Butterworth low-pass at 8 kHz, just before the output.
        for (int s = 0; s < SOLEMN_LPF_SECTIONS; s++)
          out = cs.lowpass[s].process(out);

        outputs[outIdx].setVoltage(out, c);
        if (std::fabs(out) > std::fabs(crushPeak[lane]))
          crushPeak[lane] = out;
      }
      outputs[outIdx].setChannels(channels);
    }

    // Per-lane lights show distortion input (post-gain), distortion output,
    // and bitcrusher output. The clip and clock lights are shared.
    for (int lane = 0; lane < SOLEMN_LANES; lane++) {
      grotto::setSignedLight(this, DIST_INPUT_LIGHT[lane], inputPeak[lane] * 0.2f, dt);
      grotto::setSignedLight(this, DIST_OUTPUT_LIGHT[lane], distPeak[lane] * 0.2f, dt);
      grotto::setSignedLight(this, CRUSH_OUTPUT_LIGHT[lane], crushPeak[lane] * 0.2f, dt);
    }
    lights[DIST_CLIP_LIGHT].setSmoothBrightness(clamp(clipAmount, 0.f, 1.f), dt);
    lights[CRUSH_CLOCK_LIGHT].setSmoothBrightness(crushClock, dt);
  }
};

const int _SOLEMN::DIST_GAIN_PARAM[SOLEMN_LANES] = {
    _SOLEMN::DIST1_GAIN, _SOLEMN::DIST2_GAIN};
const int _SOLEMN::DIST_INPUT[SOLEMN_LANES] = {
    _SOLEMN::DIST1_INPUT, _SOLEMN::DIST2_INPUT};
const int _SOLEMN::DIST_OUTPUT[SOLEMN_LANES] = {
    _SOLEMN::DIST1_OUTPUT, _SOLEMN::DIST2_OUTPUT};
const int _SOLEMN::CRUSH_INPUT[SOLEMN_LANES] = {
    _SOLEMN::CRUSH1_INPUT, _SOLEMN::CRUSH2_INPUT};
const int _SOLEMN::CRUSH_OUTPUT[SOLEMN_LANES] = {
    _SOLEMN::CRUSH1_OUTPUT, _SOLEMN::CRUSH2_OUTPUT};
const int _SOLEMN::DIST_INPUT_LIGHT[SOLEMN_LANES] = {
    _SOLEMN::DIST1_INPUT_LIGHT, _SOLEMN::DIST2_INPUT_LIGHT};
const int _SOLEMN::DIST_OUTPUT_LIGHT[SOLEMN_LANES] = {
    _SOLEMN::DIST1_OUTPUT_LIGHT, _SOLEMN::DIST2_OUTPUT_LIGHT};
const int _SOLEMN::CRUSH_OUTPUT_LIGHT[SOLEMN_LANES] = {
    _SOLEMN::CRUSH1_OUTPUT_LIGHT, _SOLEMN::CRUSH2_OUTPUT_LIGHT};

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
    addParam(createParamCentered<Rogan2PSWhite>(Vec(90, 166.9), module, _SOLEMN::DIST_AMOUNT));
    addParam(createParamCentered<Rogan1PWhite>(Vec(90, 108), module, _SOLEMN::DIRT_AMOUNT));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(90, 240.7), module, _SOLEMN::CRUSH_RATE));
    addParam(createParamCentered<Rogan1PWhite>(Vec(90, 301.3), module, _SOLEMN::CRUSH_BITS));
    addParam(createParamCentered<Rogan1PWhite>(Vec(29.7, 52.7), module, _SOLEMN::DIST1_GAIN));
    addParam(createParamCentered<Rogan1PWhite>(Vec(150.3, 52.7), module, _SOLEMN::DIST2_GAIN));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 108), module, _SOLEMN::DIST1_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 108), module, _SOLEMN::DIST2_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 218.4), module, _SOLEMN::CRUSH1_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 218.4), module, _SOLEMN::CRUSH2_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 273.7), module, _SOLEMN::CRUSH_RATE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 273.7), module, _SOLEMN::CRUSH_BITS_CV));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(29.7, 163.2), module, _SOLEMN::DIST1_OUTPUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150.3, 163.2), module, _SOLEMN::DIST2_OUTPUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(29.7, 328.9), module, _SOLEMN::CRUSH1_OUTPUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150.3, 328.9), module, _SOLEMN::CRUSH2_OUTPUT));

    /* LEDS */
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(29.7, 78.3), module, _SOLEMN::DIST1_INPUT_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(150.3, 78.3), module, _SOLEMN::DIST2_INPUT_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(29.7, 190.8), module, _SOLEMN::DIST1_OUTPUT_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(90, 203.8), module, _SOLEMN::DIST_CLIP_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(150.3, 190.8), module, _SOLEMN::DIST2_OUTPUT_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(29.7, 303.4), module, _SOLEMN::CRUSH1_OUTPUT_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(90, 333.9), module, _SOLEMN::CRUSH_CLOCK_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(150.3, 303.4), module, _SOLEMN::CRUSH2_OUTPUT_LIGHT));
  }
};

Model *model_SOLEMN = createModel<_SOLEMN, _SOLEMNWidget>("SOLEMN");
