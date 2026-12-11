// Ultimate Trainer - what every module sees per tick (owner: Paket A). GPL-3.0-or-later.
// Modelled on MOD samples/trainer/trainer.hpp:170-177 (struct Ctx) and :304-318 (filled each tick).
#pragma once
#include "actions.h"

#include <shvi/shvi.h>

#include <cstdint>

namespace ut {

using Ref = shvi_entity_ref;
// Quelle: MOD samples/trainer/trainer.hpp:111 (a reference is valid when either word is non-zero)
inline bool Valid(const Ref& r) { return r.lo != 0 || r.hi != 0; }

// What the host offers (set once in shvi_plugin_load, plugin_main.cpp).
struct HostCaps {
    unsigned abiMajor = 0, abiMinor = 0, apiSize = 0;
    bool nativeExists = false;   // ABI 1.5 native_exists (shvi.h)
    bool ownerTick = false;      // ABI 1.10 script_owner_tick (shvi.h:255-267)
    bool noclipAllowed = false;  // ABI >= 1.10 = core with the move guard (bauplan §2, K1)
};
const HostCaps& Caps();  // plugin_main.cpp

struct TickCtx {
    std::uint64_t tick = 0;  // ticks since ScriptMain started
    std::uint32_t nowMs = 0; // steady clock, ms (MOD trainer_main.cpp:25-28)
    float dt = 0.0f;         // seconds since the previous tick, NOT clamped (MOD trainer.hpp:306).
                             // Movement must clamp itself: min(dt, 0.1) (bauplan §5.2 step 6).
    Ref ped{};               // PLAYER_PED_ID (MOD trainer.hpp:310)
    Ref veh{};               // GET_VEHICLE_PED_IS_USING(ped, false), or zero (MOD trainer.hpp:313-315)
    bool inVehicle = false;
    Ref Target() const { return inVehicle ? veh : ped; }  // MOD trainer.hpp:176

    // Written by Paket B (InputTick) before the feature ticks run, read by everyone else.
    Actions actions{};
    bool menuOpen = false;   // our menu is open (Paket B)
    bool uiHidden = false;   // menu hidden: fade/switch/death/pause (design.md §5.3), Paket B
};

}  // namespace ut
