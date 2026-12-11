// Ultimate Trainer - spawn (vehicles, people, objects) + the owner-tick queue. Owner: Paket D2. GPL-3.0-or-later.
//
// modules.h has no Spawn entry (Paket A owns it), so f_world.cpp calls SpawnInit/SpawnTick from WorldInit/WorldTick.
#pragma once
#include "context.h"

#include <functional>

namespace ut {

// Work that needs a tick following a game script which may own entities (ABI 1.10 script_owner_tick):
// DELETE_PED / DELETE_VEHICLE / SET_ENTITY_AS_MISSION_ENTITY / PAUSE_CLOCK (shvi.h:256-267).
// Runs at once when this tick is such a tick, otherwise waits for one (max 600 ticks, then dropped + logged).
// Quelle: MOD samples/trainer/trainer.hpp:1151-1174 (OnOwnerTick / StepOwnerWork). Script fiber only.
// Counter line "ut: owner queued=… ran_now=… ran_later=… waits=… dropped=…".
void OnOwnerTick(const char* what, std::function<void(TickCtx&)> work);
void OwnerWorkStep(TickCtx& c);  // once per tick (f_world.cpp WorldTick)

void SpawnInit();
void SpawnTick(TickCtx& c);

}  // namespace ut
