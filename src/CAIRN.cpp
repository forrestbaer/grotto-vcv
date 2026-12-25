/*
 * Grotto CAIRN - 8 stage shift register.
 */
#include "plugin.hpp"

struct _CAIRN : Module {
  enum Inputs {
    CLOCK,
    DATA,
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
    STEPPED,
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

  uint8_t state[PORT_MAX_CHANNELS] = {};
  dsp::SchmittTrigger clockTrigger[PORT_MAX_CHANNELS];
  // Precomputed bipolar 8-bit DAC values: bit i has an exponential weight of 2^i.
  float steppedTable[256] = {};

  _CAIRN() {
    config(0, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configInput(CLOCK, "CLOCK");
    configInput(DATA, "DATA");

    configOutput(OUT1, "Data 1");
    configOutput(OUT2, "Data 2");
    configOutput(OUT3, "Data 3");
    configOutput(OUT4, "Data 4");
    configOutput(OUT5, "Data 5");
    configOutput(OUT6, "Data 6");
    configOutput(OUT7, "Data 7");
    configOutput(OUT8, "Data 8");
    configOutput(STEPPED, "Stepped");

    configLight(LED1, "Data 1");
    configLight(LED2, "Data 2");
    configLight(LED3, "Data 3");
    configLight(LED4, "Data 4");
    configLight(LED5, "Data 5");
    configLight(LED6, "Data 6");
    configLight(LED7, "Data 7");
    configLight(LED8, "Data 8");

    for (int s = 0; s < 256; s++) {
      steppedTable[s] = -5.f + 10.f * (float)s / 255.f;
    }
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
      state[c] = 0;
      clockTrigger[c].reset();
    }
  }

  void process(const ProcessArgs &args) override {
    int channels = 1;
    channels = std::max(channels, inputs[CLOCK].getChannels());
    channels = std::max(channels, inputs[DATA].getChannels());
    channels = std::min(channels, PORT_MAX_CHANNELS);

    for (int c = 0; c < channels; c++) {
      if (clockTrigger[c].process(inputs[CLOCK].getVoltage(c), 0.1f, 1.f)) {
        uint8_t dataBit = inputs[DATA].getVoltage(c) > 1.f ? 1 : 0;
        state[c] = (uint8_t)(((state[c] << 1) | dataBit) & 0xFF);
      }
    }

    for (int i = 0; i < STEPPED; i++) {
      outputs[i].setChannels(channels);
      for (int c = 0; c < channels; c++) {
        outputs[i].setVoltage(((state[c] >> i) & 1) ? 10.f : 0.f, c);
      }
    }

    outputs[STEPPED].setChannels(channels);
    for (int c = 0; c < channels; c++) {
      outputs[STEPPED].setVoltage(steppedTable[state[c]], c);
    }

    for (int i = 0; i < LIGHTS_LEN; i++) {
      lights[i].setBrightness(((state[0] >> i) & 1) ? 1.f : 0.f);
    }
  }
};

struct _CAIRNWidget : ModuleWidget {
  _CAIRNWidget(_CAIRN *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/CAIRN.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 48), module, _CAIRN::CLOCK));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 81.7), module, _CAIRN::DATA));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 170.3), module, _CAIRN::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 194), module, _CAIRN::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 217.7), module, _CAIRN::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 241.4), module, _CAIRN::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 265.1), module, _CAIRN::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 288.8), module, _CAIRN::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 312.5), module, _CAIRN::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 336.2), module, _CAIRN::OUT8));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 115.3), module, _CAIRN::STEPPED));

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
