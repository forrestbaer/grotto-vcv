#include "plugin.hpp"

struct _LICHEN : Module {
  enum Params {
    KNOB1,
    KNOB2,
    KNOB3,
    PARAMS_LEN
  };
  enum Inputs {
    CV1,
    CV2,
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
    LED11,
    LED12,
    LIGHTS_LEN
  };

  _LICHEN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB1, 0.f, 1.f, 0.f, "");
    configParam(KNOB2, 0.f, 1.f, 0.f, "");

    configInput(CV1, "");
    configInput(CV2, "");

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

struct _LICHENWidget : ModuleWidget {
  _LICHENWidget(_LICHEN *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/LICHEN.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PWhite>(Vec(58.8, 128.3), module, _LICHEN::KNOB1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(125.6, 219.8), module, _LICHEN::KNOB2));
    addParam(createParamCentered<Rogan6PSWhite>(Vec(75, 301.4), module, _LICHEN::KNOB3));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(25.4, 221.6), module, _LICHEN::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(125.6, 54.2), module, _LICHEN::CV2));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 54.2), module, _LICHEN::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(58.8, 72.8), module, _LICHEN::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 90.8), module, _LICHEN::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(125.7, 110.3), module, _LICHEN::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 109.3), module, _LICHEN::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 146.3), module, _LICHEN::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(125.7, 164.6), module, _LICHEN::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 164.6), module, _LICHEN::OUT8));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(58.8, 183.1), module, _LICHEN::OUT9));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 201.4), module, _LICHEN::OUT10));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(58.8, 49.7), module, _LICHEN::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(92.3, 64.1), module, _LICHEN::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(125.7, 85.5), module, _LICHEN::LED3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(25.4, 85.5), module, _LICHEN::LED4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(58.8, 101.1), module, _LICHEN::LED5));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(92.3, 117.7), module, _LICHEN::LED6));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(125.7, 137), module, _LICHEN::LED7));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(25.4, 137), module, _LICHEN::LED8));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(58.8, 156.3), module, _LICHEN::LED9));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(92.3, 172.9), module, _LICHEN::LED10));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(125.7, 191.3), module, _LICHEN::LED11));
    addChild(createLightCentered<LargeLight<WhiteLight>>(Vec(52.7, 245), module, _LICHEN::LED12));
  }
};

Model *model_LICHEN = createModel<_LICHEN, _LICHENWidget>("LICHEN");
