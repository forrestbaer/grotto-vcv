/*
 * Grotto SKITTER - semi-random evolving envelopes.
 *
 * OUT_EOR_L emits a 10 V, 1 ms trigger when the left envelope reaches its
 * peak; OUT_EOF_R does the same when the right envelope reaches zero. Both
 * ENV outputs are unipolar 0..10 V envelopes, scaled by AMP. TRAVERSE_INV
 * is the negated traverse voltage.
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

constexpr int SKITTER_SIDES = 2;
constexpr float SKITTER_MIN_TIME = 0.001f;
constexpr float SKITTER_MAX_TIME = 8.f;
constexpr float SKITTER_TRAVERSE_MIN_RATE = 0.02f;
constexpr float SKITTER_TRAVERSE_MAX_RATE = 16.f;
constexpr float SKITTER_TRIGGER_SECONDS = 0.001f;
const grotto::ExponentialRange SKITTER_TIME_RANGE(SKITTER_MIN_TIME, SKITTER_MAX_TIME);
const grotto::ExponentialRange SKITTER_TRAVERSE_RANGE(SKITTER_TRAVERSE_MIN_RATE, SKITTER_TRAVERSE_MAX_RATE);

inline float skitterTimeSeconds(float position) {
  return SKITTER_TIME_RANGE.map(position);
}

inline float skitterTraverseRate(float position) {
  return SKITTER_TRAVERSE_RANGE.map(position);
}

// Shape a 0..1 envelope phase. SHAPE 0 keeps the phase linear; turning SHAPE
// up bends the rise and fall towards an exponential curve.
inline float skitterShapeCurve(float position, float shape) {
  position = std::max(0.f, std::min(1.f, position));
  if (shape <= 0.f || position <= 0.f)
    return position;
  if (position >= 1.f)
    return 1.f;
  const float curve = 1.f + shape * 4.f;
  return (std::exp(curve * position) - 1.f) / (std::exp(curve) - 1.f);
}

} // namespace

struct _SKITTER : Module {
  enum Params {
    KNOB_ATTACK_L,
    KNOB_DECAY_L,
    KNOB_ATTACK_R,
    KNOB_DECAY_R,
    KNOB_AMP_L,
    KNOB_DEVIATE_L,
    KNOB_DEVIATE_R,
    KNOB_AMP_R,
    KNOB_TRAVERSE,
    MODE1,
    MODE2,
    BTNL,
    BTNR,
    KNOB_SHAPE_L,
    KNOB_SHAPE_R,
    PARAMS_LEN
  };
  enum Inputs {
    CV_TRIG1,
    CV_TRIG2,
    CV_ATTACK_L,
    CV_DECAY_L,
    CV_ATTACK_R,
    CV_DECAY_R,
    CV_TRAVERSE,
    CV_AMP_L,
    CV_DEVIATE_L,
    CV_DEVIATE_R,
    CV_AMP_R,
    INPUTS_LEN
  };
  enum Outputs {
    OUT_EOR_L,
    OUT_ENV_L,
    OUT_ENV_R,
    OUT_EOF_R,
    OUT_TRAVERSE,
    OUT_TRAVERSE_INV,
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
    LEDAMP1,
    LEDAMP2,
    LIGHTS_LEN
  };

  enum Stage {
    STAGE_IDLE,
    STAGE_ATTACK,
    STAGE_DECAY,
    STAGE_HOLD
  };

  enum Mode {
    MODE_LOOP,
    MODE_TRIGGER,
    MODE_GATE
  };

  struct EnvelopeState {
    float level = 0.f;
    int stage = STAGE_IDLE;
    // Per-cycle random factors, chosen when an attack starts.
    float attackJitter = 1.f;
    float decayJitter = 1.f;
    float levelJitter = 1.f;
    uint32_t rng = 1u;
  };

  struct ChannelState {
    EnvelopeState env[SKITTER_SIDES];
    dsp::SchmittTrigger gate[SKITTER_SIDES];
    dsp::PulseGenerator eorPulse; // left end of rise
    dsp::PulseGenerator eofPulse; // right end of fall
    uint32_t traverseRng = 1u;
    float traversePhase = 0.f;
    float traverseFrom = 0.5f;
    float traverseTo = 0.5f;
  };

  struct SideMap {
    int attackParam;
    int decayParam;
    int ampParam;
    int deviateParam;
    int modeParam;
    int triggerInput;
    int attackInput;
    int decayInput;
    int ampInput;
    int deviateInput;
    int envOutput;
    int buttonParam;
    int shapeParam;
  };

  static const SideMap SIDE_MAP[SKITTER_SIDES];

  ChannelState channelState[PORT_MAX_CHANNELS];
  dsp::SchmittTrigger manualTrigger[SKITTER_SIDES];
  int activeChannels = 1;

  static uint32_t channelSeed(int channel, int stream) {
    uint32_t seed = 0x9E3779B9u;
    seed ^= (uint32_t)(channel + 1) * 0x85EBCA6Bu;
    seed ^= (uint32_t)(stream + 1) * 0xC2B2AE35u;
    return seed ? seed : 1u;
  }

  void resetChannel(int channel) {
    ChannelState &state = channelState[channel];
    for (int s = 0; s < SKITTER_SIDES; s++) {
      state.env[s].level = 0.f;
      state.env[s].stage = STAGE_IDLE;
      state.env[s].attackJitter = 1.f;
      state.env[s].decayJitter = 1.f;
      state.env[s].levelJitter = 1.f;
      state.env[s].rng = channelSeed(channel, s);
      state.gate[s].reset();
    }
    state.eorPulse.reset();
    state.eofPulse.reset();
    state.traverseRng = channelSeed(channel, 2);
    state.traversePhase = 0.f;
    state.traverseFrom = 0.5f;
    state.traverseTo = grotto::randomUnit(state.traverseRng);
  }

  void reseedChannel(int channel) {
    ChannelState &state = channelState[channel];
    for (int s = 0; s < SKITTER_SIDES; s++)
      state.env[s].rng = channelSeed(channel, s);
    state.traverseRng = channelSeed(channel, 2);
  }

  void resetAll() {
    for (int c = 0; c < PORT_MAX_CHANNELS; c++)
      resetChannel(c);
    for (int s = 0; s < SKITTER_SIDES; s++)
      manualTrigger[s].reset();
    activeChannels = 1;
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    resetAll();
  }

  // Pick the random variation used for the envelope cycle that is starting.
  // DEVIATE controls both the shared, slowly changing shape (computed from
  // the traverse signal) and this independent per-cycle jitter.
  void beginEnvelopeCycle(EnvelopeState &env, float deviate) {
    env.attackJitter = 1.f;
    env.decayJitter = 1.f;
    env.levelJitter = 1.f;
    if (deviate <= 0.f)
      return;
    float attackRand = grotto::randomUnit(env.rng) * 2.f - 1.f;
    float decayRand = grotto::randomUnit(env.rng) * 2.f - 1.f;
    float levelRand = grotto::randomUnit(env.rng);
    env.attackJitter = dsp::exp2_taylor5(attackRand * deviate);
    env.decayJitter = dsp::exp2_taylor5(decayRand * deviate);
    env.levelJitter = 1.f - 0.5f * deviate * levelRand;
  }

  void advanceEnvelope(EnvelopeState &env, int mode, bool triggered, bool gateHigh,
                       float attackInc, float decayInc, float deviate,
                       bool &endOfRise, bool &endOfFall) {
    if (mode == MODE_LOOP) { // free-running
      if (env.stage == STAGE_HOLD)
        env.stage = STAGE_ATTACK;
      if (triggered || env.stage == STAGE_IDLE) {
        beginEnvelopeCycle(env, deviate);
        env.stage = STAGE_ATTACK;
      }
    } else if (mode == MODE_TRIGGER) { // one-shot
      if (env.stage == STAGE_HOLD)
        env.stage = STAGE_DECAY;
      if (triggered) {
        beginEnvelopeCycle(env, deviate);
        env.stage = STAGE_ATTACK;
      }
    } else { // gate
      if (triggered) {
        beginEnvelopeCycle(env, deviate);
        env.stage = STAGE_ATTACK;
      }
      if (gateHigh) {
        if (env.stage == STAGE_IDLE) {
          beginEnvelopeCycle(env, deviate);
          env.stage = STAGE_ATTACK;
        } else if (env.stage == STAGE_DECAY) {
          env.stage = STAGE_ATTACK;
        }
      } else if (env.stage == STAGE_ATTACK || env.stage == STAGE_HOLD) {
        env.stage = STAGE_DECAY;
      }
    }

    if (env.stage == STAGE_ATTACK) {
      env.level += attackInc;
      if (env.level >= 1.f) {
        env.level = 1.f;
        env.stage = (mode == MODE_GATE && gateHigh) ? STAGE_HOLD : STAGE_DECAY;
        endOfRise = true;
      }
    } else if (env.stage == STAGE_HOLD) {
      env.level = 1.f;
    } else if (env.stage == STAGE_DECAY) {
      env.level -= decayInc;
      if (env.level <= 0.f) {
        env.level = 0.f;
        endOfFall = true;
        if (mode == MODE_LOOP) {
          beginEnvelopeCycle(env, deviate);
          env.stage = STAGE_ATTACK;
        } else {
          env.stage = STAGE_IDLE;
        }
      }
    } else if (mode == MODE_TRIGGER) {
      env.level = 0.f;
    }
  }

  _SKITTER() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    for (int s = 0; s < SKITTER_SIDES; s++) {
      const SideMap &map = SIDE_MAP[s];
      const char *side = s == 0 ? "Left" : "Right";
      configParam(map.attackParam, 0.f, 1.f, 0.5f, string::f("%s attack", side), " s", SKITTER_TIME_RANGE.ratio(), SKITTER_MIN_TIME);
      configParam(map.decayParam, 0.f, 1.f, 0.5f, string::f("%s decay", side), " s", SKITTER_TIME_RANGE.ratio(), SKITTER_MIN_TIME);
      configParam(map.ampParam, 0.f, 1.f, 0.5f, string::f("%s amplitude", side), "%", 0.f, 100.f);
      configParam(map.deviateParam, 0.f, 1.f, 0.5f, string::f("%s deviation", side), "%", 0.f, 100.f);
      configParam(map.shapeParam, 0.f, 1.f, 0.f, string::f("%s shape", side));
      configButton(map.buttonParam, string::f("%s Manual Trigger", side));
    }
    configParam(KNOB_TRAVERSE, 0.f, 1.f, 0.5f, "Traverse rate", " Hz", SKITTER_TRAVERSE_RANGE.ratio(), SKITTER_TRAVERSE_MIN_RATE);

    for (int s = 0; s < SKITTER_SIDES; s++) {
      const SideMap &map = SIDE_MAP[s];
      const char *side = s == 0 ? "Left" : "Right";
      configSwitch(map.modeParam, 0.0, 2.0, 1.0, string::f("%s mode", side), {"LOOP", "TRIGGER", "GATE"});
      configInput(map.triggerInput, string::f("%s trigger / gate", side));
      configInput(map.attackInput, string::f("%s attack CV", side));
      configInput(map.decayInput, string::f("%s decay CV", side));
      configInput(map.ampInput, string::f("%s amplitude CV", side));
      configInput(map.deviateInput, string::f("%s deviation CV", side));
    }
    configInput(CV_TRAVERSE, "Traverse rate CV");

    configOutput(OUT_EOR_L, "Left end-of-rise trigger");
    for (int s = 0; s < SKITTER_SIDES; s++)
      configOutput(SIDE_MAP[s].envOutput, string::f("%s envelope (0-10 V)", s == 0 ? "Left" : "Right"));
    configOutput(OUT_EOF_R, "Right end-of-fall trigger");
    configOutput(OUT_TRAVERSE, "Traverse (0-10 V)");
    configOutput(OUT_TRAVERSE_INV, "Inverted traverse (0 to -10 V)");

    configLight(LED1, "Left end-of-rise trigger");
    configLight(LED2, "Left envelope");
    configLight(LED3, "Right envelope");
    configLight(LED4, "Right end-of-fall trigger");
    configLight(LED5, "Traverse");
    configLight(LED6, "Traverse inverse");
    configLight(LED7, "Left deviation");
    configLight(LED8, "Right deviation");
    configLight(LEDAMP1, "Left Amplitude");
    configLight(LEDAMP2, "Right Amplitude");

    resetAll();
  }

  void process(const ProcessArgs &args) override {
    int nChannels = 1;
    for (int i = 0; i < INPUTS_LEN; i++)
      nChannels = std::max(nChannels, (int)inputs[i].getChannels());
    nChannels = clamp(nChannels, 1, PORT_MAX_CHANNELS);

    // Newly added poly channels start as copies of channel 0, then get their
    // own random stream so the lanes drift apart while remaining in phase.
    if (nChannels > activeChannels) {
      for (int c = activeChannels; c < nChannels; c++) {
        channelState[c] = channelState[0];
        reseedChannel(c);
      }
    }
    activeChannels = nChannels;

    float maxLevel[SKITTER_SIDES] = {};
    float deviateSum[SKITTER_SIDES] = {};
    float ampSum[SKITTER_SIDES] = {};
    float traverseSum = 0.f;
    float eorOn = 0.f;
    float eofOn = 0.f;

    bool manualTriggered[SKITTER_SIDES];
    for (int s = 0; s < SKITTER_SIDES; s++)
      manualTriggered[s] = manualTrigger[s].process(params[SIDE_MAP[s].buttonParam].getValue(), 0.1f, 0.5f);

    for (int c = 0; c < nChannels; c++) {
      ChannelState &state = channelState[c];

      // TRAVERSE is a smoothly interpolated random voltage. Its knob/CV set
      // how often it seeks a new destination, and therefore how quickly the
      // shared part of the envelope variation evolves.
      float traversePos = params[KNOB_TRAVERSE].getValue() + inputs[CV_TRAVERSE].getPolyVoltage(c) * 0.1f;
      traversePos = clamp(traversePos, 0.f, 1.f);
      state.traversePhase += skitterTraverseRate(traversePos) * args.sampleTime;
      if (state.traversePhase >= 1.f) {
        state.traversePhase -= std::floor(state.traversePhase);
        state.traverseFrom = state.traverseTo;
        state.traverseTo = grotto::randomUnit(state.traverseRng);
      }
      float traversePhase = state.traversePhase;
      float traverseEase = traversePhase * traversePhase * (3.f - 2.f * traversePhase);
      float traverse = state.traverseFrom + (state.traverseTo - state.traverseFrom) * traverseEase;
      traverse = clamp(traverse, 0.f, 1.f);
      traverseSum += traverse;
      outputs[OUT_TRAVERSE].setVoltage(traverse * 10.f, c);
      outputs[OUT_TRAVERSE_INV].setVoltage(-traverse * 10.f, c);

      for (int s = 0; s < SKITTER_SIDES; s++) {
        const SideMap &map = SIDE_MAP[s];
        float attackPos = params[map.attackParam].getValue() + inputs[map.attackInput].getPolyVoltage(c) * 0.1f;
        float decayPos = params[map.decayParam].getValue() + inputs[map.decayInput].getPolyVoltage(c) * 0.1f;
        float ampPos = params[map.ampParam].getValue() + inputs[map.ampInput].getPolyVoltage(c) * 0.1f;
        float deviate = params[map.deviateParam].getValue() + inputs[map.deviateInput].getPolyVoltage(c) * 0.1f;
        attackPos = clamp(attackPos, 0.f, 1.f);
        decayPos = clamp(decayPos, 0.f, 1.f);
        ampPos = clamp(ampPos, 0.f, 1.f);
        deviate = clamp(deviate, 0.f, 1.f);
        float shape = clamp(params[map.shapeParam].getValue(), 0.f, 1.f);

        EnvelopeState &env = state.env[s];
        dsp::SchmittTrigger &gate = state.gate[s];
        dsp::SchmittTrigger::Event event = gate.processEvent(
            inputs[map.triggerInput].getPolyVoltage(c), 0.1f, 1.f);
        bool triggered = (event == dsp::SchmittTrigger::TRIGGERED) || manualTriggered[s];
        bool gateHigh = gate.isHigh();
        int mode = clamp((int)std::round(params[map.modeParam].getValue()), MODE_LOOP, MODE_GATE);

        // The shared traverse voltage pushes the two sides in opposite
        // directions, while each side gets its own random cycle-to-cycle
        // jitter. Both variation depths are scaled by DEVIATE.
        float slow = s == 0 ? traverse : 1.f - traverse;
        float slowAttack = dsp::exp2_taylor5((slow - 0.5f) * 2.f * deviate * 1.5f);
        float slowDecay = dsp::exp2_taylor5((0.5f - slow) * 2.f * deviate * 1.5f);
        float slowLevel = 1.f - deviate * slow * 0.5f;

        float attackSeconds = skitterTimeSeconds(attackPos) * slowAttack * env.attackJitter;
        float decaySeconds = skitterTimeSeconds(decayPos) * slowDecay * env.decayJitter;
        float attackInc = args.sampleTime / std::max(attackSeconds, 1e-5f);
        float decayInc = args.sampleTime / std::max(decaySeconds, 1e-5f);

        bool endOfRise = false;
        bool endOfFall = false;
        advanceEnvelope(env, mode, triggered, gateHigh, attackInc, decayInc, deviate, endOfRise, endOfFall);

        float shapedLevel = skitterShapeCurve(env.level, shape);

        if (s == 0 && endOfRise)
          state.eorPulse.trigger(SKITTER_TRIGGER_SECONDS);
        if (s == 1 && endOfFall)
          state.eofPulse.trigger(SKITTER_TRIGGER_SECONDS);

        float amplitude = clamp(ampPos * slowLevel * env.levelJitter, 0.f, 1.f);
        float envelopeVoltage = shapedLevel * amplitude * 10.f;
        outputs[map.envOutput].setVoltage(envelopeVoltage, c);

        maxLevel[s] = std::max(maxLevel[s], clamp(envelopeVoltage * 0.1f, 0.f, 1.f));
        deviateSum[s] += deviate;
        ampSum[s] += ampPos;
      }

      bool eorHigh = state.eorPulse.process(args.sampleTime);
      bool eofHigh = state.eofPulse.process(args.sampleTime);
      outputs[OUT_EOR_L].setVoltage(eorHigh ? 10.f : 0.f, c);
      outputs[OUT_EOF_R].setVoltage(eofHigh ? 10.f : 0.f, c);
      eorOn = std::max(eorOn, eorHigh ? 1.f : 0.f);
      eofOn = std::max(eofOn, eofHigh ? 1.f : 0.f);
    }

    for (int o = 0; o < OUTPUTS_LEN; o++)
      outputs[o].setChannels(nChannels);

    float traverseAverage = traverseSum / nChannels;
    lights[LED1].setSmoothBrightness(eorOn, args.sampleTime);
    lights[LED2].setSmoothBrightness(maxLevel[0], args.sampleTime);
    lights[LED3].setSmoothBrightness(maxLevel[1], args.sampleTime);
    lights[LED4].setSmoothBrightness(eofOn, args.sampleTime);
    lights[LED5].setSmoothBrightness(traverseAverage, args.sampleTime);
    lights[LED6].setSmoothBrightness(1.f - traverseAverage, args.sampleTime);
    lights[LED7].setSmoothBrightness(deviateSum[0] / nChannels, args.sampleTime);
    lights[LED8].setSmoothBrightness(deviateSum[1] / nChannels, args.sampleTime);
    lights[LEDAMP1].setSmoothBrightness(ampSum[0] / nChannels, args.sampleTime);
    lights[LEDAMP2].setSmoothBrightness(ampSum[1] / nChannels, args.sampleTime);
  }
};

const _SKITTER::SideMap _SKITTER::SIDE_MAP[SKITTER_SIDES] = {
    {KNOB_ATTACK_L, KNOB_DECAY_L, KNOB_AMP_L, KNOB_DEVIATE_L, MODE1,
     CV_TRIG1, CV_ATTACK_L, CV_DECAY_L, CV_AMP_L, CV_DEVIATE_L, OUT_ENV_L, BTNL, KNOB_SHAPE_L},
    {KNOB_ATTACK_R, KNOB_DECAY_R, KNOB_AMP_R, KNOB_DEVIATE_R, MODE2,
     CV_TRIG2, CV_ATTACK_R, CV_DECAY_R, CV_AMP_R, CV_DEVIATE_R, OUT_ENV_R, BTNR, KNOB_SHAPE_R},
};

struct _SKITTERWidget : ModuleWidget {
  _SKITTERWidget(_SKITTER *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/SKITTER.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* BUTTONS */
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(85.5, 127.2), module, _SKITTER::BTNL, _SKITTER::LED2));
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(216.7, 127.2), module, _SKITTER::BTNR, _SKITTER::LED3));

    /* KNOBS */
    /* left */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(41.7, 147.2), module, _SKITTER::KNOB_ATTACK_L));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(41.7, 223.1), module, _SKITTER::KNOB_DECAY_L));
    addParam(createParamCentered<Rogan1PWhite>(Vec(46.8, 319), module, _SKITTER::KNOB_AMP_L));
    addParam(createParamCentered<Rogan1PWhite>(Vec(93.6, 273.4), module, _SKITTER::KNOB_DEVIATE_L));
    addParam(createParamCentered<Trimpot>(Vec(75, 190.2), module, _SKITTER::KNOB_SHAPE_L));
    /* right */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(258.1, 147.2), module, _SKITTER::KNOB_ATTACK_R));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(258.1, 223.1), module, _SKITTER::KNOB_DECAY_R));
    addParam(createParamCentered<Rogan1PWhite>(Vec(206.4, 273.4), module, _SKITTER::KNOB_DEVIATE_R));
    addParam(createParamCentered<Rogan1PWhite>(Vec(253.2, 319), module, _SKITTER::KNOB_AMP_R));
    addParam(createParamCentered<Trimpot>(Vec(225, 190.2), module, _SKITTER::KNOB_SHAPE_R));

    /* middle */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(150, 190.2), module, _SKITTER::KNOB_TRAVERSE));

    /* SWITCHES */
    /* left */
    addParam(createParamCentered<CKSSThree>((Vec(46.7, 90.3)), module, _SKITTER::MODE1));
    /* right */
    addParam(createParamCentered<CKSSThree>((Vec(253.1, 90.3)), module, _SKITTER::MODE2));

    /* INPUTS */
    /* left */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.5, 90.3), module, _SKITTER::CV_TRIG1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(111.6, 163.1), module, _SKITTER::CV_ATTACK_L));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(111.6, 218.2), module, _SKITTER::CV_DECAY_L));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(46.7, 273.9), module, _SKITTER::CV_AMP_L));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(93.6, 327.9), module, _SKITTER::CV_DEVIATE_L));
    /* right */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(216.7, 90.3), module, _SKITTER::CV_TRIG2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(188.7, 163.1), module, _SKITTER::CV_ATTACK_R));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(188.7, 218.2), module, _SKITTER::CV_DECAY_R));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(206.4, 327.9), module, _SKITTER::CV_DEVIATE_R));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(253.1, 273.9), module, _SKITTER::CV_AMP_R));
    /* middle */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150, 250.5), module, _SKITTER::CV_TRAVERSE));

    /* OUTPUTS */
    /* left */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(46.7, 52.7), module, _SKITTER::OUT_EOR_L));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(115.2, 52.7), module, _SKITTER::OUT_ENV_L));
    /* right */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(187.2, 52.7), module, _SKITTER::OUT_ENV_R));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(253.1, 52.7), module, _SKITTER::OUT_EOF_R));
    /* middle */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150, 128.7), module, _SKITTER::OUT_TRAVERSE));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150, 301), module, _SKITTER::OUT_TRAVERSE_INV));

    /* LEDS */
    /* left */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(66, 52.7), module, _SKITTER::LED1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(93.6, 303.5), module, _SKITTER::LED7));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(46.7, 293.5), module, _SKITTER::LEDAMP1));
    /* right */
    // addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(182.2, 80.3), module, _SKITTER::LED3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(235, 52.7), module, _SKITTER::LED4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(206.4, 303.5), module, _SKITTER::LED8));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(253.2, 293.5), module, _SKITTER::LEDAMP2));
    /* middle */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(150, 155.2), module, _SKITTER::LED5));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(150, 273.9), module, _SKITTER::LED6));
  }
};

Model *model_SKITTER = createModel<_SKITTER, _SKITTERWidget>("SKITTER");
