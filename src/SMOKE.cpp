/*
 * Grotto SMOKE -
 */
#include "plugin.hpp"

struct _SMOKE : Module {
  enum Params {
    KNOB1,
    KNOB2,
    KNOB3,
    KNOB4,
    KNOB5,
    SLIDER1,
    SLIDER2,
    SLIDER3,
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
    OUT7,
    OUT8,
    OUT9,
    OUT10,
    OUT11,
    OUT12,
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
    SLIDER1LIGHT,
    SLIDER2LIGHT,
    SLIDER3LIGHT,
    LIGHTS_LEN
  };

  _SMOKE() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2, 0.f, 1.f, 0.f, "");
    configParam(KNOB3, 0.f, 1.f, 0.f, "");
    configParam(KNOB4, 0.f, 1.f, 0.f, "");
    configParam(KNOB5, 0.f, 1.f, 0.f, "");
    configParam(SLIDER1, 0.f, 1.f, 0.f, "");
    configParam(SLIDER2, 0.f, 1.f, 0.f, "");
    configParam(SLIDER3, 0.f, 1.f, 0.f, "");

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
    configOutput(OUT7, "");
    configOutput(OUT8, "");
    configOutput(OUT9, "");
    configOutput(OUT10, "");
    configOutput(OUT11, "");
    configOutput(OUT12, "");

    configLight(LED1, "");
    configLight(LED2, "");
    configLight(LED3, "");
    configLight(LED4, "");
    configLight(LED5, "");
    configLight(LED6, "");
    configLight(LED7, "");
    configLight(LED8, "");
    configLight(SLIDER1LIGHT, "");
    configLight(SLIDER2LIGHT, "");
    configLight(SLIDER3LIGHT, "");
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
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 45.9), module, _SMOKE::KNOB1));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 112), module, _SMOKE::KNOB2));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 178.2), module, _SMOKE::KNOB3));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 244.3), module, _SMOKE::KNOB4));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(148.9, 310.4), module, _SMOKE::KNOB5));
    addParam(createLightParam<VCVLightSlider<WhiteLight>>(Vec(11, 81.8), module, _SMOKE::SLIDER1, _SMOKE::SLIDER1LIGHT));
    addParam(createLightParam<VCVLightSlider<WhiteLight>>(Vec(43.2, 81.8), module, _SMOKE::SLIDER2, _SMOKE::SLIDER2LIGHT));
    addParam(createLightParam<VCVLightSlider<WhiteLight>>(Vec(75.3, 81.8), module, _SMOKE::SLIDER3, _SMOKE::SLIDER3LIGHT));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(21.2, 344), module, _SMOKE::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(53.2, 344), module, _SMOKE::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.2, 344), module, _SMOKE::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 79.4), module, _SMOKE::CV4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 145.6), module, _SMOKE::CV5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 211.7), module, _SMOKE::CV6));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 277.8), module, _SMOKE::CV7));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(122.6, 344), module, _SMOKE::CV8));

    addInput(createInputCentered<ThemedPJ301MPort>(Vec(21, 55.9), module, _SMOKE::CV9));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(53.2, 55.9), module, _SMOKE::CV10));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.3, 55.9), module, _SMOKE::CV11));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(21.2, 203.2), module, _SMOKE::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(21.2, 243.4), module, _SMOKE::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(21.2, 276.9), module, _SMOKE::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(21.2, 310.4), module, _SMOKE::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(53.2, 203.2), module, _SMOKE::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(53.2, 243.4), module, _SMOKE::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(53.2, 276.9), module, _SMOKE::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(53.2, 310.4), module, _SMOKE::OUT8));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(85.2, 203.2), module, _SMOKE::OUT9));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(85.2, 243.4), module, _SMOKE::OUT10));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(85.2, 276.9), module, _SMOKE::OUT11));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(85.2, 310.4), module, _SMOKE::OUT12));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(21.2, 176.5), module, _SMOKE::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(53.2, 176.5), module, _SMOKE::LED2));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(85.2, 176.5), module, _SMOKE::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 79.4), module, _SMOKE::LED4));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 145.6), module, _SMOKE::LED5));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 211.7), module, _SMOKE::LED6));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 277.8), module, _SMOKE::LED7));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(148.9, 344), module, _SMOKE::LED8));
  }
};

Model *model_SMOKE = createModel<_SMOKE, _SMOKEWidget>("SMOKE");
