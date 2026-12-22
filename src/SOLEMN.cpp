#include "plugin.hpp"

struct _SOLEMN : Module {
  enum Params {
    KNOB1,
    KNOB2,
    PARAMS_LEN
  };
  enum Inputs {
    CV1,
    CV2,
    CV3,
    CV4,
    CV5,
    CV6,
    CV7,
    INPUTS_LEN
  };
  enum Outputs {
    OUT1,
    OUT2,
    OUT3,
    OUT4,
    OUT5,
    OUT6,
    OUT7,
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

  _SOLEMN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2, 0.f, 1.f, 0.f, "");

    configInput(CV1, "");
    configInput(CV2, "");
    configInput(CV3, "");
    configInput(CV4, "");
    configInput(CV5, "");
    configInput(CV6, "");
    configInput(CV7, "");

    configOutput(OUT1, "");
    configOutput(OUT2, "");
    configOutput(OUT3, "");
    configOutput(OUT4, "");
    configOutput(OUT5, "");
    configOutput(OUT6, "");
    configOutput(OUT7, "");

    configLight(LED1, "");
    configLight(LED2, "");
    configLight(LED3, "");
    configLight(LED4, "");
    configLight(LED5, "");
    configLight(LED6, "");
    configLight(LED7, "");
    configLight(LED8, "");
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
    addParam(createParamCentered<Rogan2PSWhite>(Vec(90, 166.9), module, _SOLEMN::KNOB1));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(90, 240.7), module, _SOLEMN::KNOB2));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 108), module, _SOLEMN::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(90, 108), module, _SOLEMN::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 108), module, _SOLEMN::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 218.4), module, _SOLEMN::CV4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 218.4), module, _SOLEMN::CV5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(29.7, 273.7), module, _SOLEMN::CV6));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150.3, 273.7), module, _SOLEMN::CV7));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(29.7, 52.7), module, _SOLEMN::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150.3, 52.7), module, _SOLEMN::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(29.7, 163.2), module, _SOLEMN::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150.3, 163.2), module, _SOLEMN::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(29.7, 328.9), module, _SOLEMN::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(90, 301.3), module, _SOLEMN::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150.3, 328.9), module, _SOLEMN::OUT7));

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
