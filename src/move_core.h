// Ultimate Trainer - extras of the move core (owner: Paket C). GPL-3.0-or-later, see LICENSE.
// MoveTo itself is declared in move.h (Paket A). This header only adds the proof counters around it.
#pragma once
#include "move.h"

namespace ut {

// Quelle: MOD samples/trainer/trainer.hpp:112
inline bool Same(const Ref& a, const Ref& b) { return a.lo == b.lo && a.hi == b.hi; }
// Quelle: MOD samples/trainer/trainer.hpp:115-117
inline Vec3 V3(float x, float y, float z) { return Vec3{x, y, z, 0.0f}; }

// NoClip found that its last MoveTo was not made (entity still where it was): counted as "deferred" in
// "ut: move ...". The core keeps such a move and makes it later (MOD gta6_profile.cpp:1248-1309).
void MoveNoteDeferred(MoveBy by);

// Once per tick (called by TeleportTick): checks whether the last single move (teleport, launch) has
// arrived, i.e. target != actual position -> "deferred", later "made later" or "LOST". [eigene Loesung]
void MoveCoreTick(TickCtx& c);

// Review 08.12. M2: is this entity held frozen by another module right now? Returns the holder's name or nullptr.
// Known holder with a queryable state: the free camera (f_misc.cpp:193 freezes c.Target() while misc.freecam is on).
const char* MoveFrozenBy(const TickCtx& c, const Ref& ent);

// Review 08.12. M2: lift a freeze in a controlled way before an entity is moved, as f_misc.cpp:157-161 does
// (FREEZE_ENTITY_POSITION(e, false); MOD trainer.hpp:806, KE src/noclip.cpp:67). For holders without a queryable
// state (the car held while a spawn job waits, f_spawn.cpp:322). Counter "unfreeze" in "ut: move".
void MoveUnfreeze(const Ref& ent);

}  // namespace ut
