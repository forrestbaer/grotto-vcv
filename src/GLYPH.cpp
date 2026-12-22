#include "plugin.hpp"

struct _GLYPH : Module {
  enum Inputs {
    CV1,
    CV2,
    CV3,
    CV4,
    CV5,
    CV6,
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

  _GLYPH() {
    config(0, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configInput(CV1, "");
    configInput(CV2, "");
    configInput(CV3, "");
    configInput(CV4, "");
    configInput(CV5, "");
    configInput(CV6, "");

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

struct _GLYPHWidget : ModuleWidget {
  _GLYPHWidget(_GLYPH *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/GLYPH.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 52), module, _GLYPH::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 107.3), module, _GLYPH::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 162.5), module, _GLYPH::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 217.7), module, _GLYPH::CV4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 272.9), module, _GLYPH::CV5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 328.1), module, _GLYPH::CV6));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 52), module, _GLYPH::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 107.3), module, _GLYPH::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 134.8), module, _GLYPH::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 162.5), module, _GLYPH::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 217.7), module, _GLYPH::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 245.2), module, _GLYPH::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 272.9), module, _GLYPH::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 328.1), module, _GLYPH::OUT8));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(15.3, 79.7), module, _GLYPH::LED1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 79.7), module, _GLYPH::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(15.3, 134.8), module, _GLYPH::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(44.7, 190), module, _GLYPH::LED4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(15.3, 190), module, _GLYPH::LED5));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(15.3, 245.2), module, _GLYPH::LED6));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(15.3, 300.4), module, _GLYPH::LED7));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 300.4), module, _GLYPH::LED8));
  }
};

Model *model_GLYPH = createModel<_GLYPH, _GLYPHWidget>("GLYPH");
