// Presentation and the two display settings of the port (Resolution, FPS).
//
// The game renders into a 240x320 software framebuffer. Here it is copied into
// a GXM texture and scaled to the Vita's 960x544 screen; Resolution widens the
// logical canvas (the level shows more to the sides), exactly like the PC port.
#pragma once

#include "gfx.h"

namespace display {

enum class Aspect { Original, Auto, R4_3, R16_10, R16_9, R21_9, Count };

struct Settings {
  Aspect aspect = Aspect::R16_9;  // the Vita screen is 16:9
  int hz = 25;                    // logic steps per second (the game's own default)
  int fps = 0;                    // display rate: 0 = logic rate, -1 = unlimited, else fps
};

Settings& settings();

void load();  // ux0:data/CloneHome/display.cfg
void save();

void cycleAspect(int dir);
const char* aspectName();
const char* fpsName();
void cycleFps(int dir);

// Logical canvas width for the current mode and the Vita's 960x544 screen.
int logicalWidth();

const char16_t* aspectNameWide();
const char16_t* fpsNameWide();

bool init();     // vita2d + the screen texture
void shutdown();
void present(const ch::Surface& s);

}  // namespace display
