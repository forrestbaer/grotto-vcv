#include "plugin.hpp"

struct _BASIN : Module {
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
    KNOB10,
    KNOB11,
    KNOB12,
    KNOB13,
    SWITCH1,
    SWITCH2,
    SWITCH3,
    SWITCH4,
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
    CV12,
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
    OUT8,
    OUT9,
    OUT10,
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
    LED9,
    LED10,
    LIGHTS_LEN
  };

  _BASIN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2, 0.f, 1.f, 0.f, "");
    configParam(KNOB3, 0.f, 1.f, 0.f, "");
    configParam(KNOB4, 0.f, 1.f, 0.f, "");
    configParam(KNOB5, 0.f, 1.f, 0.f, "");
    configParam(KNOB6, 0.f, 1.f, 0.f, "");
    configParam(KNOB7, 0.f, 1.f, 0.f, "");
    configParam(KNOB8, 0.f, 1.f, 0.f, "");
    configParam(KNOB9, 0.f, 1.f, 0.f, "");
    configParam(KNOB10, 0.f, 1.f, 0.f, "");
    configParam(KNOB11, 0.f, 1.f, 0.f, "");
    configParam(KNOB12, 0.f, 1.f, 0.f, "");
    configParam(KNOB13, 0.f, 1.f, 0.f, "");

    configSwitch(SWITCH1, 0.0, 2.0, 1.0, "State", {"state0", "state1", "state2"});
    configSwitch(SWITCH2, 0.0, 2.0, 1.0, "State", {"state0", "state1", "state2"});
    configSwitch(SWITCH3, 0.0, 2.0, 1.0, "State", {"state0", "state1", "state2"});
    configSwitch(SWITCH4, 0.0, 2.0, 1.0, "State", {"state0", "state1", "state2"});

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
    configInput(CV12, "");

    configOutput(OUT1, "");
    configOutput(OUT2, "");
    configOutput(OUT3, "");
    configOutput(OUT4, "");
    configOutput(OUT5, "");
    configOutput(OUT6, "");
    configOutput(OUT7, "");
    configOutput(OUT8, "");
    configOutput(OUT9, "");
    configOutput(OUT10, "");

    configLight(LED1, "");
    configLight(LED2, "");
    configLight(LED3, "");
    configLight(LED4, "");
    configLight(LED5, "");
    configLight(LED6, "");
    configLight(LED7, "");
    configLight(LED8, "");
    configLight(LED9, "");
    configLight(LED10, "");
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

struct _BASINWidget : ModuleWidget {
  _BASINWidget(_BASIN *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/BASIN.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan2PWhite>(Vec(57.2, 73.9), module, _BASIN::KNOB1));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(38.2, 133.6), module, _BASIN::KNOB2));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(117.7, 119.8), module, _BASIN::KNOB3));

    addParam(createParamCentered<Rogan2PWhite>(Vec(274.6, 73.9), module, _BASIN::KNOB4));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(293.6, 133.6), module, _BASIN::KNOB5));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(212.3, 119.8), module, _BASIN::KNOB6));

    addParam(createParamCentered<Rogan2PWhite>(Vec(57.2, 306.1), module, _BASIN::KNOB7));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(38.2, 246.4), module, _BASIN::KNOB8));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(117.7, 260.6), module, _BASIN::KNOB9));

    addParam(createParamCentered<Rogan2PWhite>(Vec(274.6, 306.1), module, _BASIN::KNOB10));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(293.6, 246.4), module, _BASIN::KNOB11));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(212.3, 260.6), module, _BASIN::KNOB12));

    addParam(createParamCentered<Rogan5PSGray>(Vec(165, 190), module, _BASIN::KNOB13));

    /* SWITCHES */
    addParam(createParamCentered<CKSSThree>((Vec(79.3, 111.9)), module, _BASIN::SWITCH1));
    addParam(createParamCentered<CKSSThree>((Vec(252.6, 111.9)), module, _BASIN::SWITCH2));
    addParam(createParamCentered<CKSSThree>((Vec(79.3, 266)), module, _BASIN::SWITCH3));
    addParam(createParamCentered<CKSSThree>((Vec(252.6, 266)), module, _BASIN::SWITCH4));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.9, 48), module, _BASIN::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(149.4, 88), module, _BASIN::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(180.6, 88), module, _BASIN::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(228.1, 48), module, _BASIN::CV4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(86, 155.3), module, _BASIN::CV5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(245.8, 155.3), module, _BASIN::CV6));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(86, 224.7), module, _BASIN::CV7));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(245.8, 224.7), module, _BASIN::CV8));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.9, 332), module, _BASIN::CV9));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(149.4, 292), module, _BASIN::CV10));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(180.6, 292), module, _BASIN::CV11));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(228.1, 332), module, _BASIN::CV12));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(133.4, 48), module, _BASIN::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(196.6, 48), module, _BASIN::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(165, 139.3), module, _BASIN::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(55.4, 190), module, _BASIN::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(122.2, 190), module, _BASIN::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(207.8, 190), module, _BASIN::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(274.6, 190), module, _BASIN::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(165, 240.7), module, _BASIN::OUT8));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(133.4, 332), module, _BASIN::OUT9));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(196.6, 332), module, _BASIN::OUT10));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(117.7, 73.9), module, _BASIN::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(212.3, 73.9), module, _BASIN::LED2));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(134.1, 159.1), module, _BASIN::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(195.9, 159.1), module, _BASIN::LED4));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(86, 190), module, _BASIN::LED5));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(238.7, 190), module, _BASIN::LED6));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(134.1, 220.9), module, _BASIN::LED7));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(195.9, 220.9), module, _BASIN::LED8));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(117.7, 306.1), module, _BASIN::LED9));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(212.3, 306.1), module, _BASIN::LED10));
  }
};

Model *model_BASIN = createModel<_BASIN, _BASINWidget>("BASIN");
