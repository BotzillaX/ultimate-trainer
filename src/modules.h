// Ultimate Trainer - entry points of every package, called by Paket A (plugin_main.cpp / tick.cpp).
// Owner: Paket A. Each package owns the .cpp that defines its functions (bauplan §9). GPL-3.0-or-later.
//
// Order per tick (tick.cpp): context -> InputTick (B) -> Noclip/Teleport (C) -> Player/Vehicle/Weapons/
// World/Misc (D) -> registry toggles -> test commands -> MenuTick (B, draws last) -> per-second log -> script_wait(0).
// All *Init and *Tick run on the script fiber: natives allowed (SDK wrappers natives_full.hpp only), no script_wait.
#pragma once
#include "context.h"

#include <cstdint>
#include <string>

namespace ut {

// Paket A (tick.cpp)
void ScriptMain(void* user);

// Paket B - input.cpp
// Called on the GAME WINDOW thread by the host (shvi.h keyboard_register): NO natives, no settings, no
// Counters here - only store the key into an atomic/queue and handle it in InputTick (bauplan §3).
void InputOnKey(std::uint32_t vk, bool down);
void InputInit();
void InputTick(TickCtx& c);  // fills c.actions, c.menuOpen, c.uiHidden; read first, then disable controls
// Paket B - menu.cpp
void MenuInit();
void MenuTick(TickCtx& c);   // menu logic + drawing (ui.hpp / vi_ui.hpp)

// Paket C - f_noclip.cpp, f_teleport.cpp (move_core.cpp: MoveTo, see move.h)
void NoclipInit();
void NoclipTick(TickCtx& c);
void TeleportInit();
void TeleportTick(TickCtx& c);

// Paket D - f_player.cpp, f_vehicle.cpp, f_weapons.cpp, f_world.cpp, f_misc.cpp
void PlayerInit();
void PlayerTick(TickCtx& c);
void VehicleInit();
void VehicleTick(TickCtx& c);
void WeaponsInit();
void WeaponsTick(TickCtx& c);
void WorldInit();
void WorldTick(TickCtx& c);
void MiscInit();
void MiscTick(TickCtx& c);

// Paket A - testcmd.cpp
namespace testcmd {
void Init(const std::string& path);
void Step(TickCtx& c);
}  // namespace testcmd

}  // namespace ut
