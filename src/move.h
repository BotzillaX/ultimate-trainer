// Ultimate Trainer - the ONE place that moves entities (owner of this header: Paket A;
// implementation: Paket C, move_core.cpp). GPL-3.0-or-later.
//
// Contract (bauplan.md §5.1):
//   SET_ENTITY_COORDS(ent, p, true, false, false, false, -1.0f) through the SDK wrapper, first flag TRUE
//   (MOD samples/trainer/trainer.hpp:654-660). `foot` is the foot point; GET_ENTITY_COORDS returns the centre
//   (MOD trainer.hpp:2028-2030). Call only from the script fiber (a module tick), never from the keyboard callback.
//   Paket C counts every call per caller: "ut: move calls=… by=noclip|tp|launch" (bauplan §7).
#pragma once
#include "context.h"

#include <shvi/natives_full.hpp>

#include <cstdint>

namespace ut {

using Vec3 = shvi::nativedb::Vec3;  // x, y, z (+pad), as the natives take it (natives_full.hpp:17)

enum class MoveBy : std::uint8_t { Noclip, Teleport, Launch };
inline const char* MoveByName(MoveBy b) { return b == MoveBy::Noclip ? "noclip" : b == MoveBy::Teleport ? "tp" : "launch"; }

// Paket C implements this in move_core.cpp. Until then it is only declared: do not call it from Paket A/B/D code.
void MoveTo(const Ref& ent, const Vec3& foot, MoveBy by);

}  // namespace ut
