// SceCtrl bindings for the Clone Home port.
//
// Physical buttons map to logical Actions; each Action becomes the phone-keypad
// code the game expects (MIDP: -1 up, -2 down, -3 left, -4 right, -5 fire, -6/-7
// soft keys, 42 '*', 35 '#'). The game's own key handling is untouched.
#pragma once

namespace input {

enum class Context {
  Gameplay,  // the player is controllable
  Menu,      // menus, shops, map, weapon wheel, dialogue
};

enum class Action {
  Left, Right, Up, Down, Jump, Fire, PadFire, Melee, Wheel, Pause, Confirm, Back, Secondary, Count
};

void init(void (*keyDown)(int), void (*keyUp)(int), Context (*context)());
void poll();  // once per frame
void releaseAll();
bool quitComboHeld();  // SELECT + L + R: leave the game

}  // namespace input
