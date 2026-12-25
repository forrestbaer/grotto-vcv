/*
 * Grotto SMOKE - three mono delays with three taps each.
 *
 * LP / HP / Q shape every tap. TAP TILT offsets filters between taps.
 * TIME SCALE moves all tap times. FEEDBACK A/B/C are per lane.
 */
#include "plugin.hpp"

namespace {

constexpr int LANE_COUNT = 3;
constexpr int TAP_COUNT = 3;
constexpr int MAX_SAMPLE_RATE = 192000;
constexpr float MAX_DELAY_SECONDS = 2.f;
constexpr int MAX_DELAY_SAMPLES = (int)(MAX_SAMPLE_RATE * MAX_DELAY_SECONDS) + 4;
constexpr float MIN_TAP_SECONDS = 0.005f;
constexpr float MAX_TAP_SECONDS = 1.f;
constexpr float TAP_TIME_OCTAVES = 7.643856f;
constexpr float MIN_LOWPASS_HZ = 80.f;
constexpr float MAX_LOWPASS_HZ = 12000.f;
constexpr float LOWPASS_OCTAVES = 8.228819f;
constexpr float MIN_HIGHPASS_HZ = 20.f;
constexpr float MAX_HIGHPASS_HZ = 8000.f;
constexpr float HIGHPASS_OCTAVES = 9.228819f;
constexpr float MIN_RESONANCE = 0.1f;
constexpr float MAX_RESONANCE = 1.6f;
constexpr float TILT_OCTAVES = 2.25f;
constexpr float MAX_FEEDBACK = 1.5f;
constexpr float CONTROL_SMOOTH_SECONDS = 0.005f;
constexpr float TIME_SMOOTH_SECONDS = 0.020f;
constexpr float TAP_GAIN[TAP_COUNT] = {0.5f, 0.3f, 0.2f};
constexpr float DEFAULT_TAP_SECONDS[TAP_COUNT] = {0.08f, 0.16f, 0.32f};

struct TapFilter {
  dsp::BiquadFilter highpass;
  dsp::BiquadFilter lowpass;
};

struct LaneState {
  std::vector<float> buffer;
  int writeIndex;
  float feedbackSignal;
  TapFilter filters[TAP_COUNT];

  LaneState() : buffer(MAX_DELAY_SAMPLES, 0.f), writeIndex(0), feedbackSignal(0.f) {}
};

inline float softClip(float x) {
  const float knee = 5.f;
  const float magnitude = std::fabs(x);
  if (magnitude <= knee)
    return x;
  const float y = 2.f * knee - knee * std::exp(-(magnitude - knee) / knee);
  return x < 0.f ? -y : y;
}

inline float readTap(const std::vector<float> &buffer, int writeIndex, float delaySamples) {
  const int size = (int)buffer.size();
  float position = (float)writeIndex - delaySamples;
  if (position < 0.f)
    position += (float)size;
  const int i0 = (int)position;
  const float fraction = position - (float)i0;
  const int i1 = i0 + 1 == size ? 0 : i0 + 1;
  return buffer[i0] + fraction * (buffer[i1] - buffer[i0]);
}

inline float tapTimeParam(float seconds) {
  return std::log(seconds / MIN_TAP_SECONDS) / std::log(MAX_TAP_SECONDS / MIN_TAP_SECONDS);
}

} // namespace

struct _SMOKE : Module {
  enum Params {
    LP_CUTOFF,
    HP_CUTOFF,
    RESONANCE,
    TAP_TILT,
    TIME_SCALE,
    FEEDBACK_A,
    FEEDBACK_B,
    FEEDBACK_C,
    TAP_A_1,
    TAP_A_2,
    TAP_A_3,
    TAP_B_1,
    TAP_B_2,
    TAP_B_3,
    TAP_C_1,
    TAP_C_2,
    TAP_C_3,
    PARAMS_LEN
  };
  enum Inputs {
    IN_A,
    IN_B,
    IN_C,
    LP_CV,
    HP_CV,
    RESONANCE_CV,
    TILT_CV,
    TIME_CV,
    FEEDBACK_A_CV,
    FEEDBACK_B_CV,
    FEEDBACK_C_CV,
    INPUTS_LEN
  };
  enum Outputs {
    OUT_A,
    OUT_B,
    OUT_C,
    OUTPUTS_LEN
  };
  enum Lights {
    OUT_A_LIGHT,
    OUT_B_LIGHT,
    OUT_C_LIGHT,
    LP_LIGHT,
    HP_LIGHT,
    RESONANCE_LIGHT,
    TILT_LIGHT,
    TIME_LIGHT,
    FEEDBACK_A_LIGHT,
    FEEDBACK_B_LIGHT,
    FEEDBACK_C_LIGHT,
    LIGHTS_LEN
  };

  LaneState lanes[LANE_COUNT];
  dsp::ExponentialFilter lpCutoffSmoother;
  dsp::ExponentialFilter hpCutoffSmoother;
  dsp::ExponentialFilter resonanceSmoother;
  dsp::ExponentialFilter tiltSmoother;
  dsp::ExponentialFilter timeScaleSmoother;
  dsp::ExponentialFilter feedbackSmoothers[LANE_COUNT];
  dsp::ExponentialFilter tapTimeSmoothers[LANE_COUNT][TAP_COUNT];
  bool snapSmoothers = true;

  _SMOKE() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    lpCutoffSmoother.setLambda(1.f / CONTROL_SMOOTH_SECONDS);
    hpCutoffSmoother.setLambda(1.f / CONTROL_SMOOTH_SECONDS);
    resonanceSmoother.setLambda(1.f / CONTROL_SMOOTH_SECONDS);
    tiltSmoother.setLambda(1.f / CONTROL_SMOOTH_SECONDS);
    timeScaleSmoother.setLambda(1.f / TIME_SMOOTH_SECONDS);
    for (int lane = 0; lane < LANE_COUNT; lane++) {
      feedbackSmoothers[lane].setLambda(1.f / CONTROL_SMOOTH_SECONDS);
      for (int tap = 0; tap < TAP_COUNT; tap++)
        tapTimeSmoothers[lane][tap].setLambda(1.f / TIME_SMOOTH_SECONDS);
    }

    configParam(LP_CUTOFF, 0.f, 1.f, 1.f, "Low-pass cutoff", " Hz", std::pow(2.f, LOWPASS_OCTAVES), MIN_LOWPASS_HZ);
    configParam(HP_CUTOFF, 0.f, 1.f, 0.f, "High-pass cutoff", " Hz", std::pow(2.f, HIGHPASS_OCTAVES), MIN_HIGHPASS_HZ);
    configParam(RESONANCE, 0.f, 1.f, 0.12f, "Filter resonance", " Q", 0.f, MAX_RESONANCE - MIN_RESONANCE, MIN_RESONANCE);
    configParam(TAP_TILT, -1.f, 1.f, 0.f, "Tap filter tilt", " oct", 0.f, TILT_OCTAVES);
    configParam(TIME_SCALE, -1.f, 1.f, 0.f, "Tap time scale", "x", 2.f, 1.f);
    configParam(FEEDBACK_A, 0.f, 1.f, 0.f, "A feedback", "", 0.f, MAX_FEEDBACK);
    configParam(FEEDBACK_B, 0.f, 1.f, 0.f, "B feedback", "", 0.f, MAX_FEEDBACK);
    configParam(FEEDBACK_C, 0.f, 1.f, 0.f, "C feedback", "", 0.f, MAX_FEEDBACK);

    const char *laneNames[LANE_COUNT] = {"A", "B", "C"};
    for (int lane = 0; lane < LANE_COUNT; lane++) {
      for (int tap = 0; tap < TAP_COUNT; tap++) {
        const float defaultValue = tapTimeParam(DEFAULT_TAP_SECONDS[tap]);
        configParam(TAP_A_1 + lane * TAP_COUNT + tap, 0.f, 1.f, defaultValue,
                    string::f("%s tap %d time", laneNames[lane], tap + 1));
      }
    }

    configInput(IN_A, "A input");
    configInput(IN_B, "B input");
    configInput(IN_C, "C input");
    configInput(LP_CV, "Low-pass cutoff CV, +/-5V adds to knob");
    configInput(HP_CV, "High-pass cutoff CV, +/-5V adds to knob");
    configInput(RESONANCE_CV, "Resonance CV, +/-5V adds to knob");
    configInput(TILT_CV, "Tap filter tilt CV, +/-5V adds to knob");
    configInput(TIME_CV, "Tap time scale CV, +/-5V adds to knob");
    configInput(FEEDBACK_A_CV, "A feedback CV, +/-5V adds to slider");
    configInput(FEEDBACK_B_CV, "B feedback CV, +/-5V adds to slider");
    configInput(FEEDBACK_C_CV, "C feedback CV, +/-5V adds to slider");

    configOutput(OUT_A, "A output");
    configOutput(OUT_B, "B output");
    configOutput(OUT_C, "C output");

    configLight(OUT_A_LIGHT, "A output");
    configLight(OUT_B_LIGHT, "B output");
    configLight(OUT_C_LIGHT, "C output");
    configLight(LP_LIGHT, "Low-pass cutoff");
    configLight(HP_LIGHT, "High-pass cutoff");
    configLight(RESONANCE_LIGHT, "Filter resonance");
    configLight(TILT_LIGHT, "Tap filter tilt");
    configLight(TIME_LIGHT, "Tap time scale");
    configLight(FEEDBACK_A_LIGHT, "A feedback");
    configLight(FEEDBACK_B_LIGHT, "B feedback");
    configLight(FEEDBACK_C_LIGHT, "C feedback");
  }

  void onReset() override {
    for (int lane = 0; lane < LANE_COUNT; lane++) {
      LaneState &state = lanes[lane];
      std::fill(state.buffer.begin(), state.buffer.end(), 0.f);
      state.writeIndex = 0;
      state.feedbackSignal = 0.f;
      for (int tap = 0; tap < TAP_COUNT; tap++) {
        state.filters[tap].highpass.reset();
        state.filters[tap].lowpass.reset();
      }
    }
    snapSmoothers = true;
  }

  void onRandomize(const RandomizeEvent &e) override {
    for (int param = TAP_A_1; param <= TAP_C_3; param++)
      params[param].setValue(random::uniform());
  }

  void process(const ProcessArgs &args) override {
    const float sampleRate = args.sampleRate;
    const float maxCutoff = std::min(MAX_LOWPASS_HZ, 0.45f * sampleRate);

    if (snapSmoothers) {
      lpCutoffSmoother.out = params[LP_CUTOFF].getValue();
      hpCutoffSmoother.out = params[HP_CUTOFF].getValue();
      resonanceSmoother.out = params[RESONANCE].getValue();
      tiltSmoother.out = params[TAP_TILT].getValue();
      timeScaleSmoother.out = params[TIME_SCALE].getValue();
      for (int lane = 0; lane < LANE_COUNT; lane++) {
        feedbackSmoothers[lane].out = params[FEEDBACK_A + lane].getValue();
        for (int tap = 0; tap < TAP_COUNT; tap++)
          tapTimeSmoothers[lane][tap].out = params[TAP_A_1 + lane * TAP_COUNT + tap].getValue();
      }
      snapSmoothers = false;
    }

    const float lpKnob = lpCutoffSmoother.process(args.sampleTime, params[LP_CUTOFF].getValue());
    const float hpKnob = hpCutoffSmoother.process(args.sampleTime, params[HP_CUTOFF].getValue());
    const float resonanceKnob = resonanceSmoother.process(args.sampleTime, params[RESONANCE].getValue());
    const float tiltKnob = tiltSmoother.process(args.sampleTime, params[TAP_TILT].getValue());
    const float timeScaleKnob = timeScaleSmoother.process(args.sampleTime, params[TIME_SCALE].getValue());

    const float lpPosition = clamp(lpKnob + inputs[LP_CV].getVoltage() * 0.2f, 0.f, 1.f);
    const float hpPosition = clamp(hpKnob + inputs[HP_CV].getVoltage() * 0.2f, 0.f, 1.f);
    const float resonancePosition = clamp(resonanceKnob + inputs[RESONANCE_CV].getVoltage() * 0.2f, 0.f, 1.f);
    const float tilt = clamp(tiltKnob + inputs[TILT_CV].getVoltage() * 0.2f, -1.f, 1.f);
    const float timePosition = clamp(timeScaleKnob + inputs[TIME_CV].getVoltage() * 0.2f, -1.f, 1.f);

    const float lpBase = MIN_LOWPASS_HZ * dsp::exp2_taylor5(lpPosition * LOWPASS_OCTAVES);
    const float hpBase = MIN_HIGHPASS_HZ * dsp::exp2_taylor5(hpPosition * HIGHPASS_OCTAVES);
    const float resonance = MIN_RESONANCE + (MAX_RESONANCE - MIN_RESONANCE) * resonancePosition;
    const float timeScale = dsp::exp2_taylor5(timePosition);

    for (int lane = 0; lane < LANE_COUNT; lane++) {
      LaneState &state = lanes[lane];

      const float feedbackKnob = feedbackSmoothers[lane].process(args.sampleTime, params[FEEDBACK_A + lane].getValue());
      const float feedback = clamp(feedbackKnob + inputs[FEEDBACK_A_CV + lane].getVoltage() * 0.2f, 0.f, 1.f);
      const float feedbackGain = MAX_FEEDBACK * feedback;
      const float input = inputs[IN_A + lane].getVoltage();

      const int writeIndex = state.writeIndex;
      state.buffer[writeIndex] = input + state.feedbackSignal;

      float output = 0.f;
      for (int tap = 0; tap < TAP_COUNT; tap++) {
        const float timeKnobForTap = tapTimeSmoothers[lane][tap].process(args.sampleTime, params[TAP_A_1 + lane * TAP_COUNT + tap].getValue());
        const float tapSeconds = MIN_TAP_SECONDS * dsp::exp2_taylor5(timeKnobForTap * TAP_TIME_OCTAVES);
        float delaySamples = clamp(tapSeconds * timeScale, MIN_TAP_SECONDS * 0.5f, MAX_DELAY_SECONDS) * sampleRate;
        delaySamples = clamp(delaySamples, 1.f, (float)state.buffer.size() - 2.f);

        const float sample = readTap(state.buffer, writeIndex, delaySamples);
        const float octaveShift = tilt * TILT_OCTAVES * (float)(tap - 1);
        const float filterShift = dsp::exp2_taylor5(octaveShift);
        const float lowpassCutoff = clamp(lpBase * filterShift, MIN_LOWPASS_HZ, maxCutoff);
        const float highpassCutoff = clamp(hpBase * filterShift, MIN_HIGHPASS_HZ, std::min(MAX_HIGHPASS_HZ, lowpassCutoff));

        TapFilter &filter = state.filters[tap];
        filter.highpass.setParameters(dsp::BiquadFilter::HIGHPASS, highpassCutoff / sampleRate, resonance, 1.f);
        const float highpassed = filter.highpass.process(sample);
        filter.lowpass.setParameters(dsp::BiquadFilter::LOWPASS, lowpassCutoff / sampleRate, resonance, 1.f);
        output += filter.lowpass.process(highpassed) * TAP_GAIN[tap];
      }

      state.writeIndex = writeIndex + 1 == (int)state.buffer.size() ? 0 : writeIndex + 1;
      state.feedbackSignal = softClip(output * feedbackGain);

      outputs[OUT_A + lane].setVoltage(clamp(output, -10.f, 10.f));
      lights[OUT_A_LIGHT + lane].setSmoothBrightness(clamp(std::fabs(output) / 10.f, 0.f, 1.f), args.sampleTime);
      lights[FEEDBACK_A_LIGHT + lane].setSmoothBrightness(feedback, args.sampleTime);
    }

    lights[LP_LIGHT].setSmoothBrightness(lpPosition, args.sampleTime);
    lights[HP_LIGHT].setSmoothBrightness(hpPosition, args.sampleTime);
    lights[RESONANCE_LIGHT].setSmoothBrightness(resonancePosition, args.sampleTime);
    lights[TILT_LIGHT].setSmoothBrightness((tilt + 1.f) * 0.5f, args.sampleTime);
    lights[TIME_LIGHT].setSmoothBrightness((timePosition + 1.f) * 0.5f, args.sampleTime);
  }
};

struct _SMOKEWidget : ModuleWidget {
  _SMOKEWidget(_SMOKE *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/SMOKE.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 45.9), module, _SMOKE::LP_CUTOFF));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 112), module, _SMOKE::HP_CUTOFF));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 178.2), module, _SMOKE::RESONANCE));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 244.3), module, _SMOKE::TAP_TILT));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 310.4), module, _SMOKE::TIME_SCALE));
    addParam(createLightParam<VCVLightSlider<WhiteLight>>(Vec(11, 81.8), module, _SMOKE::FEEDBACK_A, _SMOKE::FEEDBACK_A_LIGHT));
    addParam(createLightParam<VCVLightSlider<WhiteLight>>(Vec(43.2, 81.8), module, _SMOKE::FEEDBACK_B, _SMOKE::FEEDBACK_B_LIGHT));
    addParam(createLightParam<VCVLightSlider<WhiteLight>>(Vec(75.3, 81.8), module, _SMOKE::FEEDBACK_C, _SMOKE::FEEDBACK_C_LIGHT));

    addParam(createParamCentered<Trimpot>(Vec(21.2, 243.4), module, _SMOKE::TAP_A_3));
    addParam(createParamCentered<Trimpot>(Vec(21.2, 276.9), module, _SMOKE::TAP_A_2));
    addParam(createParamCentered<Trimpot>(Vec(21.2, 310.4), module, _SMOKE::TAP_A_1));

    addParam(createParamCentered<Trimpot>(Vec(53.2, 243.4), module, _SMOKE::TAP_B_3));
    addParam(createParamCentered<Trimpot>(Vec(53.2, 276.9), module, _SMOKE::TAP_B_2));
    addParam(createParamCentered<Trimpot>(Vec(53.2, 310.4), module, _SMOKE::TAP_B_1));

    addParam(createParamCentered<Trimpot>(Vec(85.2, 243.4), module, _SMOKE::TAP_C_3));
    addParam(createParamCentered<Trimpot>(Vec(85.2, 276.9), module, _SMOKE::TAP_C_2));
    addParam(createParamCentered<Trimpot>(Vec(85.2, 310.4), module, _SMOKE::TAP_C_1));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(21.2, 344), module, _SMOKE::IN_A));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(53.2, 344), module, _SMOKE::IN_B));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.2, 344), module, _SMOKE::IN_C));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 79.4), module, _SMOKE::LP_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 145.6), module, _SMOKE::HP_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 211.7), module, _SMOKE::RESONANCE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 277.8), module, _SMOKE::TILT_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 344), module, _SMOKE::TIME_CV));

    addInput(createInputCentered<ThemedPJ301MPort>(Vec(21, 55.9), module, _SMOKE::FEEDBACK_A_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(53.2, 55.9), module, _SMOKE::FEEDBACK_B_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.3, 55.9), module, _SMOKE::FEEDBACK_C_CV));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(21.2, 203.2), module, _SMOKE::OUT_A));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(53.2, 203.2), module, _SMOKE::OUT_B));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(85.2, 203.2), module, _SMOKE::OUT_C));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(21.2, 176.5), module, _SMOKE::OUT_A_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(53.2, 176.5), module, _SMOKE::OUT_B_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(85.2, 176.5), module, _SMOKE::OUT_C_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 79.4), module, _SMOKE::LP_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 145.6), module, _SMOKE::HP_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 211.7), module, _SMOKE::RESONANCE_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 277.8), module, _SMOKE::TILT_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 344), module, _SMOKE::TIME_LIGHT));
  }
};

Model *model_SMOKE = createModel<_SMOKE, _SMOKEWidget>("SMOKE");
