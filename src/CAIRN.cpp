/*
 * Grotto CAIRN - 8 stage shift register.
 */
#include "plugin.hpp"

namespace {

constexpr int CAIRN_STAGES = 8;
constexpr int CAIRN_STATES = 1 << CAIRN_STAGES;
constexpr int CAIRN_STATE_MASK = CAIRN_STATES - 1;

} // namespace

struct _CAIRN : Module {
  enum Inputs {
    CLOCK_IN,
    DATA_IN,
    INPUTS_LEN
  };
  enum Outputs {
    STAGE1_OUT,
    STAGE2_OUT,
    STAGE3_OUT,
    STAGE4_OUT,
    STAGE5_OUT,
    STAGE6_OUT,
    STAGE7_OUT,
    STAGE8_OUT,
    STEPPED_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    STAGE1_LIGHT,
    STAGE2_LIGHT,
    STAGE3_LIGHT,
    STAGE4_LIGHT,
    STAGE5_LIGHT,
    STAGE6_LIGHT,
    STAGE7_LIGHT,
    STAGE8_LIGHT,
    LIGHTS_LEN
  };

  static_assert(STEPPED_OUT == CAIRN_STAGES, "One data output per stage");
  static_assert(LIGHTS_LEN == CAIRN_STAGES, "One light per stage");

  // One shift history per channel: bit 0 is newest, bit 7 is oldest.
  uint8_t state[PORT_MAX_CHANNELS] = {};
  dsp::SchmittTrigger clockTrigger[PORT_MAX_CHANNELS];
  // Bipolar voltage for every possible 8-bit register state.
  float steppedVoltages[CAIRN_STATES] = {};

  _CAIRN() {
    config(0, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configInput(CLOCK_IN, "CLOCK");
    configInput(DATA_IN, "DATA");

    configOutput(STAGE1_OUT, "Data 1");
    configOutput(STAGE2_OUT, "Data 2");
    configOutput(STAGE3_OUT, "Data 3");
    configOutput(STAGE4_OUT, "Data 4");
    configOutput(STAGE5_OUT, "Data 5");
    configOutput(STAGE6_OUT, "Data 6");
    configOutput(STAGE7_OUT, "Data 7");
    configOutput(STAGE8_OUT, "Data 8");
    configOutput(STEPPED_OUT, "Stepped");

    configLight(STAGE1_LIGHT, "Data 1");
    configLight(STAGE2_LIGHT, "Data 2");
    configLight(STAGE3_LIGHT, "Data 3");
    configLight(STAGE4_LIGHT, "Data 4");
    configLight(STAGE5_LIGHT, "Data 5");
    configLight(STAGE6_LIGHT, "Data 6");
    configLight(STAGE7_LIGHT, "Data 7");
    configLight(STAGE8_LIGHT, "Data 8");

    for (int s = 0; s < CAIRN_STATES; s++) {
      steppedVoltages[s] = -5.f + 10.f * (float)s / (CAIRN_STATES - 1);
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
    const int channels = clamp(std::max(inputs[CLOCK_IN].getChannels(), inputs[DATA_IN].getChannels()),
                               1, PORT_MAX_CHANNELS);

    for (int c = 0; c < channels; c++) {
      if (clockTrigger[c].process(inputs[CLOCK_IN].getVoltage(c), 0.1f, 1.f)) {
        const uint8_t dataBit = inputs[DATA_IN].getVoltage(c) > 1.f ? 1 : 0;
        state[c] = (uint8_t)(((state[c] << 1) | dataBit) & CAIRN_STATE_MASK);
      }
    }

    // Outputs expose the register bits from newest (bit 0) to oldest (bit 7).
    for (int stage = 0; stage < CAIRN_STAGES; stage++) {
      outputs[stage].setChannels(channels);
      for (int c = 0; c < channels; c++) {
        outputs[stage].setVoltage(((state[c] >> stage) & 1) ? 10.f : 0.f, c);
      }
    }

    outputs[STEPPED_OUT].setChannels(channels);
    for (int c = 0; c < channels; c++) {
      outputs[STEPPED_OUT].setVoltage(steppedVoltages[state[c]], c);
    }

    // The panel LEDs mirror channel 1 only.
    for (int stage = 0; stage < CAIRN_STAGES; stage++) {
      lights[stage].setBrightness(((state[0] >> stage) & 1) ? 1.f : 0.f);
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
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 115.3), module, _CAIRN::CLOCK_IN));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(22.5, 81.7), module, _CAIRN::DATA_IN));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 170.3), module, _CAIRN::STAGE1_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 194), module, _CAIRN::STAGE2_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 217.7), module, _CAIRN::STAGE3_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 241.4), module, _CAIRN::STAGE4_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 265.1), module, _CAIRN::STAGE5_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 288.8), module, _CAIRN::STAGE6_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(28.8, 312.5), module, _CAIRN::STAGE7_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(16.9, 336.2), module, _CAIRN::STAGE8_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(22.5, 48), module, _CAIRN::STEPPED_OUT));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 185.2), module, _CAIRN::STAGE1_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 179.2), module, _CAIRN::STAGE2_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 232.6), module, _CAIRN::STAGE3_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 226.6), module, _CAIRN::STAGE4_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 280), module, _CAIRN::STAGE5_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 274), module, _CAIRN::STAGE6_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(37.6, 327.4), module, _CAIRN::STAGE7_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(8.1, 321.4), module, _CAIRN::STAGE8_LIGHT));
  }
};

Model *model_CAIRN = createModel<_CAIRN, _CAIRNWidget>("CAIRN");
