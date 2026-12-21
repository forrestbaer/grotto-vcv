#include "plugin.hpp"

Plugin *pluginInstance;

void init(Plugin *p) {
  pluginInstance = p;

  p->addModel(model_FALLS);
  p->addModel(model_DRIPS);
  p->addModel(model_SKITTER);
  p->addModel(model_LICHEN);
}
