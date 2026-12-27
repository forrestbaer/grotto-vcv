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

} // namespace

struct _BASIN : Module {
  // These IDs are persisted in saved Rack patches. Keep their numeric values
  // stable; the declaration order follows the panel, not the A/B/C/D voices.
  enum Params {
    A_PHASE,
    A_RATE,
    A_LEVEL,
    B_PHASE,
    B_RATE,
    B_LEVEL,
    D_PHASE,
    D_RATE,
    D_LEVEL,
    C_PHASE,
    C_RATE,
    C_LEVEL,
    BASIN_KNOB,
    A_MOD,
    B_MOD,
    D_MOD,
    C_MOD,
    PARAMS_LEN
  };
  enum Inputs {
    A_PHASE_CV,
    A_LEVEL_CV,
    B_LEVEL_CV,
    B_PHASE_CV,
    A_RATE_CV,
    B_RATE_CV,
    D_RATE_CV,
    C_RATE_CV,
    D_PHASE_CV,
    D_LEVEL_CV,
    C_LEVEL_CV,
    C_PHASE_CV,
    BASIN_CV,
    RESET_CV,
    INPUTS_LEN
  };
  enum Outputs {
    A_OUT,
    B_OUT,
    AB_SUM_OUT,
    AD_SUM_OUT,
    AC_RING_OUT,
    BD_RING_OUT,
    BC_SUM_OUT,
    CD_SUM_OUT,
    D_OUT,
    C_OUT,
    OUTPUTS_LEN
  };
  enum Lights {
    A_LEVEL_LIGHT,
    A_LEVEL_RED_LIGHT,
    B_LEVEL_LIGHT,
    B_LEVEL_RED_LIGHT,
    AB_SUM_LIGHT,
    AB_SUM_RED_LIGHT,
    BD_RING_LIGHT,
    BD_RING_RED_LIGHT,
    AD_SUM_LIGHT,
    AD_SUM_RED_LIGHT,
    BC_SUM_LIGHT,
    BC_SUM_RED_LIGHT,
    AC_RING_LIGHT,
    AC_RING_RED_LIGHT,
    CD_SUM_LIGHT,
    CD_SUM_RED_LIGHT,
    D_LEVEL_LIGHT,
    D_LEVEL_RED_LIGHT,
    C_LEVEL_LIGHT,
    C_LEVEL_RED_LIGHT,
    LIGHTS_LEN
  };

  enum Voice { VOICE_A, VOICE_B, VOICE_C, VOICE_D };

  // Rack numbers controls in panel order, not voice order. These lists put
  // the relevant IDs into A, B, C, D order for the processing loops.
  static const int RATE_PARAM[BASIN_VOICES];
  static const int PHASE_PARAM[BASIN_VOICES];
  static const int LEVEL_PARAM[BASIN_VOICES];
  static const int MOD_SWITCH[BASIN_VOICES];
  static const int RATE_CV[BASIN_VOICES];
  static const int PHASE_CV[BASIN_VOICES];
  static const int LEVEL_CV[BASIN_VOICES];
  static const int VOICE_OUT[BASIN_VOICES];
  static const int VOICE_LIGHT[BASIN_VOICES];

  float phase[BASIN_VOICES] = {};
  float lastWave[BASIN_VOICES] = {};
  float smoothBasin = 0.f;
  dsp::SchmittTrigger syncTrigger;

  _BASIN() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

    static const char *voiceName[BASIN_VOICES] = {"A", "B", "C", "D"};
    for (int v = 0; v < BASIN_VOICES; v++) {
      std::string n = voiceName[v];
      configParam(RATE_PARAM[v], -12.f, 4.f, 0.f, n + " rate", " Hz", 2.f, dsp::FREQ_C4);
      configParam(PHASE_PARAM[v], 0.f, 360.f, 0.f, n + " phase", " deg");
      configParam(LEVEL_PARAM[v], 0.f, 2.f, 1.f, n + " level", "x");
      configSwitch(MOD_SWITCH[v], 0.f, 2.f, 1.f, n + " mod", {"Phase", "Off", "Amp"});
      if (v == 0)
        configInput(RATE_CV[v], n + " rate CV (1V/oct)");
      else
        configInput(RATE_CV[v], n + " rate CV (1V/oct, normalled to A)");
      configInput(PHASE_CV[v], n + " phase CV (10V = 360 deg)");
      configInput(LEVEL_CV[v], n + " level CV (+/-5V = +/-1x, normalled +5V)");
      configOutput(VOICE_OUT[v], n + " voice");
      configLight(VOICE_LIGHT[v], n + " level");
    }

    configParam(BASIN_KNOB, 0.f, 100.f, 0.f, "Basin", "%");
    configInput(BASIN_CV, "Basin CV (10V = 100%)");
    configInput(RESET_CV, "Reset/Sync");

    auto configCenter = [this](const char *name, int output, int light) {
      configOutput(output, name);
      configLight(light, name);
    };
    configCenter("A+B sum (top)", AB_SUM_OUT, AB_SUM_LIGHT);
    configCenter("A+D sum (left)", AD_SUM_OUT, AD_SUM_LIGHT);
    configCenter("A+C ringmod (diag, tl<->br)", AC_RING_OUT, AC_RING_LIGHT);
    configCenter("B+D ringmod (diag, tr<->bl)", BD_RING_OUT, BD_RING_LIGHT);
    configCenter("B+C sum (right)", BC_SUM_OUT, BC_SUM_LIGHT);
    configCenter("C+D sum (bottom)", CD_SUM_OUT, CD_SUM_LIGHT);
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
    float lightValue[LIGHTS_LEN] = {};
    float maxFreq = std::min(dsp::FREQ_C4 * 16.f, args.sampleRate * 0.45f);

    int mod[BASIN_VOICES];
    for (int v = 0; v < BASIN_VOICES; v++)
      mod[v] = clamp((int)std::round(params[MOD_SWITCH[v]].getValue()), 0, 2);

    float basinTarget = params[BASIN_KNOB].getValue() * 0.01f + inputs[BASIN_CV].getVoltage() * 0.1f;
    basinTarget = clamp(basinTarget, 0.f, 1.f);
    smoothBasin += (basinTarget - smoothBasin) * std::min(1.f, args.sampleTime * 30.f);
    smoothBasin = clamp(smoothBasin, 0.f, 1.f);
    float basin = smoothBasin;
    float foldGain = 1.f + 4.f * basin;
    bool sync = syncTrigger.process(inputs[RESET_CV].getVoltage(), 0.1f, 1.f);

    float freq[BASIN_VOICES], step[BASIN_VOICES], phaseOffset[BASIN_VOICES], level[BASIN_VOICES], modSignal[BASIN_VOICES];

    for (int v = 0; v < BASIN_VOICES; v++) {
      // Rate: knob in octaves above C4 + 1 V/oct CV. B, C and D inherit
      // A's rate CV unless they have their own cable.
      float rateCv = inputs[RATE_CV[v]].getVoltage();
      if (v > 0 && !inputs[RATE_CV[v]].isConnected())
        rateCv = inputs[RATE_CV[VOICE_A]].getVoltage();
      float rate = params[RATE_PARAM[v]].getValue() + rateCv;
      rate = clamp(rate, -48.f, 4.f);
      float f = dsp::FREQ_C4 * std::exp2(rate);
      f = clamp(f, 1e-4f, maxFreq);
      freq[v] = f;
      step[v] = f * args.sampleTime;

      // Phase: knob degrees + 36 degrees per volt of CV, kept in turns.
      float degrees = params[PHASE_PARAM[v]].getValue() + inputs[PHASE_CV[v]].getVoltage() * 36.f;
      phaseOffset[v] = degrees * (1.f / 360.f);

      // Level attenuverter: the knob scales a bipolar CV. The CV is
      // normalled to +5V, so an unpatched input leaves the knob in charge.
      float levelCv = inputs[LEVEL_CV[v]].getNormalVoltage(5.f) * 0.2f;
      float l = params[LEVEL_PARAM[v]].getValue() * levelCv;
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
      outputs[VOICE_OUT[v]].setVoltage(5.f * wave[v]);
      lightValue[VOICE_LIGHT[v]] = wave[v];
    }

    // Six center mixes (additive edges, ring-modulated diagonals), folded
    // by the Basin macro. Normalize the folder input by the pair's level so
    // zero Basin stays clean at any attenuverter setting.
    auto processCenter = [&](int a, int b, bool ringMod, int output, int light) {
      float la = level[a];
      float lb = level[b];
      float y, scale;
      if (!ringMod) {
        y = 0.5f * (wave[a] + wave[b]);
        scale = std::max(std::fabs(la), std::fabs(lb));
      } else {
        y = wave[a] * wave[b];
        scale = std::fabs(la * lb);
      }
      y = scale > 0.f ? wavefold(y / scale, foldGain) * scale : 0.f;
      outputs[output].setVoltage(5.f * y);
      lightValue[light] = y;
    };
    processCenter(VOICE_A, VOICE_B, false, AB_SUM_OUT, AB_SUM_LIGHT);
    processCenter(VOICE_A, VOICE_D, false, AD_SUM_OUT, AD_SUM_LIGHT);
    processCenter(VOICE_A, VOICE_C, true, AC_RING_OUT, AC_RING_LIGHT);
    processCenter(VOICE_B, VOICE_D, true, BD_RING_OUT, BD_RING_LIGHT);
    processCenter(VOICE_B, VOICE_C, false, BC_SUM_OUT, BC_SUM_LIGHT);
    processCenter(VOICE_C, VOICE_D, false, CD_SUM_OUT, CD_SUM_LIGHT);

    for (int i = 0; i < LIGHTS_LEN; i += 2)
      grotto::setSignedLight(this, i, lightValue[i], args.sampleTime);
  }
};

const int _BASIN::RATE_PARAM[BASIN_VOICES] = {
    _BASIN::A_RATE, _BASIN::B_RATE, _BASIN::C_RATE, _BASIN::D_RATE};
const int _BASIN::PHASE_PARAM[BASIN_VOICES] = {
    _BASIN::A_PHASE, _BASIN::B_PHASE, _BASIN::C_PHASE, _BASIN::D_PHASE};
const int _BASIN::LEVEL_PARAM[BASIN_VOICES] = {
    _BASIN::A_LEVEL, _BASIN::B_LEVEL, _BASIN::C_LEVEL, _BASIN::D_LEVEL};
const int _BASIN::MOD_SWITCH[BASIN_VOICES] = {
    _BASIN::A_MOD, _BASIN::B_MOD, _BASIN::C_MOD, _BASIN::D_MOD};
const int _BASIN::RATE_CV[BASIN_VOICES] = {
    _BASIN::A_RATE_CV, _BASIN::B_RATE_CV, _BASIN::C_RATE_CV, _BASIN::D_RATE_CV};
const int _BASIN::PHASE_CV[BASIN_VOICES] = {
    _BASIN::A_PHASE_CV, _BASIN::B_PHASE_CV, _BASIN::C_PHASE_CV, _BASIN::D_PHASE_CV};
const int _BASIN::LEVEL_CV[BASIN_VOICES] = {
    _BASIN::A_LEVEL_CV, _BASIN::B_LEVEL_CV, _BASIN::C_LEVEL_CV, _BASIN::D_LEVEL_CV};
const int _BASIN::VOICE_OUT[BASIN_VOICES] = {
    _BASIN::A_OUT, _BASIN::B_OUT, _BASIN::C_OUT, _BASIN::D_OUT};
const int _BASIN::VOICE_LIGHT[BASIN_VOICES] = {
    _BASIN::A_LEVEL_LIGHT, _BASIN::B_LEVEL_LIGHT, _BASIN::C_LEVEL_LIGHT, _BASIN::D_LEVEL_LIGHT};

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
    addParam(createParamCentered<Rogan2PWhite>(Vec(57.2, 73.9), module, _BASIN::A_PHASE));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(38.2, 133.6), module, _BASIN::A_RATE));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(117.7, 119.8), module, _BASIN::A_LEVEL));

    addParam(createParamCentered<Rogan2PWhite>(Vec(274.6, 73.9), module, _BASIN::B_PHASE));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(293.6, 133.6), module, _BASIN::B_RATE));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(212.3, 119.8), module, _BASIN::B_LEVEL));

    addParam(createParamCentered<Rogan2PWhite>(Vec(57.2, 306.1), module, _BASIN::D_PHASE));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(38.2, 246.4), module, _BASIN::D_RATE));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(117.7, 260.6), module, _BASIN::D_LEVEL));

    addParam(createParamCentered<Rogan2PWhite>(Vec(274.6, 306.1), module, _BASIN::C_PHASE));
    addParam(createParamCentered<Rogan2PSWhite>(Vec(293.6, 246.4), module, _BASIN::C_RATE));
    addParam(createParamCentered<Rogan1PSWhite>(Vec(212.3, 260.6), module, _BASIN::C_LEVEL));

    addParam(createParamCentered<Rogan5PSGray>(Vec(165, 190), module, _BASIN::BASIN_KNOB));

    /* SWITCHES */
    addParam(createParamCentered<CKSSThree>((Vec(79.3, 111.9)), module, _BASIN::A_MOD));
    addParam(createParamCentered<CKSSThree>((Vec(252.6, 111.9)), module, _BASIN::B_MOD));
    addParam(createParamCentered<CKSSThree>((Vec(79.3, 266)), module, _BASIN::D_MOD));
    addParam(createParamCentered<CKSSThree>((Vec(252.6, 266)), module, _BASIN::C_MOD));

    /* INPUTS */
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.9, 48), module, _BASIN::A_PHASE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(149.4, 88), module, _BASIN::A_LEVEL_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(180.6, 88), module, _BASIN::B_LEVEL_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(165, 62), module, _BASIN::RESET_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(228.1, 48), module, _BASIN::B_PHASE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(86, 155.3), module, _BASIN::A_RATE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(245.8, 155.3), module, _BASIN::B_RATE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(86, 224.7), module, _BASIN::D_RATE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(245.8, 224.7), module, _BASIN::C_RATE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.9, 332), module, _BASIN::D_PHASE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(149.4, 292), module, _BASIN::D_LEVEL_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(180.6, 292), module, _BASIN::C_LEVEL_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(228.1, 332), module, _BASIN::C_PHASE_CV));
    addInput(createInputCentered<ThemedPJ301MPort>(Vec(165, 320), module, _BASIN::BASIN_CV));

    /* OUTPUTS */
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(133.4, 48), module, _BASIN::A_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(196.6, 48), module, _BASIN::B_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(165, 139.3), module, _BASIN::AB_SUM_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(55.4, 190), module, _BASIN::AD_SUM_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(122.2, 190), module, _BASIN::AC_RING_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(207.8, 190), module, _BASIN::BD_RING_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(274.6, 190), module, _BASIN::BC_SUM_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(165, 240.7), module, _BASIN::CD_SUM_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(133.4, 332), module, _BASIN::D_OUT));
    addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(196.6, 332), module, _BASIN::C_OUT));

    /* LEDS */
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(117.7, 73.9), module, _BASIN::A_LEVEL_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(212.3, 73.9), module, _BASIN::B_LEVEL_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(134.1, 159.1), module, _BASIN::AB_SUM_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(195.9, 159.1), module, _BASIN::BD_RING_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(86, 190), module, _BASIN::AD_SUM_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(238.7, 190), module, _BASIN::BC_SUM_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(134.1, 220.9), module, _BASIN::AC_RING_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(195.9, 220.9), module, _BASIN::CD_SUM_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(117.7, 306.1), module, _BASIN::D_LEVEL_LIGHT));
    addChild(createLightCentered<MediumLight<GreenRedLight>>(Vec(212.3, 306.1), module, _BASIN::C_LEVEL_LIGHT));
  }
};

Model *model_BASIN = createModel<_BASIN, _BASINWidget>("BASIN");
