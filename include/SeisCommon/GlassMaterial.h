#pragma once
#include <string>
namespace AppUi {
// Install optional main-context glass callbacks; all scientific docked views stay opaque.
void installGlassPresentation();
void prepareGlassPanel(const char* name);
void markGlassPanel();
void glassPrepareBackdrop();
void glassPreparePopups();
void setGlassSceneActive(bool active);
void destroyGlassBackdrop();
int glassBackdropPasses();
int glassBackdropRefreshes();
bool glassBackdropReady();
const std::string& glassBackdropError();
}
