// Draws whatever the model says should be on the screen.
#pragma once
#include "dash_button.h"
#include "dash_canvas.h"
#include "dash_model.h"

namespace dash {

/** One whole frame. `version` is this firmware's and `held` the button's state, both for the Link page. */
void draw(Canvas& c, const Model& m, const char* version, Holding held = Holding::No);

// Each page by itself, for tests and pictures.
void drawRide(Canvas& c, const Model& m);
void drawMixture(Canvas& c, const Model& m);
void drawEngine(Canvas& c, const Model& m);
void drawLink(Canvas& c, const Model& m, const char* version, Holding held = Holding::No);
void drawWarning(Canvas& c, const Model& m, Warn w);
/**
 * Shown the first time new firmware runs, until a button is pressed to keep it. `ready` is false until
 * there is something worth keeping; `seconds` is what is left before the old firmware comes back.
 */
void drawTrial(Canvas& c, const char* version, bool ready, int seconds);
/** Shown in setup mode: the network the display has made, as a code to scan and in words, and how to reach its page. */
void drawSetup(Canvas& c, const char* network, const char* password, const char* address);

}  // namespace dash
