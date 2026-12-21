#include "plugin.hpp"

struct _FALLS : Module {
  enum Params {
    KNOB1_1,
    KNOB1_2,
    KNOB1_3,
    KNOB1_4,
    KNOB1_5,
    KNOB2_1,
    KNOB2_2,
    KNOB2_3,
    KNOB2_4,
    KNOB2_5,
    KNOB3_1,
    KNOB3_2,
    KNOB3_3,
    KNOB3_4,
    KNOB3_5,
    SWITCH1,
    SWITCH2,
    SWITCH3,
    PARAMS_LEN
  };
  enum Inputs {
    CV1_1,
    CV1_2,
    CV1_3,
    CV1_4,
    CV1_5,
    CV1_6,
    CV2_1,
    CV2_2,
    CV2_3,
    CV2_4,
    CV2_5,
    CV2_6,
    CV3_1,
    CV3_2,
    CV3_3,
    CV3_4,
    CV3_5,
    CV3_6,
    INPUTS_LEN
  };
  enum Outputs { OUT1, OUT2, OUT3, OUT4, OUT5, OUT6, OUT7, OUTPUTS_LEN };
  enum Lights {
    LED1_1,
    LED1_2,
    LED1_3,
    LED1_4,
    LED1_5,
    LED2_1,
    LED2_2,
    LED2_3,
    LED2_4,
    LED2_5,
    LED3_1,
    LED3_2,
    LED3_3,
    LED3_4,
    LED3_5,
    LIGHTS_LEN
  };

  _FALLS() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1_1, 0.f, 1.f, 0.f, "");
    configParam(KNOB1_2, 0.f, 1.f, 0.f, "");
    configParam(KNOB1_3, 0.f, 1.f, 0.f, "");
    configParam(KNOB1_4, 0.f, 1.f, 0.f, "");
    configParam(KNOB1_5, 0.f, 1.f, 0.f, "");
    configParam(KNOB2_1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2_2, 0.f, 1.f, 0.f, "");
    configParam(KNOB2_3, 0.f, 1.f, 0.f, "");
    configParam(KNOB2_4, 0.f, 1.f, 0.f, "");
    configParam(KNOB2_5, 0.f, 1.f, 0.f, "");
    configParam(KNOB3_1, 0.f, 1.f, 0.f, "");
    configParam(KNOB3_2, 0.f, 1.f, 0.f, "");
    configParam(KNOB3_3, 0.f, 1.f, 0.f, "");
    configParam(KNOB3_4, 0.f, 1.f, 0.f, "");
    configParam(KNOB3_5, 0.f, 1.f, 0.f, "");

    configSwitch(SWITCH1, 0.0, 1.0, 1.0, "State", {"state0", "state1"});
    configSwitch(SWITCH2, 0.0, 1.0, 1.0, "State", {"state0", "state1"});
    configSwitch(SWITCH3, 0.0, 1.0, 1.0, "State", {"state0", "state1"});

    configInput(CV1_1, "");
    configInput(CV1_2, "");
    configInput(CV1_3, "");
    configInput(CV1_4, "");
    configInput(CV1_5, "");
    configInput(CV1_6, "");
    configInput(CV2_1, "");
    configInput(CV2_2, "");
    configInput(CV2_3, "");
    configInput(CV2_4, "");
    configInput(CV2_5, "");
    configInput(CV2_6, "");
    configInput(CV3_1, "");
    configInput(CV3_2, "");
    configInput(CV3_3, "");
    configInput(CV3_4, "");
    configInput(CV3_5, "");
    configInput(CV3_6, "");

    configOutput(OUT1, "");
    configOutput(OUT2, "");
    configOutput(OUT3, "");
    configOutput(OUT4, "");
    configOutput(OUT5, "");
    configOutput(OUT6, "");
    configOutput(OUT7, "");

    configLight(LED1_1, "");
    configLight(LED1_2, "");
    configLight(LED1_3, "");
    configLight(LED1_4, "");
    configLight(LED1_5, "");
    configLight(LED2_1, "");
    configLight(LED2_2, "");
    configLight(LED2_3, "");
    configLight(LED2_4, "");
    configLight(LED2_5, "");
    configLight(LED3_1, "");
    configLight(LED3_2, "");
    configLight(LED3_3, "");
    configLight(LED3_4, "");
    configLight(LED3_5, "");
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

struct _FALLSWidget : ModuleWidget {
  _FALLSWidget(_FALLS *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/FALLS.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(
        createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(
        Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH,
                                          RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 95.1), module,
                                                _FALLS::KNOB1_1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(141, 100.8), module,
                                               _FALLS::KNOB1_2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 50.8), module,
                                               _FALLS::KNOB1_3));
    addParam(createParamCentered<Rogan1PWhite>(Vec(258, 50.8), module,
                                               _FALLS::KNOB1_4));
    addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 50.8), module,
                                               _FALLS::KNOB1_5));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 196.4), module,
                                                _FALLS::KNOB2_1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(141, 202), module,
                                               _FALLS::KNOB2_2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 152), module,
                                               _FALLS::KNOB2_3));
    addParam(createParamCentered<Rogan1PWhite>(Vec(258, 152), module,
                                               _FALLS::KNOB2_4));
    addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 152), module,
                                               _FALLS::KNOB2_5));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 297.2), module,
                                                _FALLS::KNOB3_1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(141, 303.2), module,
                                               _FALLS::KNOB3_2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 253.3), module,
                                               _FALLS::KNOB3_3));
    addParam(createParamCentered<Rogan1PWhite>(Vec(258, 253.3), module,
                                               _FALLS::KNOB3_4));
    addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 253.3), module,
                                               _FALLS::KNOB3_5));
    /* SWITCHES */
    addParam(
        createParamCentered<CKSS>((Vec(346.9, 49)), module, _FALLS::SWITCH1));
    addParam(createParamCentered<CKSS>((Vec(346.9, 151.8)), module,
                                       _FALLS::SWITCH2));
    addParam(
        createParamCentered<CKSS>((Vec(346.9, 253)), module, _FALLS::SWITCH3));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 50.6), module,
                                                   _FALLS::CV1_1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 50.6), module,
                                                   _FALLS::CV1_2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 103.4), module,
                                                   _FALLS::CV1_3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 88.9), module,
                                                   _FALLS::CV1_4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 88.9), module,
                                                   _FALLS::CV1_5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 88.9), module,
                                                   _FALLS::CV1_6));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 151.8), module,
                                                   _FALLS::CV2_1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 151.8), module,
                                                   _FALLS::CV2_2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 204.7), module,
                                                   _FALLS::CV2_3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 190.2), module,
                                                   _FALLS::CV2_4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 190.2), module,
                                                   _FALLS::CV2_5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 190.2), module,
                                                   _FALLS::CV2_6));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 253), module,
                                                   _FALLS::CV3_1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 253), module,
                                                   _FALLS::CV3_2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 305.9), module,
                                                   _FALLS::CV3_3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 291.4), module,
                                                   _FALLS::CV3_4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 291.4), module,
                                                   _FALLS::CV3_5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 291.4), module,
                                                   _FALLS::CV3_6));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 88.9), module,
                                                     _FALLS::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 190.2), module,
                                                     _FALLS::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 291.4), module,
                                                     _FALLS::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(181, 338.1), module,
                                                     _FALLS::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(236.4, 338.1), module,
                                                     _FALLS::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(291.4, 338.1), module,
                                                     _FALLS::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 338.1), module,
                                                     _FALLS::OUT7));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(
        Vec(109.3, 63.8), module, _FALLS::LED1_1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(181, 113.8), module, _FALLS::LED1_2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(236.2, 113.8), module, _FALLS::LED1_3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(291.4, 113.8), module, _FALLS::LED1_4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(346.9, 113.8), module, _FALLS::LED1_5));

    addChild(createLightCentered<MediumLight<WhiteLight>>(
        Vec(109.3, 166.5), module, _FALLS::LED2_1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(181, 214.3), module, _FALLS::LED2_2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(236.2, 214.3), module, _FALLS::LED2_3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(291.4, 214.3), module, _FALLS::LED2_4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(346.9, 214.3), module, _FALLS::LED2_5));

    addChild(createLightCentered<MediumLight<WhiteLight>>(
        Vec(109.3, 267.5), module, _FALLS::LED3_1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(181, 315.5), module, _FALLS::LED3_2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(236.2, 315.5), module, _FALLS::LED3_2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(291.4, 315.5), module, _FALLS::LED3_2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(
        Vec(346.9, 315.5), module, _FALLS::LED3_2));
  }
};

Model *model_FALLS = createModel<_FALLS, _FALLSWidget>("FALLS");
