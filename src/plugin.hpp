#pragma once

#include <rack.hpp>

using namespace rack;

extern Plugin *pluginInstance;

// Each model is defined in its module's .cpp and registered in plugin.cpp.
extern Model *model_BASIN;
extern Model *model_CAIRN;
extern Model *model_CRICKET;
extern Model *model_DRIPS;
extern Model *model_FALLS;
extern Model *model_GLYPH;
extern Model *model_LICHEN;
extern Model *model_RIPPLE;
extern Model *model_SKITTER;
extern Model *model_SMOKE;
extern Model *model_SOLEMN;

// A signed level uses a GreenRedLight widget, which reads two adjacent light
// IDs: green at lightId and red at lightId + 1. The brightness follows the
// magnitude and the color follows the sign.
namespace grotto {
inline void setSignedLight(Module *module, int lightId, float value, float sampleTime) {
  value = clamp(value, -1.f, 1.f);
  const float magnitude = std::fabs(value);
  module->lights[lightId].setSmoothBrightness(value > 0.f ? magnitude : 0.f, sampleTime);
  module->lights[lightId + 1].setSmoothBrightness(value < 0.f ? magnitude : 0.f, sampleTime);
}
} // namespace grotto
