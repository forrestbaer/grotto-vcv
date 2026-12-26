/*
 * Grotto DRIPS - probable clock divider.
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

constexpr float DRIPS_RATE_MAX = 2093.005f;
constexpr float DRIPS_RATE_MIN = DRIPS_RATE_MAX / 4096.f; // 12 octaves below max
const grotto::ExponentialRange DRIPS_RATE_RANGE(DRIPS_RATE_MIN, DRIPS_RATE_MAX);

constexpr int DRIPS_DIVIDER_COUNT = 8;
constexpr int DRIPS_PRIME_COUNT = 5;

// Order matches the eight divider outputs: upbeat /3, /2, /7, /11, then
// downbeat /2, /3, /11, /7. A divider fires when
// dividerCount % divisor == beat.
struct DividerTiming {
  unsigned int divisor;
  unsigned int beat;
};
constexpr DividerTiming DRIPS_DIVIDER_TIMING[DRIPS_DIVIDER_COUNT] = {
    {3, 2},   // Upbeat /3
    {2, 1},   // Upbeat /2
    {7, 6},   // Upbeat /7
    {11, 10}, // Upbeat /11
    {2, 0},   // Downbeat /2
    {3, 0},   // Downbeat /3
    {11, 0},  // Downbeat /11
    {7, 0},   // Downbeat /7
};

// Prime ratios selectable with KNOB_RATE while an external clock is patched.
constexpr unsigned int DRIPS_PRIMES[DRIPS_PRIME_COUNT] = {2, 3, 5, 7, 11};

} // namespace

struct _DRIPS : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    KNOB_BERNOULLI, // left/right bias, summed with CV_BERNOULLI
    KNOB_RATE,      // clock rate, 0 to 2,093.005hz
    PARAMS_LEN
  };
  enum Inputs {
    CV_EXTCLK,    // external clock input
    CV_RESET,     // reset all dividers
    CV_BERNOULLI, // controls left/right bias together with KNOB_BERNOULLI
    INPUTS_LEN
  };
  enum Outputs {
    OUT_LEFT,  // left side clock * bernoulli
    OUT_RIGHT, // right side clock * bernoulli
    // Left group, top-left to bottom-right.
    UPBEAT_DIV3_OUT,
    UPBEAT_DIV2_OUT,
    UPBEAT_DIV7_OUT,
    UPBEAT_DIV11_OUT,
    // Right group, top-left to bottom-right.
    DOWNBEAT_DIV2_OUT,
    DOWNBEAT_DIV3_OUT,
    DOWNBEAT_DIV11_OUT,
    DOWNBEAT_DIV7_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    UPBEAT_DIV3_LIGHT,
    UPBEAT_DIV2_LIGHT,
    UPBEAT_DIV7_LIGHT,
    UPBEAT_DIV11_LIGHT,
    DOWNBEAT_DIV2_LIGHT,
    DOWNBEAT_DIV3_LIGHT,
    DOWNBEAT_DIV11_LIGHT,
    DOWNBEAT_DIV7_LIGHT,
    LEFT_CLOCK_LIGHT,
    RIGHT_CLOCK_LIGHT,
    CLOCK_ACTIVITY_LIGHT,
    RESET_LIGHT,
    LIGHTS_LEN
  };

  // Parallel to DRIPS_DIVIDER_TIMING.
  static const int DIVIDER_OUTPUT[DRIPS_DIVIDER_COUNT];
  static const int DIVIDER_LIGHT[DRIPS_DIVIDER_COUNT];

  dsp::SchmittTrigger extClockTrigger;
  dsp::SchmittTrigger resetTrigger;
  dsp::PulseGenerator leftPulse;
  dsp::PulseGenerator rightPulse;
  dsp::PulseGenerator dividerPulse[DRIPS_DIVIDER_COUNT];
  dsp::PulseGenerator clockPulse;

  // Current master clock period, in seconds.
  float clockPeriod = 1.f / (DRIPS_RATE_MIN * 64.f);
  // Internal clock phase, in cycles.
  double clockPhase = 0.0;
  // Time since the previous external clock edge.
  float extClockTime = 0.f;
  // Measured period of the external clock, in seconds.
  float extPeriod = 1.f / (DRIPS_RATE_MIN * 64.f);
  // Prime ratio selected by KNOB_RATE in external-clock mode.
  int extRateStep = 0;
  // External edges counted for clock division.
  unsigned int extEdgeCount = 0;
  // Pending sub-ticks and time until the next one for clock multiplication.
  int extSubTicksRemaining = 0;
  float extSubTickTime = 0.f;
  bool extClockHadEdge = false;
  bool extClockWasConnected = false;
  // Number of master ticks since the last reset.
  unsigned int dividerCount = 0;

  _DRIPS() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    configParam(KNOB_BERNOULLI, -5.f, 5.f, 0.f, "Bernoulli bias", " V");
    configParam(KNOB_RATE, 0.f, 1.f, 0.5f, "Clock rate", " Hz", DRIPS_RATE_RANGE.ratio(), DRIPS_RATE_MIN);

    configInput(CV_BERNOULLI, "Bernoulli bias CV");
    configInput(CV_EXTCLK, "External clock");
    configInput(CV_RESET, "Reset dividers");

    configOutput(OUT_LEFT, "Clock (left)");
    configOutput(OUT_RIGHT, "Clock (right)");

    // Left group.
    configOutput(UPBEAT_DIV3_OUT, "Clock upbeat /3");
    configOutput(UPBEAT_DIV2_OUT, "Clock upbeat /2");
    configOutput(UPBEAT_DIV7_OUT, "Clock upbeat /7");
    configOutput(UPBEAT_DIV11_OUT, "Clock upbeat /11");

    // Right group.
    configOutput(DOWNBEAT_DIV2_OUT, "Clock downbeat /2");
    configOutput(DOWNBEAT_DIV3_OUT, "Clock downbeat /3");
    configOutput(DOWNBEAT_DIV11_OUT, "Clock downbeat /11");
    configOutput(DOWNBEAT_DIV7_OUT, "Clock downbeat /7");

    configLight(UPBEAT_DIV3_LIGHT, "Upbeat /3");
    configLight(UPBEAT_DIV2_LIGHT, "Upbeat /2");
    configLight(UPBEAT_DIV7_LIGHT, "Upbeat /7");
    configLight(UPBEAT_DIV11_LIGHT, "Upbeat /11");
    configLight(DOWNBEAT_DIV2_LIGHT, "Downbeat /2");
    configLight(DOWNBEAT_DIV3_LIGHT, "Downbeat /3");
    configLight(DOWNBEAT_DIV11_LIGHT, "Downbeat /11");
    configLight(DOWNBEAT_DIV7_LIGHT, "Downbeat /7");
    configLight(LEFT_CLOCK_LIGHT, "Clock (left)");
    configLight(RIGHT_CLOCK_LIGHT, "Clock (right)");
    configLight(CLOCK_ACTIVITY_LIGHT, "Clock activity");
    configLight(RESET_LIGHT, "Reset");
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    extClockTrigger.reset();
    resetTrigger.reset();
    leftPulse.reset();
    rightPulse.reset();
    for (int i = 0; i < DRIPS_DIVIDER_COUNT; i++)
      dividerPulse[i].reset();
    clockPulse.reset();
    clockPeriod = 1.f / (DRIPS_RATE_MIN * 64.f);
    clockPhase = 0.0;
    extClockTime = 0.f;
    extPeriod = 1.f / (DRIPS_RATE_MIN * 64.f);
    extRateStep = 0;
    extEdgeCount = 0;
    extSubTicksRemaining = 0;
    extSubTickTime = 0.f;
    extClockHadEdge = false;
    extClockWasConnected = false;
    dividerCount = 0;
  }

  void process(const ProcessArgs &args) override {
    for (int i = 0; i < OUTPUTS_LEN; i++)
      outputs[i].setChannels(1);

    resetTrigger.process(inputs[CV_RESET].getVoltage(), 0.1f, 1.f);
    bool resetHigh = resetTrigger.isHigh();

    // Advance the master clock. An external clock, when patched, replaces
    // the internal oscillator.
    bool tick = false;
    bool extClockConnected = inputs[CV_EXTCLK].isConnected();
    if (extClockConnected) {
      if (!extClockWasConnected) {
        // Don't measure the time the cable spent unpatched.
        extClockHadEdge = false;
        extClockTime = 0.f;
        extRateStep = 0;
        extEdgeCount = 0;
        extSubTicksRemaining = 0;
        extSubTickTime = 0.f;
      }

      // In external-clock mode, RATE selects one of the prime ratios.
      float rate = clamp(params[KNOB_RATE].getValue(), 0.f, 1.f);
      // The knob's centre is unity; each 0.1 step selects another prime (or
      // its reciprocal).
      int step = (int)std::round((rate - 0.5f) * 2.f * DRIPS_PRIME_COUNT);
      step = clamp(step, -DRIPS_PRIME_COUNT, DRIPS_PRIME_COUNT);
      if (step != extRateStep) {
        extRateStep = step;
        extEdgeCount = 0;
        extSubTicksRemaining = 0;
        extSubTickTime = 0.f;
      }
      float ratio = 1.f;
      if (step > 0)
        ratio = (float)DRIPS_PRIMES[step - 1];
      else if (step < 0)
        ratio = 1.f / (float)DRIPS_PRIMES[-step - 1];
      clockPeriod = std::max(extPeriod / ratio, args.sampleTime);

      bool rising = extClockTrigger.process(inputs[CV_EXTCLK].getVoltage(), 0.1f, 1.f);
      extClockTime += args.sampleTime;
      if (rising) {
        bool firstEdge = !extClockHadEdge;
        if (!firstEdge && extClockTime >= args.sampleTime && extClockTime < 10.f) {
          extPeriod = extClockTime;
          clockPeriod = std::max(extPeriod / ratio, args.sampleTime);
        }
        extClockTime = 0.f;
        extClockHadEdge = true;

        if (step > 0) {
          // The input edge is the first tick of the multiplied clock.
          int multiplier = (int)DRIPS_PRIMES[step - 1];
          tick = true;
          extSubTicksRemaining = firstEdge ? 0 : multiplier - 1;
          extSubTickTime = clockPeriod;
        } else if (step == 0) {
          tick = true;
        } else {
          unsigned int divisor = DRIPS_PRIMES[-step - 1];
          if (extEdgeCount % divisor == 0)
            tick = true;
          extEdgeCount++;
        }
      } else if (extSubTicksRemaining > 0) {
        extSubTickTime -= args.sampleTime;
        if (extSubTickTime <= 0.f) {
          tick = true;
          extSubTicksRemaining--;
          extSubTickTime += clockPeriod;
        }
      }
    } else {
      if (extClockWasConnected) {
        extClockTrigger.reset();
        extClockHadEdge = false;
        extClockTime = 0.f;
      }
      float rate = clamp(params[KNOB_RATE].getValue(), 0.f, 1.f);
      float frequency = DRIPS_RATE_RANGE.valueAt(rate);
      clockPeriod = 1.f / frequency;
      clockPhase += frequency * args.sampleTime;
      if (clockPhase >= 1.0) {
        clockPhase -= std::floor(clockPhase);
        tick = true;
      }
    }
    extClockWasConnected = extClockConnected;

    if (resetHigh) {
      // Reset holds every divider at its first beat and silences the module.
      dividerCount = 0;
      leftPulse.reset();
      rightPulse.reset();
      for (int i = 0; i < DRIPS_DIVIDER_COUNT; i++)
        dividerPulse[i].reset();
      clockPulse.reset();
      extEdgeCount = 0;
      extSubTicksRemaining = 0;
      extSubTickTime = 0.f;
      tick = false;
    } else if (tick) {
      float period = clockPeriod;
      unsigned int beat = dividerCount;
      for (int i = 0; i < DRIPS_DIVIDER_COUNT; i++) {
        const DividerTiming &timing = DRIPS_DIVIDER_TIMING[i];
        if (beat % timing.divisor == timing.beat)
          dividerPulse[i].trigger(0.5f * timing.divisor * period);
      }

      // Each side independently skips or passes the tick.
      float bias = params[KNOB_BERNOULLI].getValue() + inputs[CV_BERNOULLI].getNormalVoltage(0.f);
      float leftChance = clamp(0.5f - bias * 0.1f, 0.f, 1.f);
      float rightChance = clamp(0.5f + bias * 0.1f, 0.f, 1.f);
      float gateLength = 0.5f * period;
      if (random::uniform() < leftChance)
        leftPulse.trigger(gateLength);
      if (random::uniform() < rightChance)
        rightPulse.trigger(gateLength);
      clockPulse.trigger(std::max(0.02f, 0.5f * period));
      dividerCount++;
    }

    bool leftHigh = leftPulse.process(args.sampleTime);
    bool rightHigh = rightPulse.process(args.sampleTime);
    outputs[OUT_LEFT].setVoltage(leftHigh ? 10.f : 0.f);
    outputs[OUT_RIGHT].setVoltage(rightHigh ? 10.f : 0.f);
    lights[LEFT_CLOCK_LIGHT].setSmoothBrightness(leftHigh ? 1.f : 0.f, args.sampleTime);
    lights[RIGHT_CLOCK_LIGHT].setSmoothBrightness(rightHigh ? 1.f : 0.f, args.sampleTime);

    for (int i = 0; i < DRIPS_DIVIDER_COUNT; i++) {
      bool high = dividerPulse[i].process(args.sampleTime);
      outputs[DIVIDER_OUTPUT[i]].setVoltage(high ? 10.f : 0.f);
      lights[DIVIDER_LIGHT[i]].setSmoothBrightness(high ? 1.f : 0.f, args.sampleTime);
    }

    bool clockHigh = clockPulse.process(args.sampleTime);
    lights[CLOCK_ACTIVITY_LIGHT].setSmoothBrightness(clockHigh ? 1.f : 0.f, args.sampleTime);
    lights[RESET_LIGHT].setSmoothBrightness(resetHigh ? 1.f : 0.f, args.sampleTime);
  }
};

const int _DRIPS::DIVIDER_OUTPUT[DRIPS_DIVIDER_COUNT] = {
    _DRIPS::UPBEAT_DIV3_OUT,
    _DRIPS::UPBEAT_DIV2_OUT,
    _DRIPS::UPBEAT_DIV7_OUT,
    _DRIPS::UPBEAT_DIV11_OUT,
    _DRIPS::DOWNBEAT_DIV2_OUT,
    _DRIPS::DOWNBEAT_DIV3_OUT,
    _DRIPS::DOWNBEAT_DIV11_OUT,
    _DRIPS::DOWNBEAT_DIV7_OUT,
};
const int _DRIPS::DIVIDER_LIGHT[DRIPS_DIVIDER_COUNT] = {
    _DRIPS::UPBEAT_DIV3_LIGHT,
    _DRIPS::UPBEAT_DIV2_LIGHT,
    _DRIPS::UPBEAT_DIV7_LIGHT,
    _DRIPS::UPBEAT_DIV11_LIGHT,
    _DRIPS::DOWNBEAT_DIV2_LIGHT,
    _DRIPS::DOWNBEAT_DIV3_LIGHT,
    _DRIPS::DOWNBEAT_DIV11_LIGHT,
    _DRIPS::DOWNBEAT_DIV7_LIGHT,
};

struct _DRIPSWidget : ModuleWidget {
  _DRIPSWidget(_DRIPS *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/DRIPS.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PWhite>(Vec(75, 95.4), module, _DRIPS::KNOB_BERNOULLI));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(75, 294.4), module, _DRIPS::KNOB_RATE));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(75, 49), module, _DRIPS::CV_BERNOULLI));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(23.6, 343.7), module, _DRIPS::CV_EXTCLK));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(124.9, 343.7), module, _DRIPS::CV_RESET));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(20.3, 91.1), module, _DRIPS::OUT_LEFT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(129.8, 91.1), module, _DRIPS::OUT_RIGHT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(20.3, 157), module, _DRIPS::UPBEAT_DIV3_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(54.8, 142.3), module, _DRIPS::UPBEAT_DIV2_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(20.3, 216.9), module, _DRIPS::UPBEAT_DIV7_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(54.8, 202.2), module, _DRIPS::UPBEAT_DIV11_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(95.3, 142.3), module, _DRIPS::DOWNBEAT_DIV2_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(129.7, 157), module, _DRIPS::DOWNBEAT_DIV3_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(95.3, 202.2), module, _DRIPS::DOWNBEAT_DIV11_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(129.7, 216.9), module, _DRIPS::DOWNBEAT_DIV7_OUT));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.2, 184.9), module, _DRIPS::UPBEAT_DIV3_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(54.8, 170.3), module, _DRIPS::UPBEAT_DIV2_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.2, 244.8), module, _DRIPS::UPBEAT_DIV7_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(54.8, 230.4), module, _DRIPS::UPBEAT_DIV11_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(95.3, 170.3), module, _DRIPS::DOWNBEAT_DIV2_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 184.9), module, _DRIPS::DOWNBEAT_DIV3_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(95.3, 230.4), module, _DRIPS::DOWNBEAT_DIV11_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 244.8), module, _DRIPS::DOWNBEAT_DIV7_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.3, 110.8), module, _DRIPS::LEFT_CLOCK_LIGHT));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 110.8), module, _DRIPS::RIGHT_CLOCK_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(14.6, 323.1), module, _DRIPS::CLOCK_ACTIVITY_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(133.9, 323.1), module, _DRIPS::RESET_LIGHT));
  }
};

Model *model_DRIPS = createModel<_DRIPS, _DRIPSWidget>("DRIPS");
