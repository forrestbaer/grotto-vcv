#include "plugin.hpp"

struct _CAIRN : Module {
  enum Inputs {
    CV1,
    CV2,
    CV3,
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
    LIGHTS_LEN
  };

  _CAIRN() {
    config(0, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configInput(CV1, "");
    configInput(CV2, "");
    configInput(CV3, "");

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

struct _CAIRNWidget : ModuleWidget {
  _CAIRNWidget(_CAIRN *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/CAIRN.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 48), module, _CAIRN::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 81.7), module, _CAIRN::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 115.3), module, _CAIRN::CV3));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 170.3), module, _CAIRN::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 194), module, _CAIRN::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 217.7), module, _CAIRN::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 241.4), module, _CAIRN::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 265.1), module, _CAIRN::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 288.8), module, _CAIRN::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 312.5), module, _CAIRN::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 336.2), module, _CAIRN::OUT8));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 185.2), module, _CAIRN::LED1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 179.2), module, _CAIRN::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 232.6), module, _CAIRN::LED3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 226.6), module, _CAIRN::LED4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 280), module, _CAIRN::LED5));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 274), module, _CAIRN::LED6));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 327.4), module, _CAIRN::LED7));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 321.4), module, _CAIRN::LED8));
  }
};

Model *model_CAIRN = createModel<_CAIRN, _CAIRNWidget>("CAIRN");
