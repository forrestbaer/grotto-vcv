/*
 * Grotto SKITTER - semi-random evolving envelopes.
 *
 * LEFT_END_OF_RISE_OUT emits a 10 V, 1 ms trigger when the left envelope
 * reaches its peak; RIGHT_END_OF_FALL_OUT does the same when the right
 * envelope reaches zero. Both envelope outputs are unipolar 0..8 V
 * envelopes, scaled by amplitude. INVERTED_TRAVERSE_OUT is the negated
 * traverse voltage.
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
constexpr float SKITTER_ENVELOPE_VOLTS = 8.f;
const grotto::ExponentialRange SKITTER_TIME_RANGE(SKITTER_MIN_TIME, SKITTER_MAX_TIME);
const grotto::ExponentialRange SKITTER_TRAVERSE_RANGE(SKITTER_TRAVERSE_MIN_RATE, SKITTER_TRAVERSE_MAX_RATE);

inline float skitterTimeSeconds(float position) {
  return SKITTER_TIME_RANGE.valueAt(position);
}

inline float skitterTraverseRate(float position) {
  return SKITTER_TRAVERSE_RANGE.valueAt(position);
}

// Shape a 0..1 envelope phase. A shape of 0 keeps the phase linear; turning
// shape up bends the rise and fall toward an exponential curve.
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
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    LEFT_ATTACK,
    LEFT_DECAY,
    RIGHT_ATTACK,
    RIGHT_DECAY,
    LEFT_AMP,
    LEFT_DEVIATE,
    RIGHT_DEVIATE,
    RIGHT_AMP,
    TRAVERSE_RATE,
    LEFT_MODE,
    RIGHT_MODE,
    LEFT_BUTTON,
    RIGHT_BUTTON,
    LEFT_SHAPE,
    RIGHT_SHAPE,
    PARAMS_LEN
  };
  enum Inputs {
    LEFT_TRIGGER_INPUT,
    RIGHT_TRIGGER_INPUT,
    LEFT_ATTACK_INPUT,
    LEFT_DECAY_INPUT,
    RIGHT_ATTACK_INPUT,
    RIGHT_DECAY_INPUT,
    TRAVERSE_RATE_INPUT,
    LEFT_AMP_INPUT,
    LEFT_DEVIATE_INPUT,
    RIGHT_DEVIATE_INPUT,
    RIGHT_AMP_INPUT,
    INPUTS_LEN
  };
  enum Outputs {
    LEFT_END_OF_RISE_OUT,
    LEFT_ENVELOPE_OUT,
    RIGHT_ENVELOPE_OUT,
    RIGHT_END_OF_FALL_OUT,
    TRAVERSE_OUT,
    INVERTED_TRAVERSE_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    LEFT_END_OF_RISE_LIGHT,
    LEFT_ENVELOPE_LIGHT,
    RIGHT_ENVELOPE_LIGHT,
    RIGHT_END_OF_FALL_LIGHT,
    TRAVERSE_LIGHT,
    TRAVERSE_RED_LIGHT,
    INVERTED_TRAVERSE_LIGHT,
    INVERTED_TRAVERSE_RED_LIGHT,
    LEFT_DEVIATION_LIGHT,
    RIGHT_DEVIATION_LIGHT,
    LEFT_AMP_LIGHT,
    RIGHT_AMP_LIGHT,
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
    dsp::PulseGenerator endOfRisePulse;
    dsp::PulseGenerator endOfFallPulse;
    uint32_t traverseRng = 1u;
    float traversePhase = 0.f;
    float traverseFrom = 0.5f;
    float traverseTo = 0.5f;
  };

  // Side-indexed views of the control IDs.
  static const int SIDE_ATTACK_PARAM[SKITTER_SIDES];
  static const int SIDE_DECAY_PARAM[SKITTER_SIDES];
  static const int SIDE_AMP_PARAM[SKITTER_SIDES];
  static const int SIDE_DEVIATE_PARAM[SKITTER_SIDES];
  static const int SIDE_SHAPE_PARAM[SKITTER_SIDES];
  static const int SIDE_MODE_SWITCH[SKITTER_SIDES];
  static const int SIDE_MANUAL_BUTTON[SKITTER_SIDES];
  static const int SIDE_TRIGGER_INPUT[SKITTER_SIDES];
  static const int SIDE_ATTACK_INPUT[SKITTER_SIDES];
  static const int SIDE_DECAY_INPUT[SKITTER_SIDES];
  static const int SIDE_AMP_INPUT[SKITTER_SIDES];
  static const int SIDE_DEVIATE_INPUT[SKITTER_SIDES];
  static const int SIDE_ENVELOPE_OUTPUT[SKITTER_SIDES];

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
    state.endOfRisePulse.reset();
    state.endOfFallPulse.reset();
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
  // Deviation controls both the shared, slowly changing shape (computed from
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
      const char *side = s == 0 ? "Left" : "Right";
      configParam(SIDE_ATTACK_PARAM[s], 0.f, 1.f, 0.5f, string::f("%s attack", side), " s", SKITTER_TIME_RANGE.ratio(), SKITTER_MIN_TIME);
      configParam(SIDE_DECAY_PARAM[s], 0.f, 1.f, 0.5f, string::f("%s decay", side), " s", SKITTER_TIME_RANGE.ratio(), SKITTER_MIN_TIME);
      configParam(SIDE_AMP_PARAM[s], 0.f, 1.f, 0.5f, string::f("%s amplitude", side), "%", 0.f, 100.f);
      configParam(SIDE_DEVIATE_PARAM[s], 0.f, 1.f, 0.5f, string::f("%s deviation", side), "%", 0.f, 100.f);
      configParam(SIDE_SHAPE_PARAM[s], 0.f, 1.f, 0.f, string::f("%s shape", side));
      configButton(SIDE_MANUAL_BUTTON[s], string::f("%s Manual Trigger", side));
    }
    configParam(TRAVERSE_RATE, 0.f, 1.f, 0.5f, "Traverse rate", " Hz", SKITTER_TRAVERSE_RANGE.ratio(), SKITTER_TRAVERSE_MIN_RATE);

    for (int s = 0; s < SKITTER_SIDES; s++) {
      const char *side = s == 0 ? "Left" : "Right";
      configSwitch(SIDE_MODE_SWITCH[s], 0.0, 2.0, 1.0, string::f("%s mode", side), {"LOOP", "TRIGGER", "GATE"});
      configInput(SIDE_TRIGGER_INPUT[s], string::f("%s trigger / gate", side));
      configInput(SIDE_ATTACK_INPUT[s], string::f("%s attack CV", side));
      configInput(SIDE_DECAY_INPUT[s], string::f("%s decay CV", side));
      configInput(SIDE_AMP_INPUT[s], string::f("%s amplitude CV", side));
      configInput(SIDE_DEVIATE_INPUT[s], string::f("%s deviation CV", side));
    }
    configInput(TRAVERSE_RATE_INPUT, "Traverse rate CV");

    configOutput(LEFT_END_OF_RISE_OUT, "Left end-of-rise trigger");
    for (int s = 0; s < SKITTER_SIDES; s++)
      configOutput(SIDE_ENVELOPE_OUTPUT[s], string::f("%s envelope (0-8 V)", s == 0 ? "Left" : "Right"));
    configOutput(RIGHT_END_OF_FALL_OUT, "Right end-of-fall trigger");
    configOutput(TRAVERSE_OUT, "Traverse (0-10 V)");
    configOutput(INVERTED_TRAVERSE_OUT, "Inverted traverse (0 to -10 V)");

    configLight(LEFT_END_OF_RISE_LIGHT, "Left end-of-rise trigger");
    configLight(LEFT_ENVELOPE_LIGHT, "Left envelope");
    configLight(RIGHT_ENVELOPE_LIGHT, "Right envelope");
    configLight(RIGHT_END_OF_FALL_LIGHT, "Right end-of-fall trigger");
    configLight(TRAVERSE_LIGHT, "Traverse");
    configLight(INVERTED_TRAVERSE_LIGHT, "Traverse inverse");
    configLight(LEFT_DEVIATION_LIGHT, "Left deviation");
    configLight(RIGHT_DEVIATION_LIGHT, "Right deviation");
    configLight(LEFT_AMP_LIGHT, "Left Amplitude");
    configLight(RIGHT_AMP_LIGHT, "Right Amplitude");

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
    float endOfRiseOn = 0.f;
    float endOfFallOn = 0.f;

    bool manualTriggered[SKITTER_SIDES];
    bool manualGateHigh[SKITTER_SIDES];
    for (int s = 0; s < SKITTER_SIDES; s++) {
      manualTriggered[s] = manualTrigger[s].process(params[SIDE_MANUAL_BUTTON[s]].getValue(), 0.1f, 0.5f);
      manualGateHigh[s] = manualTrigger[s].isHigh();
    }

    for (int c = 0; c < nChannels; c++) {
      ChannelState &state = channelState[c];

      // The traverse voltage is smoothly interpolated. Its rate knob/CV set
      // how often it seeks a new destination, and therefore how quickly the
      // shared part of the envelope variation evolves.
      float traversePos = params[TRAVERSE_RATE].getValue() + inputs[TRAVERSE_RATE_INPUT].getPolyVoltage(c) * 0.1f;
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
      outputs[TRAVERSE_OUT].setVoltage(traverse * 10.f, c);
      outputs[INVERTED_TRAVERSE_OUT].setVoltage(-traverse * 10.f, c);

      for (int s = 0; s < SKITTER_SIDES; s++) {
        float attackPos = params[SIDE_ATTACK_PARAM[s]].getValue() + inputs[SIDE_ATTACK_INPUT[s]].getPolyVoltage(c) * 0.1f;
        float decayPos = params[SIDE_DECAY_PARAM[s]].getValue() + inputs[SIDE_DECAY_INPUT[s]].getPolyVoltage(c) * 0.1f;
        float ampPos = params[SIDE_AMP_PARAM[s]].getValue() + inputs[SIDE_AMP_INPUT[s]].getPolyVoltage(c) * 0.1f;
        float deviate = params[SIDE_DEVIATE_PARAM[s]].getValue() + inputs[SIDE_DEVIATE_INPUT[s]].getPolyVoltage(c) * 0.1f;
        attackPos = clamp(attackPos, 0.f, 1.f);
        decayPos = clamp(decayPos, 0.f, 1.f);
        ampPos = clamp(ampPos, 0.f, 1.f);
        deviate = clamp(deviate, 0.f, 1.f);
        float shape = clamp(params[SIDE_SHAPE_PARAM[s]].getValue(), 0.f, 1.f);

        EnvelopeState &env = state.env[s];
        dsp::SchmittTrigger &gate = state.gate[s];
        dsp::SchmittTrigger::Event event = gate.processEvent(
            inputs[SIDE_TRIGGER_INPUT[s]].getPolyVoltage(c), 0.1f, 1.f);
        bool triggered = (event == dsp::SchmittTrigger::TRIGGERED) || manualTriggered[s];
        // In GATE mode the manual button acts as a gate: hold it to keep the
        // envelope high, release it to decay. In LOOP/TRIGGER modes it still
        // acts as a trigger edge.
        bool gateHigh = gate.isHigh() || manualGateHigh[s];
        int mode = clamp((int)std::round(params[SIDE_MODE_SWITCH[s]].getValue()), MODE_LOOP, MODE_GATE);

        // The shared traverse voltage pushes the two sides in opposite
        // directions, while each side gets its own random cycle-to-cycle
        // jitter. Both variation depths are scaled by deviation.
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
          state.endOfRisePulse.trigger(SKITTER_TRIGGER_SECONDS);
        if (s == 1 && endOfFall)
          state.endOfFallPulse.trigger(SKITTER_TRIGGER_SECONDS);

        float amplitude = clamp(ampPos * slowLevel * env.levelJitter, 0.f, 1.f);
        float envelopeVoltage = shapedLevel * amplitude * SKITTER_ENVELOPE_VOLTS;
        outputs[SIDE_ENVELOPE_OUTPUT[s]].setVoltage(envelopeVoltage, c);

        maxLevel[s] = std::max(maxLevel[s], clamp(envelopeVoltage / SKITTER_ENVELOPE_VOLTS, 0.f, 1.f));
        deviateSum[s] += deviate;
        ampSum[s] += ampPos;
      }

      bool endOfRiseHigh = state.endOfRisePulse.process(args.sampleTime);
      bool endOfFallHigh = state.endOfFallPulse.process(args.sampleTime);
      outputs[LEFT_END_OF_RISE_OUT].setVoltage(endOfRiseHigh ? 10.f : 0.f, c);
      outputs[RIGHT_END_OF_FALL_OUT].setVoltage(endOfFallHigh ? 10.f : 0.f, c);
      endOfRiseOn = std::max(endOfRiseOn, endOfRiseHigh ? 1.f : 0.f);
      endOfFallOn = std::max(endOfFallOn, endOfFallHigh ? 1.f : 0.f);
    }

    for (int o = 0; o < OUTPUTS_LEN; o++)
      outputs[o].setChannels(nChannels);

    float traverseAverage = traverseSum / nChannels;
    lights[LEFT_END_OF_RISE_LIGHT].setSmoothBrightness(endOfRiseOn, args.sampleTime);
    lights[LEFT_ENVELOPE_LIGHT].setSmoothBrightness(maxLevel[0], args.sampleTime);
    lights[RIGHT_ENVELOPE_LIGHT].setSmoothBrightness(maxLevel[1], args.sampleTime);
    lights[RIGHT_END_OF_FALL_LIGHT].setSmoothBrightness(endOfFallOn, args.sampleTime);
    grotto::setSignedLight(this, TRAVERSE_LIGHT, traverseAverage, args.sampleTime);
    grotto::setSignedLight(this, INVERTED_TRAVERSE_LIGHT, -traverseAverage, args.sampleTime);
    lights[LEFT_DEVIATION_LIGHT].setSmoothBrightness(deviateSum[0] / nChannels, args.sampleTime);
    lights[RIGHT_DEVIATION_LIGHT].setSmoothBrightness(deviateSum[1] / nChannels, args.sampleTime);
    lights[LEFT_AMP_LIGHT].setSmoothBrightness(ampSum[0] / nChannels, args.sampleTime);
    lights[RIGHT_AMP_LIGHT].setSmoothBrightness(ampSum[1] / nChannels, args.sampleTime);
  }
};

const int _SKITTER::SIDE_ATTACK_PARAM[SKITTER_SIDES] = {
    _SKITTER::LEFT_ATTACK, _SKITTER::RIGHT_ATTACK};
const int _SKITTER::SIDE_DECAY_PARAM[SKITTER_SIDES] = {
    _SKITTER::LEFT_DECAY, _SKITTER::RIGHT_DECAY};
const int _SKITTER::SIDE_AMP_PARAM[SKITTER_SIDES] = {
    _SKITTER::LEFT_AMP, _SKITTER::RIGHT_AMP};
const int _SKITTER::SIDE_DEVIATE_PARAM[SKITTER_SIDES] = {
    _SKITTER::LEFT_DEVIATE, _SKITTER::RIGHT_DEVIATE};
const int _SKITTER::SIDE_SHAPE_PARAM[SKITTER_SIDES] = {
    _SKITTER::LEFT_SHAPE, _SKITTER::RIGHT_SHAPE};
const int _SKITTER::SIDE_MODE_SWITCH[SKITTER_SIDES] = {
    _SKITTER::LEFT_MODE, _SKITTER::RIGHT_MODE};
const int _SKITTER::SIDE_MANUAL_BUTTON[SKITTER_SIDES] = {
    _SKITTER::LEFT_BUTTON, _SKITTER::RIGHT_BUTTON};
const int _SKITTER::SIDE_TRIGGER_INPUT[SKITTER_SIDES] = {
    _SKITTER::LEFT_TRIGGER_INPUT, _SKITTER::RIGHT_TRIGGER_INPUT};
const int _SKITTER::SIDE_ATTACK_INPUT[SKITTER_SIDES] = {
    _SKITTER::LEFT_ATTACK_INPUT, _SKITTER::RIGHT_ATTACK_INPUT};
const int _SKITTER::SIDE_DECAY_INPUT[SKITTER_SIDES] = {
    _SKITTER::LEFT_DECAY_INPUT, _SKITTER::RIGHT_DECAY_INPUT};
const int _SKITTER::SIDE_AMP_INPUT[SKITTER_SIDES] = {
    _SKITTER::LEFT_AMP_INPUT, _SKITTER::RIGHT_AMP_INPUT};
const int _SKITTER::SIDE_DEVIATE_INPUT[SKITTER_SIDES] = {
    _SKITTER::LEFT_DEVIATE_INPUT, _SKITTER::RIGHT_DEVIATE_INPUT};
const int _SKITTER::SIDE_ENVELOPE_OUTPUT[SKITTER_SIDES] = {
    _SKITTER::LEFT_ENVELOPE_OUT, _SKITTER::RIGHT_ENVELOPE_OUT};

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
        Vec(85.5, 127.2), module, _SKITTER::LEFT_BUTTON, _SKITTER::LEFT_ENVELOPE_LIGHT));
    addParam(createLightParamCentered<VCVLightButton<MediumSimpleLight<WhiteLight>>>(
        Vec(216.7, 127.2), module, _SKITTER::RIGHT_BUTTON, _SKITTER::RIGHT_ENVELOPE_LIGHT));

    /* KNOBS */
    /* left */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(41.7, 147.2), module, _SKITTER::LEFT_ATTACK));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(41.7, 223.1), module, _SKITTER::LEFT_DECAY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(46.8, 319), module, _SKITTER::LEFT_AMP));
    addParam(createParamCentered<Rogan1PWhite>(Vec(93.6, 273.4), module, _SKITTER::LEFT_DEVIATE));
    addParam(createParamCentered<Trimpot>(Vec(75, 190.2), module, _SKITTER::LEFT_SHAPE));
    /* right */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(258.1, 147.2), module, _SKITTER::RIGHT_ATTACK));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(258.1, 223.1), module, _SKITTER::RIGHT_DECAY));
    addParam(createParamCentered<Rogan1PWhite>(Vec(206.4, 273.4), module, _SKITTER::RIGHT_DEVIATE));
    addParam(createParamCentered<Rogan1PWhite>(Vec(253.2, 319), module, _SKITTER::RIGHT_AMP));
    addParam(createParamCentered<Trimpot>(Vec(225, 190.2), module, _SKITTER::RIGHT_SHAPE));

    /* middle */
    addParam(createParamCentered<Rogan1PSWhite>(Vec(150, 190.2), module, _SKITTER::TRAVERSE_RATE));

    /* SWITCHES */
    /* left */
    addParam(createParamCentered<CKSSThree>((Vec(46.7, 90.3)), module, _SKITTER::LEFT_MODE));
    /* right */
    addParam(createParamCentered<CKSSThree>((Vec(253.1, 90.3)), module, _SKITTER::RIGHT_MODE));

    /* INPUTS */
    /* left */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(85.5, 90.3), module, _SKITTER::LEFT_TRIGGER_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(111.6, 163.1), module, _SKITTER::LEFT_ATTACK_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(111.6, 218.2), module, _SKITTER::LEFT_DECAY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(46.7, 273.9), module, _SKITTER::LEFT_AMP_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(93.6, 327.9), module, _SKITTER::LEFT_DEVIATE_INPUT));
    /* right */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(216.7, 90.3), module, _SKITTER::RIGHT_TRIGGER_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(188.7, 163.1), module, _SKITTER::RIGHT_ATTACK_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(188.7, 218.2), module, _SKITTER::RIGHT_DECAY_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(206.4, 327.9), module, _SKITTER::RIGHT_DEVIATE_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(253.1, 273.9), module, _SKITTER::RIGHT_AMP_INPUT));
    /* middle */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(150, 250.5), module, _SKITTER::TRAVERSE_RATE_INPUT));

    /* OUTPUTS */
    /* left */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(46.7, 52.7), module, _SKITTER::LEFT_END_OF_RISE_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(115.2, 52.7), module, _SKITTER::LEFT_ENVELOPE_OUT));
    /* right */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(187.2, 52.7), module, _SKITTER::RIGHT_ENVELOPE_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(253.1, 52.7), module, _SKITTER::RIGHT_END_OF_FALL_OUT));
    /* middle */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150, 128.7), module, _SKITTER::TRAVERSE_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(150, 301), module, _SKITTER::INVERTED_TRAVERSE_OUT));

    /* LEDS */
    /* left */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(66, 52.7), module, _SKITTER::LEFT_END_OF_RISE_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(93.6, 303.5), module, _SKITTER::LEFT_DEVIATION_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(46.7, 293.5), module, _SKITTER::LEFT_AMP_LIGHT));
    /* right */
    // addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(182.2, 80.3), module, _SKITTER::RIGHT_ENVELOPE_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(235, 52.7), module, _SKITTER::RIGHT_END_OF_FALL_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(206.4, 303.5), module, _SKITTER::RIGHT_DEVIATION_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(253.2, 293.5), module, _SKITTER::RIGHT_AMP_LIGHT));
    /* middle */
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(150, 155.2), module, _SKITTER::TRAVERSE_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(150, 273.9), module, _SKITTER::INVERTED_TRAVERSE_LIGHT));
  }
};

Model *model_SKITTER = createModel<_SKITTER, _SKITTERWidget>("SKITTER");
