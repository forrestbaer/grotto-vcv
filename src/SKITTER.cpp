#include "plugin.hpp"

struct _SKITTER : Module {
  enum Params {
    KNOB1,
    KNOB2,
    KNOB3,
    KNOB4,
    KNOB5,
    KNOB6,
    KNOB7,
    KNOB8,
    KNOB9,
    SWITCH1,
    SWITCH2,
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
    CV8,
    CV9,
    CV10,
    CV11,
    INPUTS_LEN
  };
  enum Outputs {
    OUT1,
    OUT2,
    OUT3,
    OUT4,
    OUT5,
    OUT6,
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

  _SKITTER() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2, 0.f, 1.f, 0.f, "");
    configParam(KNOB3, 0.f, 1.f, 0.f, "");
    configParam(KNOB4, 0.f, 1.f, 0.f, "");
    configParam(KNOB5, 0.f, 1.f, 0.f, "");
    configParam(KNOB6, 0.f, 1.f, 0.f, "");
    configParam(KNOB7, 0.f, 1.f, 0.f, "");
    configParam(KNOB8, 0.f, 1.f, 0.f, "");
    configParam(KNOB9, 0.f, 1.f, 0.5f, "");

    configSwitch(SWITCH1, 0.0, 2.0, 1.0, "State", {"state0", "state1", "state2"});
    configSwitch(SWITCH2, 0.0, 2.0, 1.0, "State", {"state0", "state1", "state2"});

    configInput(CV1, "");
    configInput(CV2, "");
    configInput(CV3, "");
    configInput(CV4, "");
    configInput(CV5, "");
    configInput(CV6, "");
    configInput(CV7, "");
    configInput(CV8, "");
    configInput(CV9, "");
    configInput(CV10, "");
    configInput(CV11, "");

    configOutput(OUT1, "");
    configOutput(OUT2, "");
    configOutput(OUT3, "");
    configOutput(OUT4, "");
    configOutput(OUT5, "");
    configOutput(OUT6, "");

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

struct _SKITTERWidget : ModuleWidget {
  _SKITTERWidget(_SKITTER *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/SKITTER.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(41.7, 147.2), module, _SKITTER::KNOB1));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(41.7, 223.1), module, _SKITTER::KNOB2));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(258.1, 147.2), module, _SKITTER::KNOB3));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(258.1, 223.1), module, _SKITTER::KNOB4));
    addParam(createParamCentered<Rogan1PWhite>(Vec(46.8, 319), module, _SKITTER::KNOB5));
    addParam(createParamCentered<Rogan1PWhite>(Vec(93.6, 273.4), module, _SKITTER::KNOB6));
    addParam(createParamCentered<Rogan1PWhite>(Vec(206.4, 273.4), module, _SKITTER::KNOB7));
    addParam(createParamCentered<Rogan1PWhite>(Vec(253.2, 319), module, _SKITTER::KNOB8));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(150, 190.2), module, _SKITTER::KNOB9));

    /* SWITCHES */
    addParam(createParamCentered<CKSSThree>((Vec(46.7, 90.3)), module, _SKITTER::SWITCH1));
    addParam(createParamCentered<CKSSThree>((Vec(253.1, 90.3)), module, _SKITTER::SWITCH2));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.5, 80.3), module, _SKITTER::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(216.7, 80.3), module, _SKITTER::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(111.6, 163.1), module, _SKITTER::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(111.6, 218.2), module, _SKITTER::CV4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(188.7, 163.1), module, _SKITTER::CV5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(188.7, 218.2), module, _SKITTER::CV6));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150, 250.5), module, _SKITTER::CV7));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(46.7, 273.9), module, _SKITTER::CV8));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(93.6, 327.9), module, _SKITTER::CV9));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(206.4, 327.9), module, _SKITTER::CV10));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(253.1, 273.9), module, _SKITTER::CV11));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(46.7, 52.7), module, _SKITTER::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(115.2, 52.7), module, _SKITTER::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(187.2, 52.7), module, _SKITTER::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(253.1, 52.7), module, _SKITTER::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150, 128.7), module, _SKITTER::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150, 301), module, _SKITTER::OUT6));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(80.9, 52.7), module, _SKITTER::LED1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(115.2, 80.3), module, _SKITTER::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(182.2, 80.3), module, _SKITTER::LED3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(220.2, 52.7), module, _SKITTER::LED4));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(150, 155.2), module, _SKITTER::LED5));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(150, 225.2), module, _SKITTER::LED6));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(93.6, 303.5), module, _SKITTER::LED7));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(206.4, 303.5), module, _SKITTER::LED8));
  }
};

Model *model_SKITTER = createModel<_SKITTER, _SKITTERWidget>("SKITTER");
