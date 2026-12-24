/*
 * Grotto DRIPS
 */
#include "plugin.hpp"

struct _DRIPS : Module {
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
    LED11,
    LED12,
    LIGHTS_LEN
  };

  _DRIPS() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2, 0.f, 1.f, 0.f, "");

    configInput(CV1, "");
    configInput(CV2, "");
    configInput(CV3, "");
    configInput(CV4, "");
    configInput(CV5, "");

    configOutput(OUT1, "");
    configOutput(OUT2, "");
    configOutput(OUT3, "");
    configOutput(OUT4, "");
    configOutput(OUT5, "");
    configOutput(OUT6, "");
    configOutput(OUT7, "");
    configOutput(OUT8, "");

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
    configLight(LED11, "");
    configLight(LED12, "");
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

struct _DRIPSWidget : ModuleWidget {
  _DRIPSWidget(_DRIPS *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/DRIPS.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PWhite>(Vec(75, 95.4), module, _DRIPS::KNOB1));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(75, 294.4), module, _DRIPS::KNOB2));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(20.3, 91.1), module, _DRIPS::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(129.8, 91.1), module, _DRIPS::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(23.6, 343.7), module, _DRIPS::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(124.9, 343.7), module, _DRIPS::CV4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(75, 45), module, _DRIPS::CV5));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(20.3, 157), module, _DRIPS::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(54.8, 142.3), module, _DRIPS::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(20.3, 216.9), module, _DRIPS::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(54.8, 202.2), module, _DRIPS::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(95.3, 142.3), module, _DRIPS::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(129.7, 157), module, _DRIPS::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(95.3, 202.2), module, _DRIPS::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(129.7, 216.9), module, _DRIPS::OUT8));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.2, 184.9), module, _DRIPS::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(54.8, 170.3), module, _DRIPS::LED2));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.2, 244.8), module, _DRIPS::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(54.8, 230.4), module, _DRIPS::LED4));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(95.3, 170.3), module, _DRIPS::LED5));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 184.9), module, _DRIPS::LED6));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(95.3, 230.4), module, _DRIPS::LED7));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 244.8), module, _DRIPS::LED8));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.3, 110.8), module, _DRIPS::LED9));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 110.8), module, _DRIPS::LED10));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(14.6, 323.1), module, _DRIPS::LED11));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(133.9, 323.1), module, _DRIPS::LED12));
  }
};

Model *model_DRIPS = createModel<_DRIPS, _DRIPSWidget>("DRIPS");
