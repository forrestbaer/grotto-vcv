/*
 * Grotto CRICKET - dual low-pass gate.
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

const grotto::ExponentialRange CUTOFF_RANGE(80.f, 8000.f);
// Modest peak (~+8 dB) around the cutoff: resonant without self-oscillating.
constexpr float RESONANT_Q = 1.8f;
// Crossfade time between the flat and resonant responses, to avoid clicks.
constexpr float RESONANT_FADE_SECONDS = 0.02f;

} // namespace

struct _CRICKET : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    SECTION1_GAIN,
    SECTION1_DECAY,
    SECTION2_GAIN,
    SECTION2_DECAY,
    SECTION1_RESONANT,
    SECTION2_RESONANT,
    PARAMS_LEN
  };
  enum Inputs {
    SECTION1_INPUT,
    SECTION1_BANG,
    SECTION2_INPUT,
    SECTION2_BANG,
    INPUTS_LEN
  };
  enum Outputs {
    SECTION1_OUT,
    SECTION2_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    SECTION1_SIGNAL_LIGHT,
    SECTION1_SIGNAL_RED_LIGHT,
    SECTION1_ENVELOPE_LIGHT,
    SECTION2_SIGNAL_LIGHT,
    SECTION2_SIGNAL_RED_LIGHT,
    SECTION2_ENVELOPE_LIGHT,
    SECTION1_RESONANT_LIGHT,
    SECTION2_RESONANT_LIGHT,
    LIGHTS_LEN
  };

  static constexpr int NUM_SECTIONS = 2;

  // The panel IDs are not consistently grouped by section, so these lists
  // name each section's controls without index arithmetic.
  static const int GAIN_PARAM[NUM_SECTIONS];
  static const int DECAY_PARAM[NUM_SECTIONS];
  static const int RESONANT_SWITCH[NUM_SECTIONS];
  static const int SIGNAL_INPUT[NUM_SECTIONS];
  static const int BANG_INPUT[NUM_SECTIONS];
  static const int SIGNAL_OUTPUT[NUM_SECTIONS];
  static const int SIGNAL_LIGHT[NUM_SECTIONS];
  static const int ENVELOPE_LIGHT[NUM_SECTIONS];
  static const int RESONANT_LIGHT[NUM_SECTIONS];

  float envelope[NUM_SECTIONS][PORT_MAX_CHANNELS] = {};
  dsp::RCFilter filter[NUM_SECTIONS][PORT_MAX_CHANNELS];
  dsp::BiquadFilter resonantFilter[NUM_SECTIONS][PORT_MAX_CHANNELS];
  dsp::ExponentialFilter resonanceMix[NUM_SECTIONS];
  dsp::SchmittTrigger bangTrigger[NUM_SECTIONS][PORT_MAX_CHANNELS];
  int prevChannels[NUM_SECTIONS] = {};

  _CRICKET() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configButton(SECTION1_RESONANT, "Resonant mode 1");
    configButton(SECTION2_RESONANT, "Resonant mode 2");
    for (int s = 0; s < NUM_SECTIONS; s++) {
      resonanceMix[s].setLambda(1.f / RESONANT_FADE_SECONDS);
    }

    configParam(SECTION1_GAIN, 0.f, 2.f, 0.f, "Pre-gain");
    configParam(SECTION1_DECAY, 0.f, 1.f, 0.f, "Decay");
    configParam(SECTION2_GAIN, 0.f, 2.f, 0.f, "Pre-gain");
    configParam(SECTION2_DECAY, 0.f, 1.f, 0.f, "Decay");

    configInput(SECTION1_INPUT, "Signal");
    configInput(SECTION1_BANG, "Bang");
    configInput(SECTION2_INPUT, "Signal");
    configInput(SECTION2_BANG, "Bang");

    configOutput(SECTION1_OUT, "Signal");
    configOutput(SECTION2_OUT, "Signal");

    configLight(SECTION1_SIGNAL_LIGHT, "Signal");
    configLight(SECTION1_ENVELOPE_LIGHT, "Decay Envelope");
    configLight(SECTION2_SIGNAL_LIGHT, "Signal");
    configLight(SECTION2_ENVELOPE_LIGHT, "Decay Envelope");
    configLight(SECTION1_RESONANT_LIGHT, "Resonant mode 1");
    configLight(SECTION2_RESONANT_LIGHT, "Resonant mode 2");
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    for (int s = 0; s < NUM_SECTIONS; s++) {
      prevChannels[s] = 0;
      for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
        envelope[s][c] = 0.f;
        filter[s][c].reset();
        resonantFilter[s][c].reset();
        bangTrigger[s][c].reset();
      }
      resonanceMix[s].reset();
    }
  }

  void process(const ProcessArgs &args) override {
    for (int s = 0; s < NUM_SECTIONS; s++) {
      int channels = std::max(inputs[SIGNAL_INPUT[s]].getChannels(), inputs[BANG_INPUT[s]].getChannels());
      channels = clamp(channels, 1, PORT_MAX_CHANNELS);

      // When the polyphony expands, initialize the new channels from channel 0
      // so trigger/envelope/filter states stay in sync across the cable.
      for (int c = std::max(1, prevChannels[s]); c < channels; c++) {
        envelope[s][c] = envelope[s][0];
        filter[s][c] = filter[s][0];
        resonantFilter[s][c] = resonantFilter[s][0];
        bangTrigger[s][c] = bangTrigger[s][0];
      }
      prevChannels[s] = channels;

      // The resonant switch is latching, so read its state directly and
      // crossfade the filter response instead of snapping it.
      float resonanceTarget = params[RESONANT_SWITCH[s]].getValue() > 0.5f ? 1.f : 0.f;
      float resonance = resonanceMix[s].process(args.sampleTime, resonanceTarget);

      float gain = params[GAIN_PARAM[s]].getValue();

      // Decay time to -60 dB, from 10 ms to 2 s.
      float decay = params[DECAY_PARAM[s]].getValue();
      float decayTime = 0.01f * std::pow(200.f, decay);
      float decayCoef = std::exp(-6.907755f / (decayTime * args.sampleRate));

      float peakInput = 0.f;
      float maxEnvelope = 0.f;
      for (int c = 0; c < channels; c++) {
        if (bangTrigger[s][c].process(inputs[BANG_INPUT[s]].getPolyVoltage(c), 0.1f, 1.f)) {
          envelope[s][c] = 1.f;
        }

        float env = envelope[s][c];

        float cutoffHz = CUTOFF_RANGE.valueAt(env);
        cutoffHz = std::min(cutoffHz, 0.45f * args.sampleRate);
        float cutoffFreq = cutoffHz / args.sampleRate;
        filter[s][c].setCutoffFreq(cutoffFreq);
        resonantFilter[s][c].setParameters(dsp::BiquadFilter::LOWPASS, cutoffFreq, RESONANT_Q, 1.f);
        float driven = inputs[SIGNAL_INPUT[s]].getPolyVoltage(c) * gain;
        if (std::fabs(driven) > std::fabs(peakInput))
          peakInput = driven;
        filter[s][c].process(driven);
        float resonantOut = resonantFilter[s][c].process(driven);
        float filtered = filter[s][c].lowpass() * (1.f - resonance) + resonantOut * resonance;
        float out = filtered * env;
        outputs[SIGNAL_OUTPUT[s]].setVoltage(out, c);

        maxEnvelope = std::max(maxEnvelope, env);

        envelope[s][c] *= decayCoef;
        if (envelope[s][c] < 1e-6f)
          envelope[s][c] = 0.f;
      }
      outputs[SIGNAL_OUTPUT[s]].setChannels(channels);

      grotto::setSignedLight(this, SIGNAL_LIGHT[s], peakInput / 10.f, args.sampleTime);
      lights[ENVELOPE_LIGHT[s]].setSmoothBrightness(maxEnvelope, args.sampleTime);
      lights[RESONANT_LIGHT[s]].setSmoothBrightness(resonance, args.sampleTime);
    }
  }
};

const int _CRICKET::GAIN_PARAM[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_GAIN, _CRICKET::SECTION2_GAIN};
const int _CRICKET::DECAY_PARAM[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_DECAY, _CRICKET::SECTION2_DECAY};
const int _CRICKET::RESONANT_SWITCH[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_RESONANT, _CRICKET::SECTION2_RESONANT};
const int _CRICKET::SIGNAL_INPUT[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_INPUT, _CRICKET::SECTION2_INPUT};
const int _CRICKET::BANG_INPUT[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_BANG, _CRICKET::SECTION2_BANG};
const int _CRICKET::SIGNAL_OUTPUT[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_OUT, _CRICKET::SECTION2_OUT};
const int _CRICKET::SIGNAL_LIGHT[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_SIGNAL_LIGHT, _CRICKET::SECTION2_SIGNAL_LIGHT};
const int _CRICKET::ENVELOPE_LIGHT[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_ENVELOPE_LIGHT, _CRICKET::SECTION2_ENVELOPE_LIGHT};
const int _CRICKET::RESONANT_LIGHT[_CRICKET::NUM_SECTIONS] = {
    _CRICKET::SECTION1_RESONANT_LIGHT, _CRICKET::SECTION2_RESONANT_LIGHT};

struct _CRICKETWidget : ModuleWidget {
  _CRICKETWidget(_CRICKET *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/CRICKET.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    addParam(createLightParamCentered<VCVLightLatch<MediumSimpleLight<WhiteLight>>>(
        Vec(83.9, 173.2), module, _CRICKET::SECTION1_RESONANT, _CRICKET::SECTION1_RESONANT_LIGHT));
    addParam(createLightParamCentered<VCVLightLatch<MediumSimpleLight<WhiteLight>>>(
        Vec(83.9, 336.2), module, _CRICKET::SECTION2_RESONANT, _CRICKET::SECTION2_RESONANT_LIGHT));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PWhite>(Vec(39, 63.5), module, _CRICKET::SECTION1_GAIN));
    addParam(createParamCentered<Rogan1PWhite>(Vec(84.9, 131.5), module, _CRICKET::SECTION1_DECAY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(39, 224), module, _CRICKET::SECTION2_GAIN));
    addParam(createParamCentered<Rogan1PWhite>(Vec(84.9, 292.3), module, _CRICKET::SECTION2_DECAY));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(30.9, 106.3), module, _CRICKET::SECTION1_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(87.9, 69.3), module, _CRICKET::SECTION1_BANG));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(30.9, 266.8), module, _CRICKET::SECTION2_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(87.9, 229.8), module, _CRICKET::SECTION2_BANG));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(34.9, 160.8), module, _CRICKET::SECTION1_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(34.9, 321.5), module, _CRICKET::SECTION2_OUT));

    /* LEDS */
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(56.9, 83.5), module, _CRICKET::SECTION1_SIGNAL_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(30.9, 134.5), module, _CRICKET::SECTION1_ENVELOPE_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(56.9, 244.5), module, _CRICKET::SECTION2_SIGNAL_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(30.9, 295.2), module, _CRICKET::SECTION2_ENVELOPE_LIGHT));
  }
};

Model *model_CRICKET = createModel<_CRICKET, _CRICKETWidget>("CRICKET");
