// input_vita.cpp -- see input.h.
//
// Same Action -> key-code model as the PC port, with the PlayStation layout it
// already documents: cross jumps (and confirms in menus), circle fires, square
// is the wrench, triangle opens the weapon wheel. Menu lists repeat while a
// direction is held; the timing is in microseconds so it does not depend on the
// frame rate.
#include "input.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>

#include <map>

namespace input {
namespace {

// MIDP key codes the game's key table understands.
constexpr int kUp = -1, kDown = -2, kLeft = -3, kRight = -4, kFire = -5, kSoftLeft = -6, kSoftRight = -7;
constexpr int kStar = 42, kHash = 35;

void (*g_down)(int) = nullptr;
void (*g_up)(int) = nullptr;
Context (*g_context)() = nullptr;

// Stick directions get ids above the button mask so they never collide.
constexpr unsigned kStickLeft = 0x1000, kStickRight = 0x1001, kStickUp = 0x1002, kStickDown = 0x1003;

struct Binding {
  unsigned source;
  Action action;
};

const Binding kPad[] = {
    {SCE_CTRL_LEFT, Action::Left},     {kStickLeft, Action::Left},
    {SCE_CTRL_RIGHT, Action::Right},   {kStickRight, Action::Right},
    {SCE_CTRL_UP, Action::Up},         {kStickUp, Action::Up},
    {SCE_CTRL_DOWN, Action::Down},     {kStickDown, Action::Down},
    {SCE_CTRL_CROSS, Action::Jump},
    {SCE_CTRL_CIRCLE, Action::PadFire},
    {SCE_CTRL_SQUARE, Action::Melee},
    {SCE_CTRL_TRIANGLE, Action::Wheel},
    {SCE_CTRL_LTRIGGER, Action::Melee},
    {SCE_CTRL_RTRIGGER, Action::PadFire},
    {SCE_CTRL_START, Action::Pause},
    {SCE_CTRL_SELECT, Action::Back},
};

bool isDirection(Action a) {
  return a == Action::Left || a == Action::Right || a == Action::Up || a == Action::Down;
}

// Game key code for an action in a context; 0 = the action does nothing here.
int translate(Action a, Context c) {
  if (c == Context::Gameplay) {
    switch (a) {
      case Action::Left: return kLeft;
      case Action::Right: return kRight;
      case Action::Up: case Action::Jump: return kUp;
      case Action::Down: return kDown;
      case Action::Fire: case Action::PadFire: case Action::Confirm: return kFire;
      case Action::Melee: return kStar;
      case Action::Wheel: case Action::Secondary: return kHash;
      case Action::Pause: return kSoftLeft;
      case Action::Back: return kSoftRight;
      default: return 0;
    }
  }
  switch (a) {
    case Action::Left: return kLeft;
    case Action::Right: return kRight;
    case Action::Up: return kUp;
    case Action::Down: return kDown;
    case Action::Jump: case Action::Fire: case Action::Confirm: return kFire;
    case Action::Melee: case Action::Pause: case Action::Secondary: return kSoftRight;
    case Action::Wheel: case Action::Back: return kSoftRight;  // triangle/select: back
    default: return 0;
  }
}

std::map<unsigned, int> g_emitted;  // held source -> code it pressed
int g_refs[512] = {};

int refIndex(int code) {
  int i = code + 16;
  return (i >= 0 && i < 512) ? i : 0;
}

void press(unsigned source, Action action, bool isRepeat) {
  Context ctx = g_context ? g_context() : Context::Menu;
  int code = translate(action, ctx);
  if (isRepeat) {
    auto it = g_emitted.find(source);
    if (it != g_emitted.end() && ctx == Context::Menu && isDirection(action) && g_down) g_down(it->second);
    return;
  }
  if (g_emitted.count(source) || code == 0) return;
  g_emitted[source] = code;
  if (++g_refs[refIndex(code)] == 1 && g_down) g_down(code);
}

void release(unsigned source) {
  auto it = g_emitted.find(source);
  if (it == g_emitted.end()) return;
  int code = it->second;
  g_emitted.erase(it);
  if (--g_refs[refIndex(code)] == 0 && g_up) g_up(code);
}

}  // namespace

void init(void (*keyDown)(int), void (*keyUp)(int), Context (*context)()) {
  g_down = keyDown;
  g_up = keyUp;
  g_context = context;
  sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
}

void releaseAll() {
  std::map<unsigned, int> held;
  held.swap(g_emitted);
  for (auto& kv : held)
    if (--g_refs[refIndex(kv.second)] == 0 && g_up) g_up(kv.second);
}

bool quitComboHeld() {
  SceCtrlData pad = {};
  if (sceCtrlPeekBufferPositive(0, &pad, 1) <= 0) return false;
  const unsigned combo = SCE_CTRL_SELECT | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER;
  return (pad.buttons & combo) == combo;
}

void poll() {
  static bool held[sizeof(kPad) / sizeof(kPad[0])] = {};
  static unsigned long long nextRepeatAt = 0;
  SceCtrlData pad = {};
  if (sceCtrlPeekBufferPositive(0, &pad, 1) <= 0) return;

  // Sticks are digital with hysteresis: engage past ~78%, release below ~60%.
  auto stick = [](unsigned src, int value, bool positive) {
    bool currently = g_emitted.count(src) != 0;
    int v = positive ? value : 255 - value;  // 255 = fully pressed in that direction
    return currently ? v > 155 : v > 200;
  };

  for (size_t i = 0; i < sizeof(kPad) / sizeof(kPad[0]); i++) {
    unsigned src = kPad[i].source;
    bool down;
    if (src == kStickLeft) down = stick(src, pad.lx, false);
    else if (src == kStickRight) down = stick(src, pad.lx, true);
    else if (src == kStickUp) down = stick(src, pad.ly, false);
    else if (src == kStickDown) down = stick(src, pad.ly, true);
    else down = (pad.buttons & src) != 0;

    if (down && !held[i]) {
      press(src, kPad[i].action, false);
      if (isDirection(kPad[i].action)) nextRepeatAt = 0;
    } else if (!down && held[i]) {
      release(src);
    }
    held[i] = down;
  }

  constexpr unsigned long long kFirstRepeatUs = 400000;  // hold before repeating
  constexpr unsigned long long kRepeatUs = 150000;       // then this often
  const unsigned long long now = sceKernelGetProcessTimeWide();

  int heldDirection = -1;
  for (size_t i = 0; i < sizeof(kPad) / sizeof(kPad[0]); i++) {
    if (held[i] && isDirection(kPad[i].action)) {
      heldDirection = (int)i;
      break;
    }
  }
  if (heldDirection < 0) {
    nextRepeatAt = 0;  // released: the next press starts a fresh delay
  } else if (nextRepeatAt == 0) {
    nextRepeatAt = now + kFirstRepeatUs;
  } else if (now >= nextRepeatAt) {
    nextRepeatAt = now + kRepeatUs;
    press(kPad[heldDirection].source, kPad[heldDirection].action, true);
  }
}

}  // namespace input
