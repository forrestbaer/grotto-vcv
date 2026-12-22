/*
 * Grotto - GLYPH
 * 3x 1->2 Switches (audio/CV) with B Output normalled
 * to next input for sections one and two.
 */
#include "plugin.hpp"

struct _GLYPH : Module {
  enum Inputs {
    IN1,
    TRIG1,
    IN2,
    TRIG2,
    IN3,
    TRIG3,
    INPUTS_LEN
  };
  enum Outputs {
    OUT1A,
    OUT1B,
    OUT2A,
    OUT2B,
    OUT3A,
    OUT3B,
    OUTPUTS_LEN
  };
  enum Lights {
    LED_TRIG1,
    LED_OUT1A,
    LED_OUT1B,
    LED_TRIG2,
    LED_OUT2A,
    LED_OUT2B,
    LED_TRIG3,
    LED_OUT3A,
    LED_OUT3B,
    LIGHTS_LEN
  };

  _GLYPH() {
    config(0, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configInput(IN1, "Source 1");
    configInput(TRIG1, "Switch 1");
    configInput(IN2, "Source 2");
    configInput(TRIG2, "Switch 2");
    configInput(IN3, "Source 3");
    configInput(TRIG3, "Switch 3");

    configOutput(OUT1A, "1 A");
    configOutput(OUT1B, "1 B");
    configOutput(OUT2A, "2 A");
    configOutput(OUT2B, "2 B");
    configOutput(OUT3A, "3 A");
    configOutput(OUT3B, "3 B");

    configLight(LED_TRIG1, "Trigger");
    configLight(LED_OUT1A, "1A Active");
    configLight(LED_OUT1B, "1B Active");
    configLight(LED_TRIG2, "Trigger");
    configLight(LED_OUT2A, "2A Active");
    configLight(LED_OUT2A, "2B Active");
    configLight(LED_TRIG3, "Trigger");
    configLight(LED_OUT3A, "3A Active");
    configLight(LED_OUT3B, "3B Active");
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
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 52), module, _GLYPH::IN1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 107.3), module, _GLYPH::TRIG1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 162.5), module, _GLYPH::IN2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 217.7), module, _GLYPH::TRIG2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 272.9), module, _GLYPH::IN3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 328.1), module, _GLYPH::TRIG3));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 52), module, _GLYPH::OUT1A));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 107.3), module, _GLYPH::OUT1B));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 162.5), module, _GLYPH::OUT2A));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 217.7), module, _GLYPH::OUT2B));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 272.9), module, _GLYPH::OUT3A));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 328.1), module, _GLYPH::OUT3B));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(15.3, 79.7), module, _GLYPH::LED_TRIG1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 79.7), module, _GLYPH::LED_OUT1A));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 134.8), module, _GLYPH::LED_OUT1B));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(15.3, 190), module, _GLYPH::LED_TRIG2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 190), module, _GLYPH::LED_OUT2A));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 245.2), module, _GLYPH::LED_OUT2B));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(15.3, 300.4), module, _GLYPH::LED_TRIG3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 300.4), module, _GLYPH::LED_OUT3A));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 355.5), module, _GLYPH::LED_OUT3B));
  }
};

Model *model_GLYPH = createModel<_GLYPH, _GLYPHWidget>("GLYPH");
