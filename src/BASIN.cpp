/*
 * Grotto BASIN - quad triangle VCO/LFO.
 *
 *  A_|_B
 *  D | C
 *  (clockwise: A top-left, B top-right, C bottom-right, D bottom-left)
 *
 *  - rate   - v/Oct frequency, 0V = C4-C8, A's rate normalled to other rate cv
 *  - phase  - phase shift/modulate signal, 0 - 360 deg
 *  - level  - 0-2x attenuverter: CV +/-5V = +/-1x (normalled to +5V)
 *  - mod    - Phase / Off / Amp from the previous quadrant
 *             (clockwise A<-D, B<-A, C<-B, D<-C)
 *  - sync   - hard sync: rising edge resets all quadrant phases
 *  - basin  - wavefolder mostly
 *
 */
#include "grotto_dsp.hpp"
#include "plugin.hpp"

namespace {

constexpr int BASIN_VOICES = 4;
constexpr int BASIN_CENTERS = 6;

} // namespace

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

  struct VoiceMap {
    int rateParam;
    int phaseParam;
    int levelParam;
    int modSwitch;
    int rateCv;
    int phaseCv;
    int levelCv;
    int output;
    int led;
  };

  struct CenterMap {
    int a;
    int b;
    bool ringMod;
    int output;
    int led;
  };

  static const VoiceMap VOICE_MAP[BASIN_VOICES];
  static const CenterMap CENTER_MAP[BASIN_CENTERS];

  float phase[BASIN_VOICES] = {};
  float lastWave[BASIN_VOICES] = {};
  float smoothBasin = 0.f;
  dsp::SchmittTrigger syncTrigger;

  _BASIN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    static const char *voiceName[BASIN_VOICES] = {"A", "B", "C", "D"};
    for (int v = 0; v < BASIN_VOICES; v++) {
      const VoiceMap &map = VOICE_MAP[v];
      std::string n = voiceName[v];
      configParam(map.rateParam, -12.f, 4.f, 0.f, n + " rate", " Hz", 2.f, dsp::FREQ_C4);
      configParam(map.phaseParam, 0.f, 360.f, 0.f, n + " phase", " deg");
      configParam(map.levelParam, 0.f, 2.f, 1.f, n + " level", "x");
      configSwitch(map.modSwitch, 0.f, 2.f, 1.f, n + " mod", {"Phase", "Off", "Amp"});
      if (v == 0)
        configInput(map.rateCv, n + " rate CV (1V/oct)");
      else
        configInput(map.rateCv, n + " rate CV (1V/oct, normalled to A)");
      configInput(map.phaseCv, n + " phase CV (10V = 360 deg)");
      configInput(map.levelCv, n + " level CV (+/-5V = +/-1x, normalled +5V)");
      configOutput(map.output, n + " voice");
      configLight(map.led, n + " level");
    }

    configParam(BASINKNOB, 0.f, 100.f, 0.f, "Basin", "%");
    configInput(CVBASIN, "Basin CV (10V = 100%)");
    configInput(CVRESET, "Reset/Sync");

    static const char *pairName[BASIN_CENTERS] = {
        "A+B sum (top)",
        "A+D sum (left)",
        "A+C ringmod (diag, tl<->br)",
        "B+D ringmod (diag, tr<->bl)",
        "B+C sum (right)",
        "C+D sum (bottom)"};
    for (int i = 0; i < BASIN_CENTERS; i++) {
      configOutput(CENTER_MAP[i].output, pairName[i]);
      configLight(CENTER_MAP[i].led, pairName[i]);
    }
  }

  void onReset(const ResetEvent &e) override {
    Module::onReset(e);
    for (int v = 0; v < BASIN_VOICES; v++) {
      phase[v] = 0.f;
      lastWave[v] = 0.f;
    }
    smoothBasin = 0.f;
    syncTrigger.reset();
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
    float lightMax[LIGHTS_LEN] = {};
    float maxFreq = std::min(dsp::FREQ_C4 * 16.f, args.sampleRate * 0.45f);

    int mod[BASIN_VOICES];
    for (int v = 0; v < BASIN_VOICES; v++)
      mod[v] = clamp((int)std::round(params[VOICE_MAP[v].modSwitch].getValue()), 0, 2);

    float basinTarget = params[BASINKNOB].getValue() * 0.01f + inputs[CVBASIN].getVoltage() * 0.1f;
    basinTarget = clamp(basinTarget, 0.f, 1.f);
    smoothBasin += (basinTarget - smoothBasin) * std::min(1.f, args.sampleTime * 30.f);
    smoothBasin = clamp(smoothBasin, 0.f, 1.f);
    float basin = smoothBasin;
    float foldGain = 1.f + 4.f * basin;
    bool sync = syncTrigger.process(inputs[CVRESET].getVoltage(), 0.1f, 1.f);

    float freq[BASIN_VOICES], step[BASIN_VOICES], phaseOffset[BASIN_VOICES], level[BASIN_VOICES], modSignal[BASIN_VOICES];

    for (int v = 0; v < BASIN_VOICES; v++) {
      const VoiceMap &map = VOICE_MAP[v];
      // Rate: knob in octaves above C4 + 1 V/oct CV. B, C and D inherit
      // A's rate CV unless they have their own cable.
      float rateCv = inputs[map.rateCv].getVoltage();
      if (v > 0 && !inputs[map.rateCv].isConnected())
        rateCv = inputs[VOICE_MAP[0].rateCv].getVoltage();
      float rate = params[map.rateParam].getValue() + rateCv;
      rate = clamp(rate, -48.f, 4.f);
      float f = dsp::FREQ_C4 * std::exp2(rate);
      f = clamp(f, 1e-4f, maxFreq);
      freq[v] = f;
      step[v] = f * args.sampleTime;

      // Phase: knob degrees + 36 degrees per volt of CV, kept in turns.
      float degrees = params[map.phaseParam].getValue() + inputs[map.phaseCv].getVoltage() * 36.f;
      phaseOffset[v] = degrees * (1.f / 360.f);

      // Level attenuverter: the knob scales a bipolar CV. The CV is
      // normalled to +5V, so an unpatched input leaves the knob in charge.
      float levelCv = inputs[map.levelCv].getNormalVoltage(5.f) * 0.2f;
      float l = params[map.levelParam].getValue() * levelCv;
      level[v] = clamp(l, -2.f, 2.f);

      // Normalled link: each quadrant listens to the previous quadrant's
      // output from the last sample (clockwise: A listens to D). Keep the
      // modulation signal within +/-1 so boosted LEVELs don't overdrive it.
      modSignal[v] = clamp(lastWave[(v + BASIN_VOICES - 1) % BASIN_VOICES], -1.f, 1.f);
    }

    // Advance the oscillators. At zero Basin they run free. Above zero the
    // Kuramoto mean-field pull is added, scaled per voice so it remains
    // meaningful at both LFO and audio rates.
    if (basin > 0.f) {
      float cs[BASIN_VOICES], sn[BASIN_VOICES], sumCos = 0.f, sumSin = 0.f;
      for (int v = 0; v < BASIN_VOICES; v++) {
        float a = grotto::TWO_PI * phase[v];
        cs[v] = std::cos(a);
        sn[v] = std::sin(a);
        sumCos += cs[v];
        sumSin += sn[v];
      }
      for (int v = 0; v < BASIN_VOICES; v++) {
        float pull = (sumSin * cs[v] - sumCos * sn[v]) * 0.25f;
        float couplingHz = basin * (4.f + 0.02f * freq[v]);
        phase[v] += args.sampleTime * (freq[v] + couplingHz * pull);
      }
    } else {
      for (int v = 0; v < BASIN_VOICES; v++)
        phase[v] += step[v];
    }

    // Hard sync restarts all four cores on the same edge. The per-voice
    // phase offsets still apply when the waveforms are read out.
    if (sync) {
      for (int v = 0; v < BASIN_VOICES; v++)
        phase[v] = 0.f;
    }

    float wave[BASIN_VOICES];
    for (int v = 0; v < BASIN_VOICES; v++) {
      const VoiceMap &map = VOICE_MAP[v];
      float p = phase[v];
      p -= std::floor(p);
      phase[v] = p;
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
      lastWave[v] = w;
      outputs[map.output].setVoltage(5.f * wave[v]);
      lightMax[map.led] = std::max(lightMax[map.led], std::min(1.f, std::fabs(wave[v])));
    }

    // Six center mixes (additive edges, ring-modulated diagonals), folded
    // by the Basin macro. Normalize the folder input by the pair's level so
    // zero Basin stays clean at any attenuverter setting.
    for (int i = 0; i < BASIN_CENTERS; i++) {
      const CenterMap &map = CENTER_MAP[i];
      float a = wave[map.a];
      float b = wave[map.b];
      float la = level[map.a];
      float lb = level[map.b];
      float y, scale;
      if (!map.ringMod) {
        y = 0.5f * (a + b);
        scale = std::max(std::fabs(la), std::fabs(lb));
      } else {
        y = a * b;
        scale = std::fabs(la * lb);
      }
      y = scale > 0.f ? wavefold(y / scale, foldGain) * scale : 0.f;
      outputs[map.output].setVoltage(5.f * y);
      lightMax[map.led] = std::max(lightMax[map.led], std::min(1.f, std::fabs(y)));
    }

    for (int i = 0; i < LIGHTS_LEN; i++)
      lights[i].setSmoothBrightness(lightMax[i], args.sampleTime);
  }
};

const _BASIN::VoiceMap _BASIN::VOICE_MAP[BASIN_VOICES] = {
    {_BASIN::KNOB2, _BASIN::KNOB1, _BASIN::KNOB3, _BASIN::MODSW1,
     _BASIN::CV5, _BASIN::CV1, _BASIN::CV2, _BASIN::OUT1, _BASIN::LED1},
    {_BASIN::KNOB5, _BASIN::KNOB4, _BASIN::KNOB6, _BASIN::MODSW2,
     _BASIN::CV6, _BASIN::CV4, _BASIN::CV3, _BASIN::OUT2, _BASIN::LED2},
    {_BASIN::KNOB11, _BASIN::KNOB10, _BASIN::KNOB12, _BASIN::MODSW4,
     _BASIN::CV8, _BASIN::CV12, _BASIN::CV11, _BASIN::OUT10, _BASIN::LED10},
    {_BASIN::KNOB8, _BASIN::KNOB7, _BASIN::KNOB9, _BASIN::MODSW3,
     _BASIN::CV7, _BASIN::CV9, _BASIN::CV10, _BASIN::OUT9, _BASIN::LED9},
};

const _BASIN::CenterMap _BASIN::CENTER_MAP[BASIN_CENTERS] = {
    {0, 1, false, _BASIN::OUT3, _BASIN::LED3},
    {0, 3, false, _BASIN::OUT4, _BASIN::LED5},
    {0, 2, true, _BASIN::OUT5, _BASIN::LED7},
    {1, 3, true, _BASIN::OUT6, _BASIN::LED4},
    {1, 2, false, _BASIN::OUT7, _BASIN::LED6},
    {2, 3, false, _BASIN::OUT8, _BASIN::LED8},
};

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
