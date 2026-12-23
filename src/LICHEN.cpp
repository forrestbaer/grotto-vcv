/*
 * Grotto LICHEN - Macro knob changing one voltage into many
 */
#include "plugin.hpp"

struct _LICHEN : Module {
  enum Params {
    KNOBW,
    KNOBZ,
    KNOBY,
    PARAMS_LEN
  };
  enum Inputs {
    CVX,
    CVY,
    INPUTS_LEN
  };
  enum Outputs {
    OUT1,
    OUT2,
    OUT3,
    OUT4,
    OUT5,
    OUT6,
    OUT7,
    OUT8,
    OUT9,
    OUT10,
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
    LIGHTS_LEN
  };

  _LICHEN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    // KNOBW used in middle row outputs, 1 to PI
    configParam(KNOBW, 1.f, 3.1415927f, 1.f, "Omega");
    // KNOBZ used in comparison outputs, -5/5V
    configParam(KNOBZ, -5.f, 5.f, 0.f, "Zeta");
    // KNOBY is macro knob, -5/5V
    configParam(KNOBY, -5.f, 5.f, 0.f, "Macro");

    // CVX normalled to 1V when nothing plugged in
    configInput(CVX, "External X");
    // Added to Macro Knob -5/5V
    configInput(CVY, "Macro CV");

    // X * Y
    configOutput(OUT1, "");
    // pow(X,Y)
    configOutput(OUT2, "");
    // X + Y
    configOutput(OUT3, "");
    // X - Y
    configOutput(OUT4, "");
    // pow(X,W) / Y
    configOutput(OUT5, "");
    // (W + X) / Y
    configOutput(OUT6, "");
    // pow(X * Y, 1/W)
    configOutput(OUT7, "");
    // X * Y zero crossing trigger (5 ms)
    configOutput(OUT8, "");
    // X > Z * Y
    configOutput(OUT9, "");
    // X < Z * Y
    configOutput(OUT10, "");

    configLight(LED1, "");
    configLight(LED2, "");
    configLight(LED3, "");
    configLight(LED4, "");
    configLight(LED5, "");
    configLight(LED6, "");
    configLight(LED7, "");
    configLight(LED8, "");
    configLight(LED9, "");
    configLight(LED10, "");
    configLight(LED11, "");
  }

  /* The outputs are real-valued voltages, so a negative base is only valid
   * for an integer exponent. Return 0V rather than a NaN for out-of-domain
   * operations. */
  static float safePow(float base, float exponent) {
    if (base < 0.f && std::fabs(exponent - std::round(exponent)) > 1e-6f)
      return 0.f;
    float result = std::pow(base, exponent);
    return std::isfinite(result) ? result : 0.f;
  }

  static float safeDiv(float numerator, float denominator) {
    if (std::fabs(denominator) < 1e-6f)
      return 0.f;
    float result = numerator / denominator;
    return std::isfinite(result) ? result : 0.f;
  }

  static float saturateOutput(float voltage) {
    if (!std::isfinite(voltage))
      return 0.f;
    return 5.f * std::tanh(voltage / 5.f);
  }

  int productSign[PORT_MAX_CHANNELS] = {};
  int zeroCrossSamples[PORT_MAX_CHANNELS] = {};

  void process(const ProcessArgs &args) override {
    float w = params[KNOBW].getValue();
    float z = params[KNOBZ].getValue();
    float macro = params[KNOBY].getValue();
    float invW = 1.f / w;
    int pulseLength = std::max(1, (int)std::ceil(args.sampleRate * 0.005f));

    int channels = std::max(inputs[CVX].getChannels(), inputs[CVY].getChannels());
    channels = clamp(channels, 1, PORT_MAX_CHANNELS);

    float maxOutput[OUTPUTS_LEN] = {};
    float maxMacro = 0.f;

    for (int c = 0; c < channels; c++) {
      float x = inputs[CVX].getNormalPolyVoltage(1.f, c);
      float y = macro + inputs[CVY].getNormalPolyVoltage(0.f, c);
      float threshold = z * y;
      float product = x * y;
      float out[OUTPUTS_LEN];

      out[OUT1] = saturateOutput(product);
      out[OUT2] = saturateOutput(safeDiv(y, x));
      out[OUT3] = saturateOutput(x + y);
      out[OUT4] = saturateOutput(x - y);
      out[OUT5] = saturateOutput(safeDiv(safePow(x, w), y));
      out[OUT6] = saturateOutput(safeDiv(w + x, y));
      out[OUT7] = saturateOutput(safePow(x * y, invW));

      // Trigger a 5 ms pulse whenever X * Y changes sign in either direction.
      int sign = product > 0.f ? 1 : (product < 0.f ? -1 : 0);
      if (sign != 0) {
        if (productSign[c] != 0 && sign != productSign[c])
          zeroCrossSamples[c] = pulseLength;
        productSign[c] = sign;
      }
      bool pulseHigh = zeroCrossSamples[c] > 0;
      if (pulseHigh)
        zeroCrossSamples[c]--;
      out[OUT8] = pulseHigh ? 5.f : 0.f;

      out[OUT9] = x > threshold ? 5.f : 0.f;
      out[OUT10] = x < threshold ? 5.f : 0.f;

      for (int i = 0; i < OUTPUTS_LEN; i++) {
        outputs[i].setVoltage(out[i], c);
        maxOutput[i] = std::max(maxOutput[i], std::fabs(out[i]));
      }
      maxMacro = std::max(maxMacro, std::fabs(y));
    }

    for (int i = 0; i < OUTPUTS_LEN; i++) {
      outputs[i].setChannels(channels);
      lights[i].setSmoothBrightness(clamp(maxOutput[i] / 5.f, 0.f, 1.f), args.sampleTime);
    }
    lights[LED11].setSmoothBrightness(clamp(maxMacro / 5.f, 0.f, 1.f), args.sampleTime);
  }
};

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
    addParam(createParamCentered<Rogan1PWhite>(Vec(58.8, 128.3), module, _LICHEN::KNOBW));
    addParam(createParamCentered<Rogan1PWhite>(Vec(125.6, 219.8), module, _LICHEN::KNOBZ));
    addParam(createParamCentered<Rogan6PSWhite>(Vec(75, 301.4), module, _LICHEN::KNOBY));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(25.4, 221.6), module, _LICHEN::CVX));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(125.6, 54.2), module, _LICHEN::CVY));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 54.2), module, _LICHEN::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(58.8, 72.8), module, _LICHEN::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 90.8), module, _LICHEN::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(125.7, 110.3), module, _LICHEN::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 109.3), module, _LICHEN::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 146.3), module, _LICHEN::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(125.7, 164.6), module, _LICHEN::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(25.4, 164.6), module, _LICHEN::OUT8));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(58.8, 183.1), module, _LICHEN::OUT9));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(92.3, 201.4), module, _LICHEN::OUT10));

    /* LEDS */
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(25.4, 28.3), module, _LICHEN::LED1));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(58.8, 49.7), module, _LICHEN::LED2));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(92.3, 64.1), module, _LICHEN::LED3));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(125.7, 85.5), module, _LICHEN::LED4));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(25.4, 85.5), module, _LICHEN::LED5));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(92.3, 117.7), module, _LICHEN::LED6));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(125.7, 137), module, _LICHEN::LED7));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(25.4, 137), module, _LICHEN::LED8));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(58.8, 156.3), module, _LICHEN::LED9));
    addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(92.3, 172.9), module, _LICHEN::LED10));
    addChild(createLightCentered<LargeLight<WhiteLight>>(Vec(52.7, 245), module, _LICHEN::LED11));
  }
};

Model *model_LICHEN = createModel<_LICHEN, _LICHENWidget>("LICHEN");
