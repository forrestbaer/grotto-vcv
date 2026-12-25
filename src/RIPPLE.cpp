/*
 * Grotto RIPPLE - quad sine LFO with tap tempo and phase spread.
 *
 * 3 trigger pulses at the tap-tempo input determine LFO rates.
 * LFO phase can be shifted so that each LFO is PHASE*90 degrees
 * ahead of the LFO above it. Tap-tempo multiple switch allows
 * for dividing or multiplying the tap tempo rate currently set.
 * No output without a clock on its input.
 *
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

struct _RIPPLE : Module {
  enum Params {
    PHASE,
    SWITCH1,
    PARAMS_LEN
  };
  enum Inputs {
    TAPTEMPO,
    INPUTS_LEN
  };
  enum Outputs {
    OUT1,
    OUT2,
    OUT3,
    OUT4,
    OUTPUTS_LEN
  };
  enum Lights {
    LED1,
    LED2,
    LED3,
    LED4,
    LIGHTS_LEN
  };

  dsp::SchmittTrigger tapTrigger;
  double tapTimer = 0.0;
  double tapIntervals[2] = {};
  int tapIntervalCount = 0;
  bool haveTap = false;
  float baseFrequency = 0.f;
  float phase = 0.f;

  _RIPPLE() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(PHASE, 0.f, 1.f, 0.f, "Phase spread");
    configSwitch(SWITCH1, 0.0, 2.0, 1.0, "Tap mult", {"0.5", "1", "2"});

    configInput(TAPTEMPO, "Tap tempo");

    configOutput(OUT1, "Sine 1");
    configOutput(OUT2, "Sine 2");
    configOutput(OUT3, "Sine 3");
    configOutput(OUT4, "Sine 4");

    configLight(LED1, "Sine 1");
    configLight(LED2, "Sine 2");
    configLight(LED3, "Sine 3");
    configLight(LED4, "Sine 4");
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
    if (tapTrigger.process(inputs[TAPTEMPO].getVoltage(), 0.1f, 1.f)) {
      if (haveTap) {
        double interval = tapTimer;
        if (interval > 0.0) {
          if (tapIntervalCount < 2)
            tapIntervals[tapIntervalCount++] = interval;
          else {
            tapIntervals[0] = tapIntervals[1];
            tapIntervals[1] = interval;
          }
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
        lights[i].setSmoothBrightness(0.f, args.sampleTime);
      }
      return;
    }

    float switchValue = params[SWITCH1].getValue();
    float multiplier = switchValue < 0.5f ? 0.5f : (switchValue < 1.5f ? 1.f : 2.f);
    phase += baseFrequency * multiplier * args.sampleTime;
    phase -= std::floor(phase);

    float spread = params[PHASE].getValue();
    for (int i = 0; i < OUTPUTS_LEN; i++) {
      float p = phase + i * spread * 0.25f;
      p -= std::floor(p);
      float sine = std::sin(grotto::TWO_PI * p);
      outputs[i].setVoltage(5.f * sine);
      lights[i].setSmoothBrightness((sine + 1.f) * 0.5f, args.sampleTime);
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
    addParam(createParamCentered<Rogan2PWhite>(Vec(22.5, 52.7), module, _RIPPLE::PHASE));

    /* SWITCHES */
    addParam(createParamCentered<CKSSThreeHorizontal>((Vec(22.5, 104.4)), module, _RIPPLE::SWITCH1));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 328.5), module, _RIPPLE::TAPTEMPO));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 143.5), module, _RIPPLE::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 185.7), module, _RIPPLE::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 227.9), module, _RIPPLE::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 270.1), module, _RIPPLE::OUT4));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(34.3, 158.2), module, _RIPPLE::LED1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(34.3, 200.4), module, _RIPPLE::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(34.3, 242.6), module, _RIPPLE::LED3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(34.3, 284.8), module, _RIPPLE::LED4));
  }
};

Model *model_RIPPLE = createModel<_RIPPLE, _RIPPLEWidget>("RIPPLE");
