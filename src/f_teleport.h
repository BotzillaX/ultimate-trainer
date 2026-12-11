// Ultimate Trainer - teleport helpers for other modules (owner: Paket C). GPL-3.0-or-later, see LICENSE.
#pragma once
#include "move.h"

namespace ut {

// Remembers a place for "tp.back" (design.md §5.1 "Zurueck zum letzten Ort": the place before a teleport
// and the place where NoClip was switched on). Heading in radians (MOD trainer.hpp:113).
void TeleportRememberBack(const Vec3& pos, float heading);

// Review 08.12. M4: true while the engine still runs a START_PLAYER_TELEPORT (IS_PLAYER_TELEPORT_ACTIVE, asked only
// if the native is bound). Quelle: CH samples/trainer/trainer.hpp:4543-4546. Script fiber only.
bool TeleportEngineActive();

}  // namespace ut
