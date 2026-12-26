#include "plugin.hpp"

// Set once at load time and used by module widgets to locate plugin assets.
Plugin *pluginInstance;

// Rack calls init() once when loading the plugin.
void init(Plugin *p) {
  pluginInstance = p;

  // Keep this list in sync with the "modules" entries in plugin.json.
  p->addModel(model_BASIN);
  p->addModel(model_CAIRN);
  p->addModel(model_CRICKET);
  p->addModel(model_DRIPS);
  p->addModel(model_FALLS);
  p->addModel(model_GLYPH);
  p->addModel(model_LICHEN);
  p->addModel(model_RIPPLE);
  p->addModel(model_SKITTER);
  p->addModel(model_SMOKE);
  p->addModel(model_SOLEMN);
}
