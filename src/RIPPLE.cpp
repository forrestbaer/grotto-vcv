#include "plugin.hpp"

struct _RIPPLE : Module {
  enum Params {
    KNOB1,
    SWITCH1,
    PARAMS_LEN
  };
  enum Inputs {
    CV1,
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

  _RIPPLE() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configSwitch(SWITCH1, 0.0, 2.0, 1.0, "State", {"state0", "state1", "state2"});

    configInput(CV1, "");

    configOutput(OUT1, "");
    configOutput(OUT2, "");
    configOutput(OUT3, "");
    configOutput(OUT4, "");

    configLight(LED1, "");
    configLight(LED2, "");
    configLight(LED3, "");
    configLight(LED4, "");
  }

  // const int PARAM_INTERVAL = 64;
  // void processParams() {}
  //
  // void process(const ProcessArgs &args) override {
  //   // Process params every PARAM_INTERVAL samples
  //   if (0 == ((args.frame + getId()) % PARAM_INTERVAL)) {
  //     processParams();
  //   }
  //
  //   //    // Read inputs
  //   //    // Produce output
  // }
};

struct _RIPPLEWidget : ModuleWidget {
  _RIPPLEWidget(_RIPPLE *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/RIPPLE.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan2PWhite>(Vec(22.5, 52.7), module, _RIPPLE::KNOB1));

    /* SWITCHES */
    addParam(createParamCentered<CKSSThreeHorizontal>((Vec(22.5, 104.4)), module, _RIPPLE::SWITCH1));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 328.5), module, _RIPPLE::CV1));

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
