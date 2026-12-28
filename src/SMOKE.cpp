/*
 * Grotto SMOKE - three mono delays with three taps each.
 *
 * CENTER / WIDTH / Q shape every tap as a band-pass band. TAP TILT shifts the
 * center frequency between taps. TIME SCALE moves all tap times, or multiplies
 * the tap tempo. FEEDBACK A/B/C are per lane and loop-gain compensated.
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

constexpr int SMOKE_LANE_COUNT = 3;
constexpr int SMOKE_TAP_COUNT = 3;
constexpr int SMOKE_MAX_SAMPLE_RATE = 192000;
constexpr float SMOKE_MAX_DELAY_SECONDS = 2.f;
constexpr int SMOKE_MAX_DELAY_SAMPLES = (int)(SMOKE_MAX_SAMPLE_RATE * SMOKE_MAX_DELAY_SECONDS) + 4;
constexpr float SMOKE_MIN_TAP_SECONDS = 0.05f;
constexpr float SMOKE_MAX_TAP_SECONDS = 1.f;
const grotto::ExponentialRange SMOKE_TAP_TIME_RANGE(SMOKE_MIN_TAP_SECONDS, SMOKE_MAX_TAP_SECONDS);
constexpr float SMOKE_MIN_FILTER_HZ = 80.f;
constexpr float SMOKE_MAX_FILTER_HZ = 8000.f;
const grotto::ExponentialRange SMOKE_CENTER_RANGE(SMOKE_MIN_FILTER_HZ, SMOKE_MAX_FILTER_HZ);
constexpr float SMOKE_MIN_WIDTH_OCTAVES = 0.f;
constexpr float SMOKE_MAX_WIDTH_OCTAVES = 10.f;
constexpr float SMOKE_MIN_RESONANCE = 0.01f;
constexpr float SMOKE_MAX_RESONANCE = 0.8f;
constexpr float SMOKE_TILT_OCTAVES = 2.25f;
// The band-pass cascade plus the three-tap sum can amplify the feedback
// signal well past unity, which turns a high feedback setting into resonant
// self-oscillation. Scale the feedback send by that loop gain so the feedback
// knob sets the decay of the delay instead of how hard the loop rings.
constexpr float SMOKE_MAX_LOOP_GAIN = 1.6f;
// The band gain below is measured at the centre of the band; the true peak can
// sit slightly above it when the cutoffs are clamped. Stay clear of unity.
constexpr float SMOKE_LOOP_GAIN_HEADROOM = 1.25f;
constexpr float SMOKE_CONTROL_SMOOTH_SECONDS = 0.005f;
constexpr float SMOKE_TIME_SMOOTH_SECONDS = 0.020f;
// 5 V sweeps a normalized knob/CV control from one end to the other.
constexpr float SMOKE_CV_SCALE = 0.2f;
// The high-pass/low-pass cascade loses level at low resonance. Keep a little
// makeup gain in the tap sum so feedback still engages without high Q.
constexpr float SMOKE_TAP_GAIN[SMOKE_TAP_COUNT] = {0.9f, 0.6f, 0.3f};
constexpr float SMOKE_DEFAULT_TAP_SECONDS[SMOKE_TAP_COUNT] = {0.08f, 0.16f, 0.32f};
// With tap tempo active a tap time knob is read as a ratio to this reference:
// the default tap positions are 1/4x, 1/2x and 1x the tapped tempo.
constexpr float SMOKE_TAP_TEMPO_REFERENCE_SECONDS = SMOKE_DEFAULT_TAP_SECONDS[SMOKE_TAP_COUNT - 1];

struct SmokeTapFilter {
  dsp::BiquadFilter highpass;
  dsp::BiquadFilter lowpass;
};

struct SmokeLaneState {
  std::vector<float> buffer;
  int writeIndex;
  float feedbackSignal;
  SmokeTapFilter filters[SMOKE_TAP_COUNT];

  SmokeLaneState() : buffer(SMOKE_MAX_DELAY_SAMPLES, 0.f), writeIndex(0), feedbackSignal(0.f) {}
};

// Read a fractional delay from the circular buffer with linear interpolation.
inline float smokeReadTap(const std::vector<float> &buffer, int writeIndex, float delaySamples) {
  const int size = (int)buffer.size();
  float position = (float)writeIndex - delaySamples;
  if (position < 0.f)
    position += (float)size;
  const int index0 = (int)position;
  const float fraction = position - (float)index0;
  const int index1 = index0 + 1 == size ? 0 : index0 + 1;
  return buffer[index0] + fraction * (buffer[index1] - buffer[index0]);
}

// Magnitude of the high-pass/low-pass pair at the centre of the band it
// forms. The two cutoffs are the same distance apart in octaves here, so the
// ratio r is both centre/cutoff for the high-pass and cutoff/centre for the
// low-pass.
inline float smokeBandPassGain(float highpassCutoff, float lowpassCutoff, float resonance) {
  const float r = std::sqrt(lowpassCutoff / highpassCutoff);
  const float r2 = r * r;
  const float damping = (r / resonance) * (r / resonance);
  const float highpass = r2 / std::sqrt((1.f - r2) * (1.f - r2) + damping);
  const float lowpass = r2 / std::sqrt((r2 - 1.f) * (r2 - 1.f) + damping);
  return highpass * lowpass;
}

} // namespace

struct _SMOKE : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    CENTER_FREQUENCY,
    WIDTH,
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
    CENTER_CV,
    WIDTH_CV,
    RESONANCE_CV,
    TILT_CV,
    TAP_TEMPO_INPUT,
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
    OUT_A_RED_LIGHT,
    OUT_B_LIGHT,
    OUT_B_RED_LIGHT,
    OUT_C_LIGHT,
    OUT_C_RED_LIGHT,
    CENTER_LIGHT,
    WIDTH_LIGHT,
    RESONANCE_LIGHT,
    TILT_LIGHT,
    TILT_RED_LIGHT,
    TIME_LIGHT,
    TIME_RED_LIGHT,
    FEEDBACK_A_LIGHT,
    FEEDBACK_B_LIGHT,
    FEEDBACK_C_LIGHT,
    LIGHTS_LEN
  };

  // Lane-indexed views of the per-lane controls. Tap times are [lane][tap].
  static const int LANE_INPUT[SMOKE_LANE_COUNT];
  static const int LANE_OUTPUT[SMOKE_LANE_COUNT];
  static const int LANE_OUTPUT_LIGHT[SMOKE_LANE_COUNT];
  static const int LANE_FEEDBACK_PARAM[SMOKE_LANE_COUNT];
  static const int LANE_FEEDBACK_CV[SMOKE_LANE_COUNT];
  static const int LANE_FEEDBACK_LIGHT[SMOKE_LANE_COUNT];
  static const int TAP_TIME_PARAM[SMOKE_LANE_COUNT][SMOKE_TAP_COUNT];

  SmokeLaneState lanes[SMOKE_LANE_COUNT];
  dsp::ExponentialFilter centerSmoother;
  dsp::ExponentialFilter widthSmoother;
  dsp::ExponentialFilter resonanceSmoother;
  dsp::ExponentialFilter tiltSmoother;
  dsp::ExponentialFilter timeScaleSmoother;
  dsp::ExponentialFilter feedbackSmoothers[SMOKE_LANE_COUNT];
  dsp::ExponentialFilter tapTimeSmoothers[SMOKE_LANE_COUNT][SMOKE_TAP_COUNT];
  grotto::TapTempo tapTempo;
  bool snapSmoothers = true;

  _SMOKE() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    centerSmoother.setLambda(1.f / SMOKE_CONTROL_SMOOTH_SECONDS);
    widthSmoother.setLambda(1.f / SMOKE_CONTROL_SMOOTH_SECONDS);
    resonanceSmoother.setLambda(1.f / SMOKE_CONTROL_SMOOTH_SECONDS);
    tiltSmoother.setLambda(1.f / SMOKE_CONTROL_SMOOTH_SECONDS);
    timeScaleSmoother.setLambda(1.f / SMOKE_TIME_SMOOTH_SECONDS);
    for (int lane = 0; lane < SMOKE_LANE_COUNT; lane++) {
      feedbackSmoothers[lane].setLambda(1.f / SMOKE_CONTROL_SMOOTH_SECONDS);
      for (int tap = 0; tap < SMOKE_TAP_COUNT; tap++)
        tapTimeSmoothers[lane][tap].setLambda(1.f / SMOKE_TIME_SMOOTH_SECONDS);
    }

    configParam(CENTER_FREQUENCY, 0.f, 1.f, 0.5f, "Center frequency", " Hz", SMOKE_CENTER_RANGE.ratio(), SMOKE_MIN_FILTER_HZ);
    configParam(WIDTH, 0.f, 1.f, 1.f, "Width", " oct", 0.f,
                SMOKE_MAX_WIDTH_OCTAVES - SMOKE_MIN_WIDTH_OCTAVES, SMOKE_MIN_WIDTH_OCTAVES);
    configParam(RESONANCE, 0.f, 1.f, 0.12f, "Filter resonance", " Q", 0.f, SMOKE_MAX_RESONANCE - SMOKE_MIN_RESONANCE, SMOKE_MIN_RESONANCE);
    configParam(TAP_TILT, -1.f, 1.f, 0.f, "Tap filter tilt", " oct", 0.f, SMOKE_TILT_OCTAVES);
    configParam(TIME_SCALE, -1.f, 1.f, 0.f, "Tap time scale", "x", 2.f, 1.f);
    configParam(FEEDBACK_A, 0.f, 1.f, 0.f, "A feedback", "", 0.f, SMOKE_MAX_LOOP_GAIN);
    configParam(FEEDBACK_B, 0.f, 1.f, 0.f, "B feedback", "", 0.f, SMOKE_MAX_LOOP_GAIN);
    configParam(FEEDBACK_C, 0.f, 1.f, 0.f, "C feedback", "", 0.f, SMOKE_MAX_LOOP_GAIN);

    const char *laneNames[SMOKE_LANE_COUNT] = {"A", "B", "C"};
    for (int lane = 0; lane < SMOKE_LANE_COUNT; lane++) {
      for (int tap = 0; tap < SMOKE_TAP_COUNT; tap++) {
        const float defaultValue = SMOKE_TAP_TIME_RANGE.positionFor(SMOKE_DEFAULT_TAP_SECONDS[tap]);
        configParam(TAP_TIME_PARAM[lane][tap], 0.f, 1.f, defaultValue,
                    string::f("%s tap %d time", laneNames[lane], tap + 1));
      }
    }

    configInput(IN_A, "A input");
    configInput(IN_B, "B input");
    configInput(IN_C, "C input");
    configInput(CENTER_CV, "Center frequency CV, +/-5V adds to knob");
    configInput(WIDTH_CV, "Width CV, +/-5V adds to knob");
    configInput(RESONANCE_CV, "Resonance CV, +/-5V adds to knob");
    configInput(TILT_CV, "Tap filter tilt CV, +/-5V adds to knob");
    configInput(TAP_TEMPO_INPUT, "Tap tempo");
    configInput(FEEDBACK_A_CV, "A feedback CV, +/-5V adds to slider");
    configInput(FEEDBACK_B_CV, "B feedback CV, +/-5V adds to slider");
    configInput(FEEDBACK_C_CV, "C feedback CV, +/-5V adds to slider");

    configOutput(OUT_A, "A output");
    configOutput(OUT_B, "B output");
    configOutput(OUT_C, "C output");

    configLight(OUT_A_LIGHT, "A output");
    configLight(OUT_B_LIGHT, "B output");
    configLight(OUT_C_LIGHT, "C output");
    configLight(CENTER_LIGHT, "Center frequency");
    configLight(WIDTH_LIGHT, "Width");
    configLight(RESONANCE_LIGHT, "Filter resonance");
    configLight(TILT_LIGHT, "Tap filter tilt");
    configLight(TIME_LIGHT, "Tap time scale");
    configLight(FEEDBACK_A_LIGHT, "A feedback");
    configLight(FEEDBACK_B_LIGHT, "B feedback");
    configLight(FEEDBACK_C_LIGHT, "C feedback");
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    for (int lane = 0; lane < SMOKE_LANE_COUNT; lane++) {
      SmokeLaneState &state = lanes[lane];
      std::fill(state.buffer.begin(), state.buffer.end(), 0.f);
      state.writeIndex = 0;
      state.feedbackSignal = 0.f;
      for (int tap = 0; tap < SMOKE_TAP_COUNT; tap++) {
        state.filters[tap].highpass.reset();
        state.filters[tap].lowpass.reset();
      }
    }
    tapTempo.reset();
    snapSmoothers = true;
  }

  void onRandomize(const RandomizeEvent &e) override {
    // Randomize tap times and feedback; shared filter/time-scale controls
    // stay where they are.
    for (int lane = 0; lane < SMOKE_LANE_COUNT; lane++) {
      for (int tap = 0; tap < SMOKE_TAP_COUNT; tap++)
        params[TAP_TIME_PARAM[lane][tap]].setValue(random::uniform());
      params[LANE_FEEDBACK_PARAM[lane]].setValue(random::uniform());
    }
  }

  void process(const ProcessArgs &args) override {
    const float sampleRate = args.sampleRate;
    const float maxCutoff = std::min(SMOKE_MAX_FILTER_HZ, 0.45f * sampleRate);

    tapTempo.process(inputs[TAP_TEMPO_INPUT].getVoltage(), args.sampleTime);

    if (snapSmoothers) {
      centerSmoother.out = params[CENTER_FREQUENCY].getValue();
      widthSmoother.out = params[WIDTH].getValue();
      resonanceSmoother.out = params[RESONANCE].getValue();
      tiltSmoother.out = params[TAP_TILT].getValue();
      timeScaleSmoother.out = params[TIME_SCALE].getValue();
      for (int lane = 0; lane < SMOKE_LANE_COUNT; lane++) {
        feedbackSmoothers[lane].out = params[LANE_FEEDBACK_PARAM[lane]].getValue();
        for (int tap = 0; tap < SMOKE_TAP_COUNT; tap++)
          tapTimeSmoothers[lane][tap].out = params[TAP_TIME_PARAM[lane][tap]].getValue();
      }
      snapSmoothers = false;
    }

    const float centerKnob = centerSmoother.process(args.sampleTime, params[CENTER_FREQUENCY].getValue());
    const float widthKnob = widthSmoother.process(args.sampleTime, params[WIDTH].getValue());
    const float resonanceKnob = resonanceSmoother.process(args.sampleTime, params[RESONANCE].getValue());
    const float tiltKnob = tiltSmoother.process(args.sampleTime, params[TAP_TILT].getValue());
    const float timeScaleKnob = timeScaleSmoother.process(args.sampleTime, params[TIME_SCALE].getValue());

    const float centerPosition = clamp(centerKnob + inputs[CENTER_CV].getVoltage() * SMOKE_CV_SCALE, 0.f, 1.f);
    const float widthPosition = clamp(widthKnob + inputs[WIDTH_CV].getVoltage() * SMOKE_CV_SCALE, 0.f, 1.f);
    const float resonancePosition = clamp(resonanceKnob + inputs[RESONANCE_CV].getVoltage() * SMOKE_CV_SCALE, 0.f, 1.f);
    const float tilt = clamp(tiltKnob + inputs[TILT_CV].getVoltage() * SMOKE_CV_SCALE, -1.f, 1.f);
    const float timePosition = clamp(timeScaleKnob, -1.f, 1.f);

    const float centerBase = SMOKE_CENTER_RANGE.valueAt(centerPosition);
    const float widthOctaves = SMOKE_MIN_WIDTH_OCTAVES + (SMOKE_MAX_WIDTH_OCTAVES - SMOKE_MIN_WIDTH_OCTAVES) * widthPosition;
    const float resonance = SMOKE_MIN_RESONANCE + (SMOKE_MAX_RESONANCE - SMOKE_MIN_RESONANCE) * resonancePosition;
    const float timeScale = dsp::exp2_taylor5(timePosition);

    float tapHighpassCutoff[SMOKE_TAP_COUNT];
    float tapLowpassCutoff[SMOKE_TAP_COUNT];
    float feedbackBandGain = 0.f;
    for (int tap = 0; tap < SMOKE_TAP_COUNT; tap++) {
      const float octaveShift = tilt * SMOKE_TILT_OCTAVES * (float)(tap - 1);
      const float center = clamp(centerBase * dsp::exp2_taylor5(octaveShift), SMOKE_MIN_FILTER_HZ, maxCutoff);
      const float halfWidthOctaves = 0.5f * widthOctaves;
      const float lowpassCutoff = clamp(center * dsp::exp2_taylor5(halfWidthOctaves), SMOKE_MIN_FILTER_HZ, maxCutoff);
      const float highpassCutoff = clamp(center * dsp::exp2_taylor5(-halfWidthOctaves), SMOKE_MIN_FILTER_HZ, lowpassCutoff);
      tapHighpassCutoff[tap] = highpassCutoff;
      tapLowpassCutoff[tap] = lowpassCutoff;
      feedbackBandGain += SMOKE_TAP_GAIN[tap] * smokeBandPassGain(highpassCutoff, lowpassCutoff, resonance);
    }

    for (int lane = 0; lane < SMOKE_LANE_COUNT; lane++) {
      SmokeLaneState &state = lanes[lane];

      const float feedbackKnob = feedbackSmoothers[lane].process(args.sampleTime, params[LANE_FEEDBACK_PARAM[lane]].getValue());
      const float feedback = clamp(feedbackKnob + inputs[LANE_FEEDBACK_CV[lane]].getVoltage() * SMOKE_CV_SCALE, 0.f, 1.f);
      const float input = inputs[LANE_INPUT[lane]].getVoltage();

      const int writeIndex = state.writeIndex;
      state.buffer[writeIndex] = input + state.feedbackSignal;

      float output = 0.f;
      for (int tap = 0; tap < SMOKE_TAP_COUNT; tap++) {
        const float timeKnobForTap = tapTimeSmoothers[lane][tap].process(args.sampleTime, params[TAP_TIME_PARAM[lane][tap]].getValue());
        const float tapSeconds = SMOKE_TAP_TIME_RANGE.valueAt(timeKnobForTap);
        float delaySeconds = tapSeconds * timeScale;
        if (tapTempo.hasTempo())
          delaySeconds = tapSeconds / SMOKE_TAP_TEMPO_REFERENCE_SECONDS * tapTempo.periodSeconds() * timeScale;
        float delaySamples = clamp(delaySeconds, SMOKE_MIN_TAP_SECONDS * 0.5f, SMOKE_MAX_DELAY_SECONDS) * sampleRate;
        delaySamples = clamp(delaySamples, 1.f, (float)state.buffer.size() - 2.f);

        const float sample = smokeReadTap(state.buffer, writeIndex, delaySamples);

        SmokeTapFilter &filter = state.filters[tap];
        filter.highpass.setParameters(dsp::BiquadFilter::HIGHPASS, tapHighpassCutoff[tap] / sampleRate, resonance, 1.f);
        const float highpassed = filter.highpass.process(sample);
        filter.lowpass.setParameters(dsp::BiquadFilter::LOWPASS, tapLowpassCutoff[tap] / sampleRate, resonance, 1.f);
        output += filter.lowpass.process(highpassed) * SMOKE_TAP_GAIN[tap];
      }

      state.writeIndex = writeIndex + 1 == (int)state.buffer.size() ? 0 : writeIndex + 1;
      const float feedbackGain = feedback * SMOKE_MAX_LOOP_GAIN / std::max(1e-6f, SMOKE_LOOP_GAIN_HEADROOM * feedbackBandGain);
      state.feedbackSignal = grotto::softClip(output * feedbackGain);

      outputs[LANE_OUTPUT[lane]].setVoltage(clamp(output, -10.f, 10.f));
      grotto::setSignedLight(this, LANE_OUTPUT_LIGHT[lane], output / 10.f, args.sampleTime);
      lights[LANE_FEEDBACK_LIGHT[lane]].setSmoothBrightness(feedback, args.sampleTime);
    }

    lights[CENTER_LIGHT].setSmoothBrightness(centerPosition, args.sampleTime);
    lights[WIDTH_LIGHT].setSmoothBrightness(widthPosition, args.sampleTime);
    lights[RESONANCE_LIGHT].setSmoothBrightness(resonancePosition, args.sampleTime);
    grotto::setSignedLight(this, TILT_LIGHT, tilt, args.sampleTime);
    grotto::setSignedLight(this, TIME_LIGHT, timePosition, args.sampleTime);
  }
};

const int _SMOKE::LANE_INPUT[SMOKE_LANE_COUNT] = {
    _SMOKE::IN_A, _SMOKE::IN_B, _SMOKE::IN_C};
const int _SMOKE::LANE_OUTPUT[SMOKE_LANE_COUNT] = {
    _SMOKE::OUT_A, _SMOKE::OUT_B, _SMOKE::OUT_C};
const int _SMOKE::LANE_OUTPUT_LIGHT[SMOKE_LANE_COUNT] = {
    _SMOKE::OUT_A_LIGHT, _SMOKE::OUT_B_LIGHT, _SMOKE::OUT_C_LIGHT};
const int _SMOKE::LANE_FEEDBACK_PARAM[SMOKE_LANE_COUNT] = {
    _SMOKE::FEEDBACK_A, _SMOKE::FEEDBACK_B, _SMOKE::FEEDBACK_C};
const int _SMOKE::LANE_FEEDBACK_CV[SMOKE_LANE_COUNT] = {
    _SMOKE::FEEDBACK_A_CV, _SMOKE::FEEDBACK_B_CV, _SMOKE::FEEDBACK_C_CV};
const int _SMOKE::LANE_FEEDBACK_LIGHT[SMOKE_LANE_COUNT] = {
    _SMOKE::FEEDBACK_A_LIGHT, _SMOKE::FEEDBACK_B_LIGHT, _SMOKE::FEEDBACK_C_LIGHT};
const int _SMOKE::TAP_TIME_PARAM[SMOKE_LANE_COUNT][SMOKE_TAP_COUNT] = {
    {_SMOKE::TAP_A_1, _SMOKE::TAP_A_2, _SMOKE::TAP_A_3},
    {_SMOKE::TAP_B_1, _SMOKE::TAP_B_2, _SMOKE::TAP_B_3},
    {_SMOKE::TAP_C_1, _SMOKE::TAP_C_2, _SMOKE::TAP_C_3},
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
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 45.9), module, _SMOKE::CENTER_FREQUENCY));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 112), module, _SMOKE::WIDTH));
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
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 79.4), module, _SMOKE::CENTER_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 145.6), module, _SMOKE::WIDTH_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 211.7), module, _SMOKE::RESONANCE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 277.8), module, _SMOKE::TILT_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 344), module, _SMOKE::TAP_TEMPO_INPUT));

    addInput(createInputCentered<ThemedPJ301MPort>(Vec(21, 55.9), module, _SMOKE::FEEDBACK_A_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(53.2, 55.9), module, _SMOKE::FEEDBACK_B_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.3, 55.9), module, _SMOKE::FEEDBACK_C_CV));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(21.2, 203.2), module, _SMOKE::OUT_A));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(53.2, 203.2), module, _SMOKE::OUT_B));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(85.2, 203.2), module, _SMOKE::OUT_C));

    /* LEDS */
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(21.2, 176.5), module, _SMOKE::OUT_A_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(53.2, 176.5), module, _SMOKE::OUT_B_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(85.2, 176.5), module, _SMOKE::OUT_C_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 79.4), module, _SMOKE::CENTER_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 145.6), module, _SMOKE::WIDTH_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 211.7), module, _SMOKE::RESONANCE_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(148.9, 277.8), module, _SMOKE::TILT_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(148.9, 344), module, _SMOKE::TIME_LIGHT));
  }
};

Model *model_SMOKE = createModel<_SMOKE, _SMOKEWidget>("SMOKE");
