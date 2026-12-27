/*
 * Grotto RIPPLE - quad sine LFO with tap tempo and phase spread.
 *
 * 3 trigger pulses at the tap-tempo input determine LFO rates.
 * LFO phase can be shifted so that each LFO is phase spread * 90 degrees
 * ahead of the LFO above it. Tap-tempo multiple switch allows
 * for dividing or multiplying the tap tempo rate currently set.
 * No output without a clock on its input.
 *
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

constexpr float RIPPLE_PHASE_STEP_TURNS = 0.25f;

inline float wrapPhase(float turns) {
  return turns - std::floor(turns);
}

} // namespace

struct _RIPPLE : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    PHASE_SPREAD,
    TAP_MULT_SWITCH,
    PARAMS_LEN
  };
  enum Inputs {
    TAP_TEMPO_INPUT,
    INPUTS_LEN
  };
  enum Outputs {
    SINE1_OUT,
    SINE2_OUT,
    SINE3_OUT,
    SINE4_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    SINE1_LIGHT,
    SINE1_RED_LIGHT,
    SINE2_LIGHT,
    SINE2_RED_LIGHT,
    SINE3_LIGHT,
    SINE3_RED_LIGHT,
    SINE4_LIGHT,
    SINE4_RED_LIGHT,
    LIGHTS_LEN
  };

  // Every sine output has an adjacent green/red light pair.
  static_assert((int)LIGHTS_LEN == 2 * (int)OUTPUTS_LEN, "A green/red pair for each sine output");

  dsp::SchmittTrigger tapTrigger;
  double tapTimer = 0.0;
  double tapIntervals[2] = {};
  int tapIntervalCount = 0;
  bool haveTap = false;
  float baseFrequency = 0.f;
  float phase = 0.f; // master LFO phase in turns

  _RIPPLE() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(PHASE_SPREAD, 0.f, 1.f, 0.f, "Phase spread");
    configSwitch(TAP_MULT_SWITCH, 0.0, 2.0, 1.0, "Tap mult", {"0.5", "1", "2"});

    configInput(TAP_TEMPO_INPUT, "Tap tempo");

    configOutput(SINE1_OUT, "Sine 1");
    configOutput(SINE2_OUT, "Sine 2");
    configOutput(SINE3_OUT, "Sine 3");
    configOutput(SINE4_OUT, "Sine 4");

    configLight(SINE1_LIGHT, "Sine 1");
    configLight(SINE2_LIGHT, "Sine 2");
    configLight(SINE3_LIGHT, "Sine 3");
    configLight(SINE4_LIGHT, "Sine 4");
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    tapTrigger.reset();
    tapTimer = 0.0;
    tapIntervals[0] = 0.0;
    tapIntervals[1] = 0.0;
    tapIntervalCount = 0;
    haveTap = false;
    baseFrequency = 0.f;
    phase = 0.f;
  }

  void process(const ProcessArgs &args) override {
    for (int i = 0; i < OUTPUTS_LEN; i++)
      outputs[i].setChannels(1);

    tapTimer += args.sampleTime;
    if (tapTrigger.process(inputs[TAP_TEMPO_INPUT].getVoltage(), 0.1f, 1.f)) {
      if (haveTap) {
        double interval = tapTimer;
        if (interval > 0.0) {
          if (tapIntervalCount < 2)
            tapIntervals[tapIntervalCount++] = interval;
          else {
            tapIntervals[0] = tapIntervals[1];
            tapIntervals[1] = interval;
          }
          // Use the latest interval, or the mean of the latest two, to smooth taps.
          double average = tapIntervals[0];
          if (tapIntervalCount > 1)
            average = (tapIntervals[0] + tapIntervals[1]) * 0.5;
          baseFrequency = (float)(1.0 / average);
        }
      }
      haveTap = true;
      tapTimer = 0.0;
    }

    if (baseFrequency <= 0.f) {
      for (int i = 0; i < OUTPUTS_LEN; i++) {
        outputs[i].setVoltage(0.f);
        grotto::setSignedLight(this, 2 * i, 0.f, args.sampleTime);
      }
      return;
    }

    // Switch positions are 0.5x, 1x, and 2x.
    const float switchValue = params[TAP_MULT_SWITCH].getValue();
    const float tapMultiplier = switchValue < 0.5f ? 0.5f : (switchValue < 1.5f ? 1.f : 2.f);
    phase = wrapPhase(phase + baseFrequency * tapMultiplier * args.sampleTime);

    const float phaseSpread = params[PHASE_SPREAD].getValue();
    for (int i = 0; i < OUTPUTS_LEN; i++) {
      // Each successive sine is phaseSpread * 90 degrees ahead of the previous.
      const float p = wrapPhase(phase + i * phaseSpread * RIPPLE_PHASE_STEP_TURNS);
      const float sine = std::sin(grotto::TWO_PI * p);
      outputs[i].setVoltage(5.f * sine);
      grotto::setSignedLight(this, 2 * i, sine, args.sampleTime);
    }
  }
};

struct _RIPPLEWidget : ModuleWidget {
  _RIPPLEWidget(_RIPPLE *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/RIPPLE.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan2PWhite>(Vec(22.5, 57.7), module, _RIPPLE::PHASE_SPREAD));

    /* SWITCHES */
    addParam(createParamCentered<CKSSThreeHorizontal>((Vec(22.5, 104.4)), module, _RIPPLE::TAP_MULT_SWITCH));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 328.5), module, _RIPPLE::TAP_TEMPO_INPUT));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 143.5), module, _RIPPLE::SINE1_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 185.7), module, _RIPPLE::SINE2_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 227.9), module, _RIPPLE::SINE3_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 270.1), module, _RIPPLE::SINE4_OUT));

    /* LEDS */
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(34.3, 158.2), module, _RIPPLE::SINE1_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(34.3, 200.4), module, _RIPPLE::SINE2_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(34.3, 242.6), module, _RIPPLE::SINE3_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(34.3, 284.8), module, _RIPPLE::SINE4_LIGHT));
  }
};

Model *model_RIPPLE = createModel<_RIPPLE, _RIPPLEWidget>("RIPPLE");
