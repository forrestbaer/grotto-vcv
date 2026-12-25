/*
 * Grotto DRIPS - probable clock divider.
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

static const float DRIPS_RATE_MAX = 2093.005f;
static const float DRIPS_RATE_MIN = DRIPS_RATE_MAX / 4096.f; // 12 octaves below max
static const grotto::ExponentialRange DRIPS_RATE_RANGE(DRIPS_RATE_MIN, DRIPS_RATE_MAX);

/* Order matches OUT1..OUT8 (upbeat group, then downbeat group). */
static const unsigned int DRIPS_DIVISORS[8] = {3, 2, 7, 11, 2, 3, 11, 7};
static const unsigned int DRIPS_BEATS[8] = {2, 1, 6, 10, 0, 0, 0, 0};
/* Prime ratios selectable with KNOB_RATE while an external clock is patched. */
static const unsigned int DRIPS_PRIMES[5] = {2, 3, 5, 7, 11};

struct _DRIPS : Module {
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
    /* left group, TL to BR */
    OUT1, // clock upbeat/3
    OUT2, // clock upbeat/2
    OUT3, // clock upbeat/7
    OUT4, // clock upbeat/11
    /* right group, TL to BR */
    OUT5, // clock downbeat/2
    OUT6, // clock downbeat/3
    OUT7, // clock downbeat/11
    OUT8, // clock downbeat/7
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
    LED9,
    LED10,
    LED11,
    LED12,
    LIGHTS_LEN
  };

  dsp::SchmittTrigger extClockTrigger;
  dsp::SchmittTrigger resetTrigger;
  dsp::PulseGenerator leftPulse;
  dsp::PulseGenerator rightPulse;
  dsp::PulseGenerator dividerPulse[8];
  dsp::PulseGenerator clockPulse;

  /* Current master clock period, in seconds. */
  float clockPeriod = 1.f / (DRIPS_RATE_MIN * 64.f);
  /* Internal clock phase, in cycles. */
  double clockPhase = 0.0;
  /* Time since the previous external clock edge. */
  float extClockTime = 0.f;
  /* Measured period of the external clock, in seconds. */
  float extPeriod = 1.f / (DRIPS_RATE_MIN * 64.f);
  /* Prime ratio selected by KNOB_RATE in external-clock mode. */
  int extRateStep = 0;
  /* External edges counted for clock division. */
  unsigned int extEdgeCount = 0;
  /* Pending sub-ticks and time until the next one for clock multiplication. */
  int extSubTicksRemaining = 0;
  float extSubTickTime = 0.f;
  bool extClockHadEdge = false;
  bool extClockWasConnected = false;
  /* Number of master ticks since the last reset. */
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

    /* left */
    configOutput(OUT1, "Clock upbeat /3");
    configOutput(OUT2, "Clock upbeat /2");
    configOutput(OUT3, "Clock upbeat /7");
    configOutput(OUT4, "Clock upbeat /11");

    /* right */
    configOutput(OUT5, "Clock downbeat /2");
    configOutput(OUT6, "Clock downbeat /3");
    configOutput(OUT7, "Clock downbeat /11");
    configOutput(OUT8, "Clock downbeat /7");

    configLight(LED1, "Upbeat /3");
    configLight(LED2, "Upbeat /2");
    configLight(LED3, "Upbeat /7");
    configLight(LED4, "Upbeat /11");
    configLight(LED5, "Downbeat /2");
    configLight(LED6, "Downbeat /3");
    configLight(LED7, "Downbeat /11");
    configLight(LED8, "Downbeat /7");
    configLight(LED9, "Clock (left)");
    configLight(LED10, "Clock (right)");
    configLight(LED11, "Clock activity");
    configLight(LED12, "Reset");
  }

  void onReset() override {
    extClockTrigger.reset();
    resetTrigger.reset();
    leftPulse.reset();
    rightPulse.reset();
    for (int i = 0; i < 8; i++)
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

    /* Advance the master clock. An external clock, when patched, replaces
     * the internal oscillator. */
    bool tick = false;
    bool extClockConnected = inputs[CV_EXTCLK].isConnected();
    if (extClockConnected) {
      if (!extClockWasConnected) {
        /* Don't measure the time the cable spent unpatched. */
        extClockHadEdge = false;
        extClockTime = 0.f;
        extRateStep = 0;
        extEdgeCount = 0;
        extSubTicksRemaining = 0;
        extSubTickTime = 0.f;
      }

      /* In external-clock mode, RATE selects one of the prime ratios. */
      float rate = clamp(params[KNOB_RATE].getValue(), 0.f, 1.f);
      int step = (int)std::round((rate - 0.5f) * 10.f);
      step = clamp(step, -5, 5);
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
          /* The input edge is the first tick of the multiplied clock. */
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
      float frequency = DRIPS_RATE_RANGE.map(rate);
      clockPeriod = 1.f / frequency;
      clockPhase += frequency * args.sampleTime;
      if (clockPhase >= 1.0) {
        clockPhase -= std::floor(clockPhase);
        tick = true;
      }
    }
    extClockWasConnected = extClockConnected;

    if (resetHigh) {
      /* Reset holds every divider at its first beat and silences the module. */
      dividerCount = 0;
      leftPulse.reset();
      rightPulse.reset();
      for (int i = 0; i < 8; i++)
        dividerPulse[i].reset();
      clockPulse.reset();
      extEdgeCount = 0;
      extSubTicksRemaining = 0;
      extSubTickTime = 0.f;
      tick = false;
    } else if (tick) {
      float period = clockPeriod;
      unsigned int beat = dividerCount;
      for (int i = 0; i < 8; i++) {
        if (beat % DRIPS_DIVISORS[i] == DRIPS_BEATS[i])
          dividerPulse[i].trigger(0.5f * DRIPS_DIVISORS[i] * period);
      }

      /* Each side independently skips or passes the tick. */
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
    lights[LED9].setSmoothBrightness(leftHigh ? 1.f : 0.f, args.sampleTime);
    lights[LED10].setSmoothBrightness(rightHigh ? 1.f : 0.f, args.sampleTime);

    for (int i = 0; i < 8; i++) {
      bool high = dividerPulse[i].process(args.sampleTime);
      outputs[OUT1 + i].setVoltage(high ? 10.f : 0.f);
      lights[LED1 + i].setSmoothBrightness(high ? 1.f : 0.f, args.sampleTime);
    }

    bool clockHigh = clockPulse.process(args.sampleTime);
    lights[LED11].setSmoothBrightness(clockHigh ? 1.f : 0.f, args.sampleTime);
    lights[LED12].setSmoothBrightness(resetHigh ? 1.f : 0.f, args.sampleTime);
  }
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
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(20.3, 157), module, _DRIPS::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(54.8, 142.3), module, _DRIPS::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(20.3, 216.9), module, _DRIPS::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(54.8, 202.2), module, _DRIPS::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(95.3, 142.3), module, _DRIPS::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(129.7, 157), module, _DRIPS::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(95.3, 202.2), module, _DRIPS::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(129.7, 216.9), module, _DRIPS::OUT8));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.2, 184.9), module, _DRIPS::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(54.8, 170.3), module, _DRIPS::LED2));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.2, 244.8), module, _DRIPS::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(54.8, 230.4), module, _DRIPS::LED4));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(95.3, 170.3), module, _DRIPS::LED5));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 184.9), module, _DRIPS::LED6));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(95.3, 230.4), module, _DRIPS::LED7));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 244.8), module, _DRIPS::LED8));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(20.3, 110.8), module, _DRIPS::LED9));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(129.7, 110.8), module, _DRIPS::LED10));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(14.6, 323.1), module, _DRIPS::LED11));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(133.9, 323.1), module, _DRIPS::LED12));
  }
};

Model *model_DRIPS = createModel<_DRIPS, _DRIPSWidget>("DRIPS");
