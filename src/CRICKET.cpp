/*
 * Grotto CRICKET - dual low-pass gate.
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

const grotto::ExponentialRange CUTOFF_RANGE(20.f, 11000.f);

} // namespace

struct _CRICKET : Module {
  enum Params {
    GAIN1,
    DECAY1,
    GAIN2,
    DECAY2,
    PARAMS_LEN
  };
  enum Inputs {
    INPUT1,
    BANG1,
    INPUT2,
    BANG2,
    INPUTS_LEN
  };
  enum Outputs {
    OUT1,
    OUT2,
    OUTPUTS_LEN
  };
  enum Lights {
    LED1,
    LED2,
    LED3,
    LED4,
    LIGHTS_LEN
  };

  static constexpr int NUM_SECTIONS = 2;

  float envelope[NUM_SECTIONS][PORT_MAX_CHANNELS] = {};
  dsp::RCFilter filter[NUM_SECTIONS][PORT_MAX_CHANNELS];
  dsp::SchmittTrigger bangTrigger[NUM_SECTIONS][PORT_MAX_CHANNELS];
  int prevChannels[NUM_SECTIONS] = {};

  _CRICKET() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(GAIN1, 0.f, 2.f, 0.f, "Pre-gain");
    configParam(DECAY1, 0.f, 1.f, 0.f, "Decay");
    configParam(GAIN2, 0.f, 2.f, 0.f, "Pre-gain");
    configParam(DECAY2, 0.f, 1.f, 0.f, "Decay");

    configInput(INPUT1, "Signal");
    configInput(BANG1, "Bang");
    configInput(INPUT2, "Signal");
    configInput(BANG2, "Bang");

    configOutput(OUT1, "Signal");
    configOutput(OUT2, "Signal");

    configLight(LED1, "Signal");
    configLight(LED2, "Decay Envelope");
    configLight(LED3, "Signal");
    configLight(LED4, "Decay Envelope");
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    for (int s = 0; s < NUM_SECTIONS; s++) {
      prevChannels[s] = 0;
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        envelope[s][c] = 0.f;
        filter[s][c].reset();
        bangTrigger[s][c].reset();
      }
    }
  }

  void process(const ProcessArgs &args) override {
    for (int s = 0; s < NUM_SECTIONS; s++) {
      int inIdx = s * 2;
      int bangIdx = inIdx + 1;
      int outIdx = s;

      int channels = std::max(inputs[inIdx].getChannels(), inputs[bangIdx].getChannels());
      channels = clamp(channels, 1, PORT_MAX_CHANNELS);

      // When the polyphony expands, initialize the new channels from channel 0
      // so trigger/envelope/filter states stay in sync across the cable.
      for (int c = std::max(1, prevChannels[s]); c < channels; c++) {
        envelope[s][c] = envelope[s][0];
        filter[s][c] = filter[s][0];
        bangTrigger[s][c] = bangTrigger[s][0];
      }
      prevChannels[s] = channels;

      float gain = params[s * 2].getValue();

      // Decay time to -60 dB, from 10 ms to 2 s.
      float decay = params[s * 2 + 1].getValue();
      float decayTime = 0.01f * std::pow(200.f, decay);
      float decayCoef = std::exp(-6.907755f / (decayTime * args.sampleRate));

      float maxInput = 0.f;
      float maxEnvelope = 0.f;
      for (int c = 0; c < channels; c++) {
        if (bangTrigger[s][c].process(inputs[bangIdx].getPolyVoltage(c), 0.1f, 1.f)) {
          envelope[s][c] = 1.f;
        }

        float env = envelope[s][c];

        float cutoffHz = CUTOFF_RANGE.map(env);
        cutoffHz = std::min(cutoffHz, 0.45f * args.sampleRate);
        filter[s][c].setCutoffFreq(cutoffHz / args.sampleRate);
        float driven = inputs[inIdx].getPolyVoltage(c) * gain;
        maxInput = std::max(maxInput, std::fabs(driven));
        filter[s][c].process(driven);
        float out = filter[s][c].lowpass() * env;
        outputs[outIdx].setVoltage(out, c);

        maxEnvelope = std::max(maxEnvelope, env);

        envelope[s][c] *= decayCoef;
        if (envelope[s][c] < 1e-6f)
          envelope[s][c] = 0.f;
      }
      outputs[outIdx].setChannels(channels);

      lights[s * 2 + 0].setSmoothBrightness(clamp(maxInput / 10.f, 0.f, 1.f), args.sampleTime);
      lights[s * 2 + 1].setSmoothBrightness(maxEnvelope, args.sampleTime);
    }
  }
};

struct _CRICKETWidget : ModuleWidget {
  _CRICKETWidget(_CRICKET *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/CRICKET.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PWhite>(Vec(30.9, 63.5), module, _CRICKET::GAIN1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(84.9, 131.5), module, _CRICKET::DECAY1));
    addParam(createParamCentered<Rogan1PWhite>(Vec(30.9, 224), module, _CRICKET::GAIN2));
    addParam(createParamCentered<Rogan1PWhite>(Vec(84.9, 292.3), module, _CRICKET::DECAY2));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(30.9, 106.3), module, _CRICKET::INPUT1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(83.9, 67.3), module, _CRICKET::BANG1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(30.9, 266.8), module, _CRICKET::INPUT2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(83.9, 227.8), module, _CRICKET::BANG2));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(30.9, 162.8), module, _CRICKET::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(30.9, 323.5), module, _CRICKET::OUT2));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(56.9, 83.5), module, _CRICKET::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(30.9, 134.5), module, _CRICKET::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(56.9, 244.5), module, _CRICKET::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(30.9, 295.2), module, _CRICKET::LED4));
  }
};

Model *model_CRICKET = createModel<_CRICKET, _CRICKETWidget>("CRICKET");
