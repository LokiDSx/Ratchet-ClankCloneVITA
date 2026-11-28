// main.cpp -- PS Vita entry point for the Clone Home port.
//
// The PC build's window, message loop, timing and crash handler are replaced by
// sceKernel timing, a vblank-paced loop and the vita2d presentation in
// display_vita.cpp. The game itself -- Engine, the translated classes, the
// asset banks -- is the same code as the Windows port.
//
// Storage on the console:
//   ux0:data/CloneHome/data/     RP1, RP2, RP3 from the original jar
//   ux0:data/CloneHome/saves/    record store (save slots)
//   ux0:data/CloneHome/display.cfg, port.log, audio.log
#include "gen/classes.h"
#include "display.h"
#include "input.h"
#include "vita_platform.h"

#include <psp2/display.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>

#include <cstdio>
#include <string>

using namespace ch;

static Game* g_game = nullptr;

static void onKeyDown(int code) {
  if (g_game) g_game->platformKey(code, true);
}
static void onKeyUp(int code) {
  if (g_game) g_game->platformKey(code, false);
}

// State 0 is live play (16/17/24 are the level-start transitions); everything
// else is a menu. An open dialogue box counts as a menu so cross advances it.
static input::Context currentContext() {
  int st = Game::state;
  bool live = st == 0 || st == 16 || st == 17 || st == 24;
  if (live && g_game && g_game->messageActive) live = false;
  return live ? input::Context::Gameplay : input::Context::Menu;
}

static void portLog(const std::string& line) {
  sceIoMkdir("ux0:data", 0777);
  sceIoMkdir("ux0:data/CloneHome", 0777);
  FILE* f = std::fopen("ux0:data/CloneHome/port.log", "a");
  if (!f) return;
  std::fprintf(f, "%s\n", line.c_str());
  std::fclose(f);
}

static bool fileExists(const std::string& p) {
  FILE* f = std::fopen(p.c_str(), "rb");
  if (!f) return false;
  std::fclose(f);
  return true;
}

int main() {
  portLog("--- start");
  scePowerSetArmClockFrequency(444);
  scePowerSetBusClockFrequency(222);
  scePowerSetGpuClockFrequency(222);

  // The banks live next to the game on the card (ux0:data/CloneHome/data) or,
  // in a packed build, inside the app itself.
  const char* candidates[] = {"ux0:data/CloneHome/data", "ux0:data/CloneHome", "app0:data"};
  std::string dataDir;
  for (const char* c : candidates) {
    if (fileExists(std::string(c) + "/RP1")) {
      dataDir = c;
      break;
    }
  }
  if (dataDir.empty()) {
    portLog("game data not found: RP1, RP2 and RP3 belong in ux0:data/CloneHome/data");
    sceKernelExitProcess(1);
    return 1;
  }
  ch::Platform::dataDir = dataDir;
  ch::Platform::saveDir = "ux0:data/CloneHome/saves";
  portLog("data dir: " + dataDir);

  display::load();
  if (!display::init()) {
    portLog("display: vita2d_init failed");
    sceKernelExitProcess(1);
    return 1;
  }
  portLog("display: ready, aspect " + std::string(display::aspectName()));
  if (!vita::initAudio()) portLog("audio: mixer did not open, the game stays silent");

  RatchetMIDlet* midlet = new RatchetMIDlet();
  g_game = RatchetMIDlet::game;
  if (!g_game) {
    portLog("engine: RatchetMIDlet created no Game");
    sceKernelExitProcess(1);
    return 1;
  }
  if (!g_game->ok()) {
    portLog("engine: could not read RP1..RP3 (corrupt or wrong files)");
    sceKernelExitProcess(1);
    return 1;
  }
  portLog("engine: banks loaded");

  g_game->realTime = true;
  g_game->targetFps = display::settings().hz;
  midlet->startApp();
  input::init(onKeyDown, onKeyUp, currentContext);
  portLog("midlet: startApp done");

  static ch::Surface screen;
  int comboFrames = 0;
  while (!g_game->quit) {
    // SELECT + L + R leaves; it needs a moment so a stray press cannot quit.
    if (input::quitComboHeld()) {
      if (++comboFrames > 45) break;
    } else {
      comboFrames = 0;
    }

    input::poll();

    const int lw = display::logicalWidth();
    if (screen.w != lw) screen.resize(lw, ch::kScreenH);
    Game::viewW = screen.w;

    const int st = Game::state;
    const bool world = st == 0 || st == 16 || st == 17 || st == 24;
    g_game->interpolate = display::settings().fps != 0 && world;
    if (g_game->targetFps != display::settings().hz) g_game->targetFps = display::settings().hz;

    const int idle = g_game->runFrame(sceKernelGetProcessTimeWide() / 1000.0, screen);
    display::present(screen);

    if (idle > 0) {
      sceKernelDelayThread((SceUInt)idle * 1000u);  // paused (should not happen on Vita)
    } else if (g_game->interpolate) {
      sceDisplayWaitVblankStart();  // extra frames between logic ticks
    } else {
      const double wait = g_game->msUntilNextTick(sceKernelGetProcessTimeWide() / 1000.0);
      if (wait > 0.5) sceKernelDelayThread((SceUInt)(wait * 1000.0));
    }
  }

  portLog("--- quit");
  midlet->destroyApp(false);  // saves the running slot
  vita::shutdownAudio();
  display::shutdown();
  sceKernelExitProcess(0);
  return 0;
}
