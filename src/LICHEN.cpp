/*
 * Grotto LICHEN - macro knob changing one voltage into many.
 */
#include "plugin.hpp"

namespace {

constexpr float LICHEN_TRIGGER_PULSE_SECONDS = 0.005f;

} // namespace

struct _LICHEN : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable.
  enum Params {
    OMEGA,
    ZETA,
    MACRO,
    PARAMS_LEN
  };
  enum Inputs {
    EXTERNAL_X_INPUT,
    MACRO_CV_INPUT,
    INPUTS_LEN
  };
  enum Outputs {
    FOLDED_RING_OUT,
    PHASE_MOD_SINE_OUT,
    FOLDED_QUADRATIC_OUT,
    QUANTIZED_PRODUCT_OUT,
    OMEGA_RATE_SINE_OUT,
    OMEGA_GAIN_FOLD_OUT,
    OMEGA_POWER_SHAPER_OUT,
    XY_CROSSING_TRIGGER_OUT,
    Z_PHASE_MOD_SINE_OUT,
    Z_THRESHOLD_SQUARE_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    FOLDED_RING_LIGHT,
    FOLDED_RING_RED_LIGHT,
    PHASE_MOD_SINE_LIGHT,
    PHASE_MOD_SINE_RED_LIGHT,
    FOLDED_QUADRATIC_LIGHT,
    FOLDED_QUADRATIC_RED_LIGHT,
    QUANTIZED_PRODUCT_LIGHT,
    QUANTIZED_PRODUCT_RED_LIGHT,
    OMEGA_RATE_SINE_LIGHT,
    OMEGA_RATE_SINE_RED_LIGHT,
    OMEGA_GAIN_FOLD_LIGHT,
    OMEGA_GAIN_FOLD_RED_LIGHT,
    OMEGA_POWER_SHAPER_LIGHT,
    OMEGA_POWER_SHAPER_RED_LIGHT,
    XY_CROSSING_TRIGGER_LIGHT,
    Z_PHASE_MOD_SINE_LIGHT,
    Z_PHASE_MOD_SINE_RED_LIGHT,
    Z_THRESHOLD_SQUARE_LIGHT,
    Z_THRESHOLD_SQUARE_RED_LIGHT,
    MACRO_CV_LIGHT,
    MACRO_CV_RED_LIGHT,
    LIGHTS_LEN
  };

  static const int OUTPUT_LIGHT[OUTPUTS_LEN];

  // The trigger output keeps a single white light; all continuous outputs and
  // Macro CV use adjacent green/red light pairs.
  static_assert((int)LIGHTS_LEN == 2 * (int)OUTPUTS_LEN + 1, "Paired lights for continuous outputs plus the trigger light");

  _LICHEN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    // Omega (1 to pi) controls the rate, gain, and exponent of outputs 5-7.
    configParam(OMEGA, 1.f, 3.1415927f, 1.f, "Omega");
    // Zeta is the -5 to +5 V threshold/phase control for outputs 8-10.
    configParam(ZETA, -5.f, 5.f, 0.f, "Zeta");
    // Macro sets Y for all outputs, with CV added below.
    configParam(MACRO, -5.f, 5.f, 0.f, "Macro");

    // X is normalled to +1 V when nothing is plugged in.
    configInput(EXTERNAL_X_INPUT, "External X");
    // Adds to the Macro knob.
    configInput(MACRO_CV_INPUT, "Macro CV");

    // Folded ring modulation: fold(3 * X * Y)
    configOutput(FOLDED_RING_OUT, "Folded ring modulation");
    // Phase-modulated sine: fold(10 * sin(X + Y))
    configOutput(PHASE_MOD_SINE_OUT, "Phase-modulated sine");
    // Folded quadratic: fold(0.5 * X * Y^2)
    configOutput(FOLDED_QUADRATIC_OUT, "Folded quadratic");
    // Quantized product: fold(floor(X * Y))
    configOutput(QUANTIZED_PRODUCT_OUT, "Quantized product");
    // Omega-rate sine: fold(10 * sin(2 * W * X + Y))
    configOutput(OMEGA_RATE_SINE_OUT, "Omega-rate sine");
    // Omega-gain fold: fold(X * Y * W^2)
    configOutput(OMEGA_GAIN_FOLD_OUT, "Omega-gain fold");
    // Omega power shaper: fold(10 * sign(XY) * (|XY| / 5)^W)
    configOutput(OMEGA_POWER_SHAPER_OUT, "Omega power shaper");
    // X * Y crossing Z trigger (5 ms)
    configOutput(XY_CROSSING_TRIGGER_OUT, "X*Y crossing trigger");
    // Z phase-modulated sine: fold(10 * sin(2 * X * Y + 2 * Z))
    configOutput(Z_PHASE_MOD_SINE_OUT, "Z phase-modulated sine");
    // Z threshold square: X * Y > Z ? 5V : -5V
    configOutput(Z_THRESHOLD_SQUARE_OUT, "Z threshold square");

    configLight(FOLDED_RING_LIGHT, "Output 1");
    configLight(PHASE_MOD_SINE_LIGHT, "Output 2");
    configLight(FOLDED_QUADRATIC_LIGHT, "Output 3");
    configLight(QUANTIZED_PRODUCT_LIGHT, "Output 4");
    configLight(OMEGA_RATE_SINE_LIGHT, "Output 5");
    configLight(OMEGA_GAIN_FOLD_LIGHT, "Output 6");
    configLight(OMEGA_POWER_SHAPER_LIGHT, "Output 7");
    configLight(XY_CROSSING_TRIGGER_LIGHT, "Output 8");
    configLight(Z_PHASE_MOD_SINE_LIGHT, "Output 9");
    configLight(Z_THRESHOLD_SQUARE_LIGHT, "Output 10");
    configLight(MACRO_CV_LIGHT, "Macro CV");
  }

  // Soft-saturate continuous outputs toward the +/-10 V range.
  static float saturateOutput(float voltage) {
    if (!std::isfinite(voltage))
      return 0.f;
    return 10.f * std::tanh(voltage / 10.f);
  }

  int lastTriggerSign[PORT_MAX_CHANNELS] = {};
  int triggerSamplesRemaining[PORT_MAX_CHANNELS] = {};

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    for (int c = 0; c < PORT_MAX_CHANNELS; c++) {
      lastTriggerSign[c] = 0;
      triggerSamplesRemaining[c] = 0;
    }
  }

  void process(const ProcessArgs &args) override {
    float omega = params[OMEGA].getValue();
    float zeta = params[ZETA].getValue();
    float macro = params[MACRO].getValue();
    int triggerLengthSamples = std::max(1, (int)std::ceil(args.sampleRate * LICHEN_TRIGGER_PULSE_SECONDS));

    int channels = std::max(inputs[EXTERNAL_X_INPUT].getChannels(), inputs[MACRO_CV_INPUT].getChannels());
    channels = clamp(channels, 1, PORT_MAX_CHANNELS);

    float peakOutput[OUTPUTS_LEN] = {};
    float peakMacro = 0.f;

    for (int c = 0; c < channels; c++) {
      float x = inputs[EXTERNAL_X_INPUT].getNormalPolyVoltage(1.f, c);
      float y = macro + inputs[MACRO_CV_INPUT].getNormalPolyVoltage(0.f, c);
      float product = x * y;
      float outVoltages[OUTPUTS_LEN];

      outVoltages[FOLDED_RING_OUT] = saturateOutput(3.f * product);
      outVoltages[PHASE_MOD_SINE_OUT] = saturateOutput(10.f * std::sin(x + y));
      outVoltages[FOLDED_QUADRATIC_OUT] = saturateOutput(0.5f * x * y * y);
      outVoltages[QUANTIZED_PRODUCT_OUT] = saturateOutput(std::floor(product));
      outVoltages[OMEGA_RATE_SINE_OUT] = saturateOutput(10.f * std::sin(2.f * omega * x + y));
      outVoltages[OMEGA_GAIN_FOLD_OUT] = saturateOutput(product * omega * omega);
      outVoltages[OMEGA_POWER_SHAPER_OUT] = saturateOutput(10.f * std::copysign(std::pow(std::fabs(product) / 5.f, omega), product));

      // Trigger a 5 ms pulse whenever X * Y crosses Z in either direction.
      float crossing = product - zeta;
      int sign = crossing > 0.f ? 1 : (crossing < 0.f ? -1 : 0);
      if (sign != 0) {
        if (lastTriggerSign[c] != 0 && sign != lastTriggerSign[c])
          triggerSamplesRemaining[c] = triggerLengthSamples;
        lastTriggerSign[c] = sign;
      }
      bool pulseHigh = triggerSamplesRemaining[c] > 0;
      if (pulseHigh)
        triggerSamplesRemaining[c]--;
      outVoltages[XY_CROSSING_TRIGGER_OUT] = pulseHigh ? 5.f : 0.f;

      outVoltages[Z_PHASE_MOD_SINE_OUT] = saturateOutput(10.f * std::sin(2.f * product + 2.f * zeta));
      outVoltages[Z_THRESHOLD_SQUARE_OUT] = product > zeta ? 5.f : -5.f;

      for (int i = 0; i < OUTPUTS_LEN; i++) {
        outputs[i].setVoltage(outVoltages[i], c);
        if (std::fabs(outVoltages[i]) > std::fabs(peakOutput[i]))
          peakOutput[i] = outVoltages[i];
      }
      if (std::fabs(y) > std::fabs(peakMacro))
        peakMacro = y;
    }

    // Continuous output lights are signed; the trigger light stays white.
    for (int i = 0; i < OUTPUTS_LEN; i++) {
      outputs[i].setChannels(channels);
      if (i == XY_CROSSING_TRIGGER_OUT)
        lights[OUTPUT_LIGHT[i]].setSmoothBrightness(clamp(peakOutput[i] / 10.f, 0.f, 1.f), args.sampleTime);
      else
        grotto::setSignedLight(this, OUTPUT_LIGHT[i], peakOutput[i] / 10.f, args.sampleTime);
    }
    grotto::setSignedLight(this, MACRO_CV_LIGHT, peakMacro / 5.f, args.sampleTime);
  }
};

const int _LICHEN::OUTPUT_LIGHT[_LICHEN::OUTPUTS_LEN] = {
    _LICHEN::FOLDED_RING_LIGHT,
    _LICHEN::PHASE_MOD_SINE_LIGHT,
    _LICHEN::FOLDED_QUADRATIC_LIGHT,
    _LICHEN::QUANTIZED_PRODUCT_LIGHT,
    _LICHEN::OMEGA_RATE_SINE_LIGHT,
    _LICHEN::OMEGA_GAIN_FOLD_LIGHT,
    _LICHEN::OMEGA_POWER_SHAPER_LIGHT,
    _LICHEN::XY_CROSSING_TRIGGER_LIGHT,
    _LICHEN::Z_PHASE_MOD_SINE_LIGHT,
    _LICHEN::Z_THRESHOLD_SQUARE_LIGHT};

struct _LICHENWidget : ModuleWidget {
  _LICHENWidget(_LICHEN *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/LICHEN.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan1PWhite>(Vec(58.8, 128.3), module, _LICHEN::OMEGA));
    addParam(createParamCentered<Rogan1PWhite>(Vec(125.6, 219.8), module, _LICHEN::ZETA));
    addParam(createParamCentered<Rogan6PSWhite>(Vec(75, 301.4), module, _LICHEN::MACRO));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(25.4, 221.6), module, _LICHEN::EXTERNAL_X_INPUT));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(125.6, 54.2), module, _LICHEN::MACRO_CV_INPUT));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 54.2), module, _LICHEN::FOLDED_RING_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(58.8, 72.8), module, _LICHEN::PHASE_MOD_SINE_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 90.8), module, _LICHEN::FOLDED_QUADRATIC_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(125.7, 110.3), module, _LICHEN::QUANTIZED_PRODUCT_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 109.3), module, _LICHEN::OMEGA_RATE_SINE_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 146.3), module, _LICHEN::OMEGA_GAIN_FOLD_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(125.7, 164.6), module, _LICHEN::OMEGA_POWER_SHAPER_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 164.6), module, _LICHEN::XY_CROSSING_TRIGGER_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(58.8, 183.1), module, _LICHEN::Z_PHASE_MOD_SINE_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 201.4), module, _LICHEN::Z_THRESHOLD_SQUARE_OUT));

    /* LEDS */
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(25.4, 28.3), module, _LICHEN::FOLDED_RING_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(58.8, 49.7), module, _LICHEN::PHASE_MOD_SINE_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(92.3, 64.1), module, _LICHEN::FOLDED_QUADRATIC_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(125.7, 85.5), module, _LICHEN::QUANTIZED_PRODUCT_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(25.4, 85.5), module, _LICHEN::OMEGA_RATE_SINE_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(92.3, 117.7), module, _LICHEN::OMEGA_GAIN_FOLD_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(125.7, 137), module, _LICHEN::OMEGA_POWER_SHAPER_LIGHT));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(25.4, 137), module, _LICHEN::XY_CROSSING_TRIGGER_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(58.8, 156.3), module, _LICHEN::Z_PHASE_MOD_SINE_LIGHT));
    addChild(createLightCentered<SmallLight<GreenRedLight>>(Vec(92.3, 172.9), module, _LICHEN::Z_THRESHOLD_SQUARE_LIGHT));
    addChild(createLightCentered<LargeLight<GreenRedLight>>(Vec(52.7, 245), module, _LICHEN::MACRO_CV_LIGHT));
  }
};

Model *model_LICHEN = createModel<_LICHEN, _LICHENWidget>("LICHEN");
