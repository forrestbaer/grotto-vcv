#include "plugin.hpp"

struct _3PERC : Module {
	enum Params {
	    KNOB_PITCH1,
	    KNOB_PITCH2,
	    KNOB_PITCH3,
        KNOB_DECAY1,
        KNOB_DECAY2,
        KNOB_DECAY3,
        KNOB_MOD1_1,
        KNOB_MOD1_2,
        KNOB_MOD1_3,
        KNOB_MOD2_1,
        KNOB_MOD2_2,
        KNOB_MOD2_3,
        KNOB_MOD3_1,
        KNOB_MOD3_2,
        KNOB_MOD3_3,
        SWITCH1,
        SWITCH2,
        SWITCH3,
		PARAMS_LEN
	};
	enum Inputs {
		TRIG1_IN,
		TRIG2_IN,
		TRIG3_IN,
		CV1_DECAY,
		CV1_PITCH,
		CV1_MOD1,
		CV1_MOD2,
		CV1_MOD3,
		CV2_DECAY,
		CV2_PITCH,
		CV2_MOD1,
		CV2_MOD2,
		CV2_MOD3,
		CV3_DECAY,
		CV3_PITCH,
		CV3_MOD1,
		CV3_MOD2,
		CV3_MOD3,
		MOD1_LANE,
		MOD2_LANE,
		MOD3_LANE,
		OUT_LANE,
		INPUTS_LEN
	};
	enum Outputs {
	    OUT1,
	    OUT2,
	    OUT3,
		OUTPUTS_LEN
	};
	enum Lights {
	    LED1_DECAY,
	    LED1_MOD1,
	    LED1_MOD2,
	    LED1_MOD3,
	    LED1_OUT,
	    LED2_DECAY,
	    LED2_MOD1,
	    LED2_MOD2,
	    LED2_MOD3,
	    LED2_OUT,
	    LED3_DECAY,
	    LED3_MOD1,
	    LED3_MOD2,
	    LED3_MOD3,
	    LED3_OUT,
		LIGHTS_LEN
	};

	_3PERC() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

	    configParam(KNOB_PITCH1, 0.f, 1.f, 0.f, "Pitch");
	    configParam(KNOB_PITCH2, 0.f, 1.f, 0.f, "Pitch");
	    configParam(KNOB_PITCH3, 0.f, 1.f, 0.f, "Pitch");
        configParam(KNOB_DECAY1, 0.f, 1.f, 0.f, "Decay");
        configParam(KNOB_DECAY2, 0.f, 1.f, 0.f, "Decay");
        configParam(KNOB_DECAY3, 0.f, 1.f, 0.f, "Decay");
        configParam(KNOB_MOD1_1, 0.f, 1.f, 0.f, "Mod 1");
        configParam(KNOB_MOD1_2, 0.f, 1.f, 0.f, "Mod 2");
        configParam(KNOB_MOD1_3, 0.f, 1.f, 0.f, "Mod 3");
        configParam(KNOB_MOD2_1, 0.f, 1.f, 0.f, "Mod 1");
        configParam(KNOB_MOD2_2, 0.f, 1.f, 0.f, "Mod 2");
        configParam(KNOB_MOD2_3, 0.f, 1.f, 0.f, "Mod 3");
        configParam(KNOB_MOD3_1, 0.f, 1.f, 0.f, "Mod 1");
        configParam(KNOB_MOD3_2, 0.f, 1.f, 0.f, "Mod 2");
        configParam(KNOB_MOD3_3, 0.f, 1.f, 0.f, "Mod 3");

        configSwitch(SWITCH1, 0.0, 1.0, 1.0, "Mute", {"Muted", "None"});
        configSwitch(SWITCH2, 0.0, 1.0, 1.0, "Mute", {"Muted", "None"});
        configSwitch(SWITCH3, 0.0, 1.0, 1.0, "Mute", {"Muted", "None"});

		configInput(TRIG1_IN,  "Trigger One");
		configInput(TRIG2_IN,  "Trigger Two");
		configInput(TRIG3_IN,  "Trigger Three");
		configInput(CV1_DECAY, "");
		configInput(CV1_PITCH, "");
		configInput(CV1_MOD1,  "");
		configInput(CV1_MOD2,  "");
		configInput(CV1_MOD3,  "");
		configInput(CV2_DECAY, "");
		configInput(CV2_PITCH, "");
		configInput(CV2_MOD1,  "");
		configInput(CV2_MOD2,  "");
		configInput(CV2_MOD3,  "");
		configInput(CV3_DECAY, "");
		configInput(CV3_PITCH, "");
		configInput(CV3_MOD1,  "");
		configInput(CV3_MOD2,  "");
		configInput(CV3_MOD3,  "");
		configInput(MOD1_LANE, "Mod 1 CV");
		configInput(MOD2_LANE, "Mod 2 CV");
		configInput(MOD3_LANE, "Mod 3 CV");
		configInput(OUT_LANE,  "Combined Output Mod");

		configOutput(OUT1, "Voice 1 Out");
		configOutput(OUT2, "Voice 2 Out");
		configOutput(OUT3, "Voice 3 Out");
		
		configLight(LED1_DECAY, "");
		configLight(LED1_MOD1,  "");
		configLight(LED1_MOD2,  "");
		configLight(LED1_MOD3,  "");
		configLight(LED1_OUT,   "");
		configLight(LED2_DECAY, "");
		configLight(LED2_MOD1,  "");
		configLight(LED2_MOD2,  "");
		configLight(LED2_MOD3,  "");
		configLight(LED2_OUT,   "");
		configLight(LED3_DECAY, "");
		configLight(LED3_MOD1,  "");
		configLight(LED3_MOD2,  "");
		configLight(LED3_MOD3,  "");
		configLight(LED3_OUT,   "");
	}

	void process(const ProcessArgs& args) override {
	}
};


struct _3PERCWidget : ModuleWidget {
	_3PERCWidget(_3PERC* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/3PERC.svg")));

        /* SCREWS */
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

        /* VOICE 1 */
		addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 95.1), module, _3PERC::KNOB_PITCH1));
		addParam(createParamCentered<Rogan1PWhite>(Vec(141, 100.8), module, _3PERC::KNOB_DECAY1));
		addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 50.8), module, _3PERC::KNOB_MOD1_1));
		addParam(createParamCentered<Rogan1PWhite>(Vec(258, 50.8), module, _3PERC::KNOB_MOD1_2));
		addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 50.8), module, _3PERC::KNOB_MOD1_3));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 50.6), module, _3PERC::TRIG1_IN));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 50.6), module, _3PERC::CV1_DECAY));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 103.4), module, _3PERC::CV1_PITCH));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 88.9), module, _3PERC::CV1_MOD1));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 88.9), module, _3PERC::CV1_MOD2));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 88.9), module, _3PERC::CV1_MOD3));
        addParam(createParamCentered<CKSS>((Vec(346.9, 49)), module, _3PERC::SWITCH1));
		addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 88.9), module, _3PERC::OUT1));

        /* VOICE 2 */
		addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 196.4), module, _3PERC::KNOB_PITCH2));
		addParam(createParamCentered<Rogan1PWhite>(Vec(141, 202), module, _3PERC::KNOB_DECAY2));
		addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 152), module, _3PERC::KNOB_MOD2_1));
		addParam(createParamCentered<Rogan1PWhite>(Vec(258, 152), module, _3PERC::KNOB_MOD2_2));
		addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 152), module, _3PERC::KNOB_MOD2_3));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 151.8), module, _3PERC::TRIG2_IN));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 151.8), module, _3PERC::CV2_DECAY));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 204.7), module, _3PERC::CV2_PITCH));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 190.2), module, _3PERC::CV2_MOD1));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 190.2), module, _3PERC::CV2_MOD2));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 190.2), module, _3PERC::CV2_MOD3));
        addParam(createParamCentered<CKSS>((Vec(346.9, 151.8)), module, _3PERC::SWITCH2));
		addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 190.2), module, _3PERC::OUT2));

        /* VOICE 3 */
		addParam(createParamCentered<Rogan1PSWhite>(Vec(54.8, 297.2), module, _3PERC::KNOB_PITCH3));
		addParam(createParamCentered<Rogan1PWhite>(Vec(141, 303.2), module, _3PERC::KNOB_DECAY3));
		addParam(createParamCentered<Rogan1PWhite>(Vec(202.8, 253.3), module, _3PERC::KNOB_MOD3_1));
		addParam(createParamCentered<Rogan1PWhite>(Vec(258, 253.3), module, _3PERC::KNOB_MOD3_2));
		addParam(createParamCentered<Rogan1PWhite>(Vec(313.2, 253.3), module, _3PERC::KNOB_MOD3_3));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(73.3, 253), module, _3PERC::TRIG3_IN));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(133.1, 253), module, _3PERC::CV3_DECAY));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(101.4, 305.9), module, _3PERC::CV3_PITCH));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(181.2, 291.4), module, _3PERC::CV3_MOD1));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 291.4), module, _3PERC::CV3_MOD2));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.6, 291.4), module, _3PERC::CV3_MOD3));
        addParam(createParamCentered<CKSS>((Vec(346.9, 253)), module, _3PERC::SWITCH3));
		addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(346.9, 291.4), module, _3PERC::OUT3));

        /* 4 MACRO CV */
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(181, 338.1), module, _3PERC::MOD1_LANE));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(236.4, 338.1), module, _3PERC::MOD2_LANE));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(291.4, 338.1), module, _3PERC::MOD3_LANE));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(346.9, 338.1), module, _3PERC::OUT_LANE));

        /* LEDS */
		addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(109.3, 63.8), module, _3PERC::LED1_DECAY));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(181, 113.8), module, _3PERC::LED1_MOD1));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(236.2, 113.8), module, _3PERC::LED1_MOD2));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(291.4, 113.8), module, _3PERC::LED1_MOD3));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(346.9, 113.8), module, _3PERC::LED1_OUT));

		addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(109.3, 166.5), module, _3PERC::LED2_DECAY));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(181, 214.3), module, _3PERC::LED2_MOD1));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(236.2, 214.3), module, _3PERC::LED2_MOD2));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(291.4, 214.3), module, _3PERC::LED2_MOD3));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(346.9, 214.3), module, _3PERC::LED2_OUT));

		addChild(createLightCentered<MediumLight<WhiteLight>>(Vec(109.3, 267.5), module, _3PERC::LED3_DECAY));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(181, 315.5), module, _3PERC::LED3_MOD1));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(236.2, 315.5), module, _3PERC::LED3_MOD2));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(291.4, 315.5), module, _3PERC::LED3_MOD3));
		addChild(createLightCentered<SmallLight<WhiteLight>>(Vec(346.9, 315.5), module, _3PERC::LED3_OUT));
	}
};

Model* model_3PERC = createModel<_3PERC, _3PERCWidget>("3PERC");
