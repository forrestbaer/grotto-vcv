/*
 * Grotto GLYPH - 3x 1->2 switches (audio/CV).
 *
 * B output is normalled to the next input for sections one and two.
 * Input one is normalled to 10 V when nothing is patched.
 */
#include "plugin.hpp"

struct _GLYPH : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    SECTION1_BUTTON,
    SECTION2_BUTTON,
    SECTION3_BUTTON,
    PARAMS_LEN
  };
  enum Inputs {
    SECTION1_INPUT,
    SECTION1_TRIGGER_INPUT,
    SECTION2_INPUT,
    SECTION2_TRIGGER_INPUT,
    SECTION3_INPUT,
    SECTION3_TRIGGER_INPUT,
    INPUTS_LEN
  };
  enum Outputs {
    SECTION1_A_OUT,
    SECTION1_B_OUT,
    SECTION2_A_OUT,
    SECTION2_B_OUT,
    SECTION3_A_OUT,
    SECTION3_B_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    SECTION1_TRIGGER_LIGHT,
    SECTION1_A_LIGHT,
    SECTION1_B_LIGHT,
    SECTION2_TRIGGER_LIGHT,
    SECTION2_A_LIGHT,
    SECTION2_B_LIGHT,
    SECTION3_TRIGGER_LIGHT,
    SECTION3_A_LIGHT,
    SECTION3_B_LIGHT,
    LIGHTS_LEN
  };

  static constexpr int NUM_SECTIONS = 3;

  // Section-indexed views of the control IDs.
  static const int BUTTON_PARAM[NUM_SECTIONS];
  static const int SOURCE_INPUT[NUM_SECTIONS];
  static const int TRIGGER_INPUT[NUM_SECTIONS];
  static const int OUTPUT_A[NUM_SECTIONS];
  static const int OUTPUT_B[NUM_SECTIONS];
  static const int TRIGGER_LIGHT[NUM_SECTIONS];
  static const int OUTPUT_A_LIGHT[NUM_SECTIONS];
  static const int OUTPUT_B_LIGHT[NUM_SECTIONS];

  // false selects A, true selects B.
  uint8_t state[NUM_SECTIONS][PORT_MAX_CHANNELS] = {};
  dsp::SchmittTrigger trigger[NUM_SECTIONS][PORT_MAX_CHANNELS];
  dsp::SchmittTrigger buttonTrigger[NUM_SECTIONS];
  dsp::PulseGenerator triggerPulse[NUM_SECTIONS];
  int prevChannels[NUM_SECTIONS] = {};

  _GLYPH() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configButton(SECTION1_BUTTON, "Manual Switch");
    configButton(SECTION2_BUTTON, "Manual Switch");
    configButton(SECTION3_BUTTON, "Manual Switch");

    configInput(SECTION1_INPUT, "Source 1");
    configInput(SECTION1_TRIGGER_INPUT, "Switch 1");
    configInput(SECTION2_INPUT, "Source 2");
    configInput(SECTION2_TRIGGER_INPUT, "Switch 2");
    configInput(SECTION3_INPUT, "Source 3");
    configInput(SECTION3_TRIGGER_INPUT, "Switch 3");

    configOutput(SECTION1_A_OUT, "1 A");
    configOutput(SECTION1_B_OUT, "1 B");
    configOutput(SECTION2_A_OUT, "2 A");
    configOutput(SECTION2_B_OUT, "2 B");
    configOutput(SECTION3_A_OUT, "3 A");
    configOutput(SECTION3_B_OUT, "3 B");

    configLight(SECTION1_TRIGGER_LIGHT, "Trigger");
    configLight(SECTION1_A_LIGHT, "1A Active");
    configLight(SECTION1_B_LIGHT, "1B Active");
    configLight(SECTION2_TRIGGER_LIGHT, "Trigger");
    configLight(SECTION2_A_LIGHT, "2A Active");
    configLight(SECTION2_B_LIGHT, "2B Active");
    configLight(SECTION3_TRIGGER_LIGHT, "Trigger");
    configLight(SECTION3_A_LIGHT, "3A Active");
    configLight(SECTION3_B_LIGHT, "3B Active");
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    for (int s = 0; s < NUM_SECTIONS; s++) {
      prevChannels[s] = 0;
      triggerPulse[s].reset();
      buttonTrigger[s].reset();
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        state[s][c] = 0;
        trigger[s][c].reset();
      }
    }
  }

  void process(const ProcessArgs &args) override {
    for (int s = 0; s < NUM_SECTIONS; s++) {
      bool normalled = (s > 0) && !inputs[SOURCE_INPUT[s]].isConnected();

      int sourceChannels = 1;
      if (normalled) {
        sourceChannels = outputs[OUTPUT_B[s - 1]].getChannels();
      } else if (inputs[SOURCE_INPUT[s]].isConnected()) {
        sourceChannels = inputs[SOURCE_INPUT[s]].getChannels();
      }
      sourceChannels = clamp(sourceChannels, 1, PORT_MAX_CHANNELS);

      int channels = std::max(sourceChannels, inputs[TRIGGER_INPUT[s]].getChannels());
      channels = clamp(channels, 1, PORT_MAX_CHANNELS);

      for (int c = std::max(1, prevChannels[s]); c < channels; c++) {
        state[s][c] = state[s][0];
        trigger[s][c] = trigger[s][0];
      }
      prevChannels[s] = channels;

      bool triggered = false;
      bool buttonTriggered = buttonTrigger[s].process(params[BUTTON_PARAM[s]].getValue(), 0.1f, 0.5f);
      for (int c = 0; c < channels; c++) {
        bool inputTriggered = trigger[s][c].process(inputs[TRIGGER_INPUT[s]].getPolyVoltage(c), 0.1f, 1.f);
        if (inputTriggered || buttonTriggered) {
          state[s][c] ^= 1;
          triggered = true;
        }
      }
      if (triggered)
        triggerPulse[s].trigger(0.1f);

      for (int c = 0; c < channels; c++) {
        float in;
        if (normalled)
          in = outputs[OUTPUT_B[s - 1]].getPolyVoltage(c);
        else if (s == 0 && !inputs[SOURCE_INPUT[s]].isConnected())
          in = 10.f;
        else
          in = inputs[SOURCE_INPUT[s]].getPolyVoltage(c);
        bool toB = state[s][c] != 0;
        outputs[OUTPUT_A[s]].setVoltage(toB ? 0.f : in, c);
        outputs[OUTPUT_B[s]].setVoltage(toB ? in : 0.f, c);
      }
      outputs[OUTPUT_A[s]].setChannels(channels);
      outputs[OUTPUT_B[s]].setChannels(channels);

      bool trigHigh = triggerPulse[s].process(args.sampleTime);
      bool toB = state[s][0] != 0;
      lights[TRIGGER_LIGHT[s]].setBrightness(trigHigh ? 1.f : 0.f);
      lights[OUTPUT_A_LIGHT[s]].setBrightness(toB ? 0.f : 1.f);
      lights[OUTPUT_B_LIGHT[s]].setBrightness(toB ? 1.f : 0.f);
    }
  }
};

const int _GLYPH::BUTTON_PARAM[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_BUTTON, _GLYPH::SECTION2_BUTTON, _GLYPH::SECTION3_BUTTON};
const int _GLYPH::SOURCE_INPUT[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_INPUT, _GLYPH::SECTION2_INPUT, _GLYPH::SECTION3_INPUT};
const int _GLYPH::TRIGGER_INPUT[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_TRIGGER_INPUT, _GLYPH::SECTION2_TRIGGER_INPUT, _GLYPH::SECTION3_TRIGGER_INPUT};
const int _GLYPH::OUTPUT_A[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_A_OUT, _GLYPH::SECTION2_A_OUT, _GLYPH::SECTION3_A_OUT};
const int _GLYPH::OUTPUT_B[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_B_OUT, _GLYPH::SECTION2_B_OUT, _GLYPH::SECTION3_B_OUT};
const int _GLYPH::TRIGGER_LIGHT[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_TRIGGER_LIGHT, _GLYPH::SECTION2_TRIGGER_LIGHT, _GLYPH::SECTION3_TRIGGER_LIGHT};
const int _GLYPH::OUTPUT_A_LIGHT[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_A_LIGHT, _GLYPH::SECTION2_A_LIGHT, _GLYPH::SECTION3_A_LIGHT};
const int _GLYPH::OUTPUT_B_LIGHT[_GLYPH::NUM_SECTIONS] = {
    _GLYPH::SECTION1_B_LIGHT, _GLYPH::SECTION2_B_LIGHT, _GLYPH::SECTION3_B_LIGHT};

struct _GLYPHWidget : ModuleWidget {
  _GLYPHWidget(_GLYPH *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/GLYPH.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* BUTTONS */
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(15.3, 79.7), module, _GLYPH::SECTION1_BUTTON, _GLYPH::SECTION1_TRIGGER_LIGHT));
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(15.3, 190), module, _GLYPH::SECTION2_BUTTON, _GLYPH::SECTION2_TRIGGER_LIGHT));
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(15.3, 300.4), module, _GLYPH::SECTION3_BUTTON, _GLYPH::SECTION3_TRIGGER_LIGHT));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 52), module, _GLYPH::SECTION1_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 107.3), module, _GLYPH::SECTION1_TRIGGER_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 162.5), module, _GLYPH::SECTION2_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 217.7), module, _GLYPH::SECTION2_TRIGGER_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 272.9), module, _GLYPH::SECTION3_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(15.3, 328.1), module, _GLYPH::SECTION3_TRIGGER_INPUT));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 52), module, _GLYPH::SECTION1_A_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 107.3), module, _GLYPH::SECTION1_B_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 162.5), module, _GLYPH::SECTION2_A_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 217.7), module, _GLYPH::SECTION2_B_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 272.9), module, _GLYPH::SECTION3_A_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(44.7, 328.1), module, _GLYPH::SECTION3_B_OUT));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 73), module, _GLYPH::SECTION1_A_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 85), module, _GLYPH::SECTION1_B_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 183), module, _GLYPH::SECTION2_A_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 195), module, _GLYPH::SECTION2_B_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 295), module, _GLYPH::SECTION3_A_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 308), module, _GLYPH::SECTION3_B_LIGHT));
  }
};

Model *model_GLYPH = createModel<_GLYPH, _GLYPHWidget>("GLYPH");
