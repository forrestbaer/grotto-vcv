/*
 * Grotto GLYPH - 3x 1->2 switches (audio/CV).
 *
 * B output is normalled to the next input for sections one and two.
 * Input one is normalled to 10 V when nothing is patched.
 */
#include "plugin.hpp"

struct _GLYPH : Module {
  enum Params {
    TRIG_BTN1,
    TRIG_BTN2,
    TRIG_BTN3,
    PARAMS_LEN
  };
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

  static constexpr int NUM_SECTIONS = 3;

  // false selects A, true selects B.
  uint8_t state[NUM_SECTIONS][PORT_MAX_CHANNELS] = {};
  dsp::SchmittTrigger trigger[NUM_SECTIONS][PORT_MAX_CHANNELS];
  dsp::SchmittTrigger buttonTrigger[NUM_SECTIONS];
  dsp::PulseGenerator triggerPulse[NUM_SECTIONS];
  int prevChannels[NUM_SECTIONS] = {};

  _GLYPH() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configButton(TRIG_BTN1, "Manual Switch");
    configButton(TRIG_BTN2, "Manual Switch");
    configButton(TRIG_BTN3, "Manual Switch");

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
    configLight(LED_OUT2B, "2B Active");
    configLight(LED_TRIG3, "Trigger");
    configLight(LED_OUT3A, "3A Active");
    configLight(LED_OUT3B, "3B Active");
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
      int inIdx = s * 2;
      int trigIdx = inIdx + 1;
      int outAIdx = s * 2;
      int outBIdx = outAIdx + 1;

      bool normalled = (s > 0) && !inputs[inIdx].isConnected();

      int sourceChannels = 1;
      if (normalled) {
        sourceChannels = outputs[outAIdx - 1].getChannels();
      } else if (inputs[inIdx].isConnected()) {
        sourceChannels = inputs[inIdx].getChannels();
      }
      sourceChannels = clamp(sourceChannels, 1, PORT_MAX_CHANNELS);

      int channels = std::max(sourceChannels, inputs[trigIdx].getChannels());
      channels = clamp(channels, 1, PORT_MAX_CHANNELS);

      for (int c = std::max(1, prevChannels[s]); c < channels; c++) {
        state[s][c] = state[s][0];
        trigger[s][c] = trigger[s][0];
      }
      prevChannels[s] = channels;

      bool triggered = false;
      bool buttonTriggered = buttonTrigger[s].process(params[TRIG_BTN1 + s].getValue(), 0.1f, 0.5f);
      for (int c = 0; c < channels; c++) {
        bool inputTriggered = trigger[s][c].process(inputs[trigIdx].getPolyVoltage(c), 0.1f, 1.f);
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
          in = outputs[outAIdx - 1].getPolyVoltage(c);
        else if (s == 0 && !inputs[inIdx].isConnected())
          in = 10.f;
        else
          in = inputs[inIdx].getPolyVoltage(c);
        bool toB = state[s][c] != 0;
        outputs[outAIdx].setVoltage(toB ? 0.f : in, c);
        outputs[outBIdx].setVoltage(toB ? in : 0.f, c);
      }
      outputs[outAIdx].setChannels(channels);
      outputs[outBIdx].setChannels(channels);

      bool trigHigh = triggerPulse[s].process(args.sampleTime);
      bool toB = state[s][0] != 0;
      lights[s * 3 + 0].setBrightness(trigHigh ? 1.f : 0.f);
      lights[s * 3 + 1].setBrightness(toB ? 0.f : 1.f);
      lights[s * 3 + 2].setBrightness(toB ? 1.f : 0.f);
    }
  }
};

struct _GLYPHWidget : ModuleWidget {
  _GLYPHWidget(_GLYPH *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/GLYPH.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* BUTTONS */
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(15.3, 79.7), module, _GLYPH::TRIG_BTN1, _GLYPH::LED_TRIG1));
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(15.3, 190), module, _GLYPH::TRIG_BTN2, _GLYPH::LED_TRIG2));
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(15.3, 300.4), module, _GLYPH::TRIG_BTN3, _GLYPH::LED_TRIG3));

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
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 73), module, _GLYPH::LED_OUT1A));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 85), module, _GLYPH::LED_OUT1B));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 183), module, _GLYPH::LED_OUT2A));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 195), module, _GLYPH::LED_OUT2B));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 295), module, _GLYPH::LED_OUT3A));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(44.7, 308), module, _GLYPH::LED_OUT3B));
  }
};

Model *model_GLYPH = createModel<_GLYPH, _GLYPHWidget>("GLYPH");
