#include "plugin.hpp"

struct _CRICKET : Module {
  enum Params {
    KNOB1,
    KNOB2,
    KNOB3,
    KNOB4,
    PARAMS_LEN
  };
  enum Inputs {
    CV1,
    CV2,
    CV3,
    CV4,
    INPUTS_LEN
  };
  enum Outputs {
    OUT1,
    OUT2,
    OUTPUTS_LEN
  };
  enum Lights {
    LED1,
    LED2,
    LED3,
    LED4,
    LIGHTS_LEN
  };

  _CRICKET() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2, 0.f, 1.f, 0.f, "");

    configInput(CV1, "");
    configInput(CV2, "");
    configInput(CV3, "");
    configInput(CV4, "");

    configOutput(OUT1, "");
    configOutput(OUT2, "");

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

struct _CRICKETWidget : ModuleWidget {
  _CRICKETWidget(_CRICKET *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/CRICKET.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PWhite>(Vec(30.9, 63.5), module, _CRICKET::KNOB1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(84.9, 131.5), module, _CRICKET::KNOB2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(30.9, 224), module, _CRICKET::KNOB3));
    addParam(createParamCentered<Rogan1PWhite>(Vec(84.9, 292.3), module, _CRICKET::KNOB4));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(30.9, 106.3), module, _CRICKET::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(83.9, 67.3), module, _CRICKET::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(30.9, 266.8), module, _CRICKET::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(83.9, 227.8), module, _CRICKET::CV4));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(30.9, 162.8), module, _CRICKET::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(30.9, 323.5), module, _CRICKET::OUT2));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(56.9, 83.5), module, _CRICKET::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(30.9, 134.5), module, _CRICKET::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(56.9, 244.5), module, _CRICKET::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(30.9, 295.2), module, _CRICKET::LED4));
  }
};

Model *model_CRICKET = createModel<_CRICKET, _CRICKETWidget>("CRICKET");
