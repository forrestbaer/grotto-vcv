/*
 * Grotto BASIN - Quad triangle VCO/LFO.
 *
 *  A_|_B
 *  C | D
 *
 *  - rate   - v/Oct frequency, 0V = C4-C8, A's rate normalled to other rate cv
 *  - phase  - phase shift/modulate signal, 0 - 360d
 *  - level  - 0-2x attenuverter: CV +/-5V = +/-1x (normalled to +5V)
 *  - mod    - Phase / Off / Amp from the previous quadrant
 *             (A<-D, B<-A, C<-B, D<-C)
 *  - sync   - hard sync: rising edge resets all quadrant phases
 *  - basin  - wavefolder mostly
 *
 */
#include "plugin.hpp"

struct _BASIN : Module {
  enum Params {
    KNOB1,
    KNOB2,
    KNOB3,
    KNOB4,
    KNOB5,
    KNOB6,
    KNOB7,
    KNOB8,
    KNOB9,
    KNOB10,
    KNOB11,
    KNOB12,
    BASINKNOB,
    MODSW1,
    MODSW2,
    MODSW3,
    MODSW4,
    PARAMS_LEN
  };
  enum Inputs {
    CV1,
    CV2,
    CV3,
    CV4,
    CV5,
    CV6,
    CV7,
    CV8,
    CV9,
    CV10,
    CV11,
    CV12,
    CVBASIN,
    CVRESET,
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
    LIGHTS_LEN
  };

  static const int RATE_PARAM[4];
  static const int PHASE_PARAM[4];
  static const int LEVEL_PARAM[4];
  static const int MOD_SWITCH[4];
  static const int RATE_CV[4];
  static const int PHASE_CV[4];
  static const int LEVEL_CV[4];
  static const int VOICE_OUT[4];
  static const int VOICE_LED[4];

  static const int PAIR_A[6];
  static const int PAIR_B[6];

  // 0 = additive pair average, 1 = ring modulation.
  static const int CENTER_MODE[6];
  static const int CENTER_OUT[6];
  static const int CENTER_LED[6];

  float phase[4][PORT_MAX_CHANNELS] = {};
  float lastWave[4][PORT_MAX_CHANNELS] = {};
  float smoothBasin[PORT_MAX_CHANNELS] = {};
  dsp::SchmittTrigger syncTrigger[PORT_MAX_CHANNELS];

  _BASIN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    static const char *voiceName[4] = {"A", "B", "C", "D"};
    for (int v = 0; v < 4; v++) {
      std::string n = voiceName[v];
      configParam(RATE_PARAM[v], -12.f, 4.f, 0.f, n + " rate", " Hz", 2.f, dsp::FREQ_C4);
      configParam(PHASE_PARAM[v], 0.f, 360.f, 0.f, n + " phase", "\xC2\xB0");
      configParam(LEVEL_PARAM[v], 0.f, 2.f, 1.f, n + " level", "x");
      configSwitch(MOD_SWITCH[v], 0.f, 2.f, 1.f, n + " mod", {"Phase", "Off", "Amp"});
      if (v == 0)
        configInput(RATE_CV[v], n + " rate CV (1V/oct)");
      else
        configInput(RATE_CV[v], n + " rate CV (1V/oct, normalled to A)");
      configInput(PHASE_CV[v], n + " phase CV (10V = 360\xC2\xB0)");
      configInput(LEVEL_CV[v], n + " level CV (+/-5V = +/-1x, normalled +5V)");
      configOutput(VOICE_OUT[v], n + " voice");
      configLight(VOICE_LED[v], n + " level");
    }

    configParam(BASINKNOB, 0.f, 100.f, 0.f, "Basin", "%");
    configInput(CVBASIN, "Basin CV (10V = 100%)");
    configInput(CVRESET, "Reset/Sync");

    static const char *pairName[6] = {
        "A+B sum (top)",
        "A+C sum (left)",
        "A+D ringmod (diag, tl<->br)",
        "B+C ringmod (diag, tr<->bl)",
        "B+D sum (right)",
        "C+D sum (bottom)"};
    for (int i = 0; i < 6; i++) {
      configOutput(CENTER_OUT[i], pairName[i]);
      configLight(CENTER_LED[i], pairName[i]);
    }
  }

  static float wavefold(float x, float gain) {
    float t = (x * gain + 1.f) * 0.25f;
    return 2.f * std::fabs(2.f * (t - std::floor(t + 0.5f))) - 1.f;
  }

  // Triangle wave: zero at phase 0 and rising, peak at 0.25.
  static float triangleWave(float p) {
    float q = p + 0.25f;
    q -= std::floor(q);
    return 1.f - 4.f * std::fabs(q - 0.5f);
  }

  void process(const ProcessArgs &args) override {
    // A poly signal on any control makes all four voices run in that many
    // channels. Monophonic inputs fan out via getPolyVoltage.
    int channels = 1;
    for (int i = 0; i < INPUTS_LEN; i++)
      channels = std::max(channels, (int)inputs[i].getChannels());
    channels = clamp(channels, 1, PORT_MAX_CHANNELS);

    float lightMax[LIGHTS_LEN] = {};
    float maxFreq = std::min(dsp::FREQ_C4 * 16.f, args.sampleRate * 0.45f);

    int mod[4];
    for (int v = 0; v < 4; v++)
      mod[v] = clamp((int)std::round(params[MOD_SWITCH[v]].getValue()), 0, 2);

    for (int c = 0; c < channels; c++) {
      // Basin: knob + CV
      float basinTarget = params[BASINKNOB].getValue() * 0.01f + inputs[CVBASIN].getPolyVoltage(c) * 0.1f;
      basinTarget = clamp(basinTarget, 0.f, 1.f);
      smoothBasin[c] += (basinTarget - smoothBasin[c]) * std::min(1.f, args.sampleTime * 30.f);
      smoothBasin[c] = clamp(smoothBasin[c], 0.f, 1.f);
      float basin = smoothBasin[c];
      float foldGain = 1.f + 4.f * basin;
      bool sync = syncTrigger[c].process(inputs[CVRESET].getPolyVoltage(c), 0.1f, 1.f);

      float freq[4], step[4], phaseOffset[4], level[4], modSignal[4];

      for (int v = 0; v < 4; v++) {
        // Rate: knob in octaves above C4 + 1 V/oct CV. B, C and D inherit
        // A's rate CV unless they have their own cable.
        float rateCv = inputs[RATE_CV[v]].getPolyVoltage(c);
        if (v > 0 && !inputs[RATE_CV[v]].isConnected())
          rateCv = inputs[RATE_CV[0]].getPolyVoltage(c);
        float rate = params[RATE_PARAM[v]].getValue() + rateCv;
        rate = clamp(rate, -48.f, 4.f);
        float f = dsp::FREQ_C4 * std::exp2(rate);
        f = clamp(f, 1e-4f, maxFreq);
        freq[v] = f;
        step[v] = f * args.sampleTime;

        // Phase: knob degrees + 36 degrees per volt of CV, kept in turns.
        float degrees = params[PHASE_PARAM[v]].getValue() + inputs[PHASE_CV[v]].getPolyVoltage(c) * 36.f;
        phaseOffset[v] = degrees * (1.f / 360.f);

        // Level attenuverter: the knob scales a bipolar CV. The CV is
        // normalled to +5V, so an unpatched input leaves the knob in charge.
        float levelCv = inputs[LEVEL_CV[v]].getNormalPolyVoltage(5.f, c) * 0.2f;
        float l = params[LEVEL_PARAM[v]].getValue() * levelCv;
        level[v] = clamp(l, -2.f, 2.f);

        // Normalled link: each quadrant listens to the previous quadrant's
        // output from the last sample (A listens to D). Keep the modulation
        // signal within +/-1 so boosted LEVELs don't overdrive its depth.
        modSignal[v] = clamp(lastWave[(v + 3) & 3][c], -1.f, 1.f);
      }

      // Advance the oscillators. At zero Basin they run free. Above zero the
      // Kuramoto mean-field pull is added, scaled per voice so it remains
      // meaningful at both LFO and audio rates.
      if (basin > 0.f) {
        float cs[4], sn[4], sumCos = 0.f, sumSin = 0.f;
        for (int v = 0; v < 4; v++) {
          float a = 2.f * (float)M_PI * phase[v][c];
          cs[v] = std::cos(a);
          sn[v] = std::sin(a);
          sumCos += cs[v];
          sumSin += sn[v];
        }
        for (int v = 0; v < 4; v++) {
          float pull = (sumSin * cs[v] - sumCos * sn[v]) * 0.25f;
          float couplingHz = basin * (4.f + 0.02f * freq[v]);
          phase[v][c] += args.sampleTime * (freq[v] + couplingHz * pull);
        }
      } else {
        for (int v = 0; v < 4; v++)
          phase[v][c] += step[v];
      }

      // Hard sync restarts all four cores on the same edge. The per-voice
      // phase offsets still apply when the waveforms are read out.
      if (sync) {
        for (int v = 0; v < 4; v++)
          phase[v][c] = 0.f;
      }

      float wave[4];
      for (int v = 0; v < 4; v++) {
        float p = phase[v][c];
        p -= std::floor(p);
        phase[v][c] = p;
        p += phaseOffset[v];
        p -= std::floor(p);

        if (mod[v] == 0) {
          // Phase modulation: +/-0.25 turn at full modulator level.
          p += 0.25f * modSignal[v];
          p -= std::floor(p);
        }
        float w = level[v] * triangleWave(p);
        if (mod[v] == 2)
          // Amplitude modulation: unipolar envelope from the previous voice.
          w *= 0.5f + 0.5f * modSignal[v];
        wave[v] = w;
        lastWave[v][c] = w;
        outputs[VOICE_OUT[v]].setVoltage(5.f * wave[v], c);
        lightMax[VOICE_LED[v]] = std::max(lightMax[VOICE_LED[v]], std::min(1.f, std::fabs(wave[v])));
      }

      // Six center mixes (additive edges, ring-modulated diagonals), folded
      // by the Basin macro. Normalize the folder input by the pair's level so
      // zero Basin stays clean at any attenuverter setting.
      for (int i = 0; i < 6; i++) {
        float a = wave[PAIR_A[i]];
        float b = wave[PAIR_B[i]];
        float la = level[PAIR_A[i]];
        float lb = level[PAIR_B[i]];
        float y, scale;
        if (CENTER_MODE[i] == 0) {
          y = 0.5f * (a + b);
          scale = std::max(std::fabs(la), std::fabs(lb));
        } else {
          y = a * b;
          scale = std::fabs(la * lb);
        }
        y = scale > 0.f ? wavefold(y / scale, foldGain) * scale : 0.f;
        outputs[CENTER_OUT[i]].setVoltage(5.f * y, c);
        lightMax[CENTER_LED[i]] = std::max(lightMax[CENTER_LED[i]], std::min(1.f, std::fabs(y)));
      }
    }

    for (int i = 0; i < OUTPUTS_LEN; i++)
      outputs[i].setChannels(channels);
    for (int i = 0; i < LIGHTS_LEN; i++)
      lights[i].setSmoothBrightness(lightMax[i], args.sampleTime);
  }
};

const int _BASIN::RATE_PARAM[4] = {_BASIN::KNOB2, _BASIN::KNOB5, _BASIN::KNOB8, _BASIN::KNOB11};
const int _BASIN::PHASE_PARAM[4] = {_BASIN::KNOB1, _BASIN::KNOB4, _BASIN::KNOB7, _BASIN::KNOB10};
const int _BASIN::LEVEL_PARAM[4] = {_BASIN::KNOB3, _BASIN::KNOB6, _BASIN::KNOB9, _BASIN::KNOB12};
const int _BASIN::MOD_SWITCH[4] = {_BASIN::MODSW1, _BASIN::MODSW2, _BASIN::MODSW3, _BASIN::MODSW4};
const int _BASIN::RATE_CV[4] = {_BASIN::CV5, _BASIN::CV6, _BASIN::CV7, _BASIN::CV8};
const int _BASIN::PHASE_CV[4] = {_BASIN::CV1, _BASIN::CV4, _BASIN::CV9, _BASIN::CV12};
const int _BASIN::LEVEL_CV[4] = {_BASIN::CV2, _BASIN::CV3, _BASIN::CV10, _BASIN::CV11};
const int _BASIN::VOICE_OUT[4] = {_BASIN::OUT1, _BASIN::OUT2, _BASIN::OUT9, _BASIN::OUT10};
const int _BASIN::VOICE_LED[4] = {_BASIN::LED1, _BASIN::LED2, _BASIN::LED9, _BASIN::LED10};

const int _BASIN::PAIR_A[6] = {0, 0, 0, 1, 1, 2};
const int _BASIN::PAIR_B[6] = {1, 2, 3, 2, 3, 3};
const int _BASIN::CENTER_MODE[6] = {0, 0, 1, 1, 0, 0};
const int _BASIN::CENTER_OUT[6] = {_BASIN::OUT3, _BASIN::OUT4, _BASIN::OUT5, _BASIN::OUT6, _BASIN::OUT7, _BASIN::OUT8};
const int _BASIN::CENTER_LED[6] = {_BASIN::LED3, _BASIN::LED5, _BASIN::LED7, _BASIN::LED4, _BASIN::LED6, _BASIN::LED8};

struct _BASINWidget : ModuleWidget {
  _BASINWidget(_BASIN *module) {
    setModule(module);
    setPanel(createPanel(asset::plugin(pluginInstance, "res/BASIN.svg")));

    /* SCREWS */
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    /* KNOBS */
    addParam(createParamCentered<Rogan2PWhite>(Vec(57.2, 73.9), module, _BASIN::KNOB1));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(38.2, 133.6), module, _BASIN::KNOB2));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(117.7, 119.8), module, _BASIN::KNOB3));

    addParam(createParamCentered<Rogan2PWhite>(Vec(274.6, 73.9), module, _BASIN::KNOB4));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(293.6, 133.6), module, _BASIN::KNOB5));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(212.3, 119.8), module, _BASIN::KNOB6));

    addParam(createParamCentered<Rogan2PWhite>(Vec(57.2, 306.1), module, _BASIN::KNOB7));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(38.2, 246.4), module, _BASIN::KNOB8));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(117.7, 260.6), module, _BASIN::KNOB9));

    addParam(createParamCentered<Rogan2PWhite>(Vec(274.6, 306.1), module, _BASIN::KNOB10));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(293.6, 246.4), module, _BASIN::KNOB11));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(212.3, 260.6), module, _BASIN::KNOB12));

    addParam(createParamCentered<Rogan5PSGray>(Vec(165, 190), module, _BASIN::BASINKNOB));

    /* SWITCHES */
    addParam(createParamCentered<CKSSThree>((Vec(79.3, 111.9)), module, _BASIN::MODSW1));
    addParam(createParamCentered<CKSSThree>((Vec(252.6, 111.9)), module, _BASIN::MODSW2));
    addParam(createParamCentered<CKSSThree>((Vec(79.3, 266)), module, _BASIN::MODSW3));
    addParam(createParamCentered<CKSSThree>((Vec(252.6, 266)), module, _BASIN::MODSW4));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.9, 48), module, _BASIN::CV1));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(149.4, 88), module, _BASIN::CV2));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(180.6, 88), module, _BASIN::CV3));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(165, 62), module, _BASIN::CVRESET));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(228.1, 48), module, _BASIN::CV4));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(86, 155.3), module, _BASIN::CV5));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(245.8, 155.3), module, _BASIN::CV6));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(86, 224.7), module, _BASIN::CV7));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(245.8, 224.7), module, _BASIN::CV8));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.9, 332), module, _BASIN::CV9));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(149.4, 292), module, _BASIN::CV10));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(180.6, 292), module, _BASIN::CV11));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(228.1, 332), module, _BASIN::CV12));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(165, 320), module, _BASIN::CVBASIN));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(133.4, 48), module, _BASIN::OUT1));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(196.6, 48), module, _BASIN::OUT2));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(165, 139.3), module, _BASIN::OUT3));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(55.4, 190), module, _BASIN::OUT4));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(122.2, 190), module, _BASIN::OUT5));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(207.8, 190), module, _BASIN::OUT6));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(274.6, 190), module, _BASIN::OUT7));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(165, 240.7), module, _BASIN::OUT8));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(133.4, 332), module, _BASIN::OUT9));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(196.6, 332), module, _BASIN::OUT10));

    /* LEDS */
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(117.7, 73.9), module, _BASIN::LED1));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(212.3, 73.9), module, _BASIN::LED2));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(134.1, 159.1), module, _BASIN::LED3));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(195.9, 159.1), module, _BASIN::LED4));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(86, 190), module, _BASIN::LED5));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(238.7, 190), module, _BASIN::LED6));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(134.1, 220.9), module, _BASIN::LED7));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(195.9, 220.9), module, _BASIN::LED8));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(117.7, 306.1), module, _BASIN::LED9));
    addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(212.3, 306.1), module, _BASIN::LED10));
  }
};

Model *model_BASIN = createModel<_BASIN, _BASINWidget>("BASIN");
