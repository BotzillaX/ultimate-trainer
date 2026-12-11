// Ultimate Trainer - input helpers shared by input.cpp and menu.cpp (owner: Paket B). GPL-3.0-or-later.
//
// Everything here runs on the script fiber only (InputOnKey in modules.h is the one window-thread entry).
// The ActionState contract is in actions.h. One addition for menu.cpp: for the navigation actions
// menu.up / menu.down / menu.left / menu.right, `pressed` is also true on hold-repeat ticks
// (design.md §2.3: first repeat after 320 ms, then every 75 ms, after 1.2 s every 35 ms). HeldMs() says
// how long the key is held (menu.cpp uses it for the x5 step, design.md §2.3).
#pragma once
#include "actions.h"

#include <cstdint>
#include <string>

namespace ut::input {

enum class Glyphs : std::uint8_t { Ps, Xbox, Kbd };

bool MenuOpen();
void OpenMenu(const char* by);
// Closes our menu; every pad button held right now stays blocked for the game until it is released + 2 ticks
// (design.md §2.4). menu.cpp calls this for "back" on the top level.
void CloseMenu(const char* by);

Glyphs CurrentGlyphs();       // what the help line shows: last input source + ui.glyphs (design.md §2.8)
bool PsGlyphsAllowed();       // ui.psglyphs (design.md §2.8 T4: draw the PS symbols or words)
bool NumLockOff();            // design.md §1.2 hint
int TapCount();               // 4x d-pad-down counter (design.md §2.5), for the dots
const char* HiddenReason();   // "" = visible; else why ctx.uiHidden is set (design.md §5.3)
bool NoclipOn();              // tp.noclip feature (Paket C) or setting
std::uint32_t HeldMs(Action a);

// Keyboard text for the search (design.md §2.2 menu.search). While capture is on, letters/digits/space go
// into the text buffer instead of being actions; '\b' = backspace, '\x1b' = Esc. Taken once per call.
void SetTextCapture(bool on);
std::string TakeTyped();

}  // namespace ut::input
