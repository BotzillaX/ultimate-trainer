// Ultimate Trainer - the ONE place that moves entities (owner: Paket C). GPL-3.0-or-later, see LICENSE.
//
// bauplan §5.1. Every position change of the player or the vehicle goes through MoveTo below.
//
// Quelle: MOD samples/trainer/trainer.hpp:654-661 (MoveTo / MoveKeepingTasks):
//   SET_ENTITY_COORDS(entity, pos, true, false, false, false, -1.0f)
//   - first flag TRUE: with false the engine ends the ped's tasks on every call; repeated quickly that faulted
//     in the game's task teardown (0x143652E11) - MOD :655-659, MOD docs/TRAINER.md:161.
//   - hash 0xF9F5FD94F97BC258 is the only move the core's guard protects (MOD src/games/gta6/gta6_profile.cpp:
//     1166-1354, installed for this hash only at :1976): while an update job of the entity is pending the core
//     leaves the call out, keeps it and makes it at the start of a later tick (dropped after 3 s).
//
// NOT used anywhere in this trainer, on purpose (bauplan §5.2 "Ausdruecklich NICHT"):
//   _SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET / SET_ENTITY_COORDS_NO_OFFSET (not covered by the guard),
//   first flag false, FREEZE_ENTITY_POSITION with re-reading the position every tick.
//
// Log (bauplan §7), at most one line per second:
//   ut: move calls=N noclip=N tp=N launch=N refused=N refused_frozen=N unfreeze=N deferred=N arrived=N lost=N
// plus a line for a single move that was not at its target on the next tick (at most one such line per second).
#include "move_core.h"

#include "features.h"
#include "log.h"

#include <cmath>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

log::Counters g_c("move");

// [eigene Loesung] Watch of the last single (non-noclip) move. Built from: GET_ENTITY_COORDS (MOD
// trainer.hpp:2050), the fact that a put-off move is made on a later tick or dropped after 3 s
// (MOD gta6_profile.cpp:1248-1250, :1326-1333). Proof: counters deferred / arrived / lost.
struct Watch {
    bool used = false, started = false, deferred = false;
    Ref ent{};
    Vec3 from{}, to{};
    MoveBy by = MoveBy::Teleport;
    std::uint32_t startMs = 0, ticks = 0;
};
Watch g_w;

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
float Dist2(const Vec3& a, const Vec3& b) {  // Quelle: MOD trainer.hpp:118-121
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}
// Review 08.12. (K3): event lines of the watch at most once per second (a launch below ~12 fps starts a new
// watch every tick). The counters still count every case.
enum LineKind { kLineDeferred, kLineLater, kLineLost, kLineRefused, kLineKinds };
std::uint32_t g_lineMs[kLineKinds] = {};
bool g_lineSeen[kLineKinds] = {};
bool LineDue(LineKind k, std::uint32_t nowMs) {  // each kind of line at most once per second
    if (g_lineSeen[k] && nowMs - g_lineMs[k] < 1000) return false;
    g_lineSeen[k] = true;
    g_lineMs[k] = nowMs;
    return true;
}
// Last tick's time, for MoveTo (it has no context): set by MoveCoreTick every tick.
std::uint32_t g_nowMs = 0;
bool FreecamOn() {
    // The id is the one f_misc.cpp:351 registers; the camera freezes c.Target() (f_misc.cpp:192-193).
    const Feature* f = FindFeature("misc.freecam");
    return f && f->kind == Kind::Toggle && f->on;
}

const char* ByKey(MoveBy b) { return b == MoveBy::Noclip ? "noclip" : b == MoveBy::Teleport ? "tp" : "launch"; }

}  // namespace

void MoveTo(const Ref& ent, const Vec3& foot, MoveBy by) {
    // [eigene Loesung] never hand the engine an empty reference or a NaN/inf position. Counter: refused.
    if (!Valid(ent) || !Finite(foot)) {
        g_c.Add("refused");
        return;
    }
    // Review 08.12. M2 [eigene Loesung]: a single move (teleport step, launch) never moves an entity the free camera
    // holds frozen - "frozen + moved" is the pattern that hung the game (MOD trainer.hpp:2028-2033). Same idea as
    // f_misc.cpp:166 the other way round. NoClip refuses its start itself (f_noclip.cpp Refusal). Counter: refused_frozen.
    if (by != MoveBy::Noclip && FreecamOn()) {
        g_c.Add("refused_frozen");
        if (LineDue(kLineRefused, g_nowMs)) log::Line("move refused by=%s reason=frozen holder=freecam", ByKey(by));
        return;
    }
    if (by != MoveBy::Noclip) {  // NoClip checks its own moves every tick (f_noclip.cpp)
        Watch w;
        w.from = N::GET_ENTITY_COORDS(ent, true);
        w.to = foot;
        w.ent = ent;
        w.by = by;
        // Only a move of more than 1 m can be told apart from "still at the old place".
        w.used = Finite(w.from) && Dist2(w.from, w.to) > 1.0f;
        g_w = w;
    }
    // Quelle: MOD samples/trainer/trainer.hpp:660 - first flag true, the rest false, last value -1.0f.
    N::SET_ENTITY_COORDS(ent, foot, true, false, false, false, -1.0f);
    g_c.Add("calls");
    g_c.Add(ByKey(by));
}

void MoveNoteDeferred(MoveBy by) {
    g_c.Add("deferred");
    g_c.Add(by == MoveBy::Noclip ? "deferred_noclip" : "deferred_single");
}

const char* MoveFrozenBy(const TickCtx&, const Ref& ent) {
    if (!Valid(ent)) return nullptr;
    return FreecamOn() ? "freecam" : nullptr;
}

void MoveUnfreeze(const Ref& ent) {
    if (!Valid(ent)) return;
    N::FREEZE_ENTITY_POSITION(ent, false);  // release only; this trainer's move code never freezes
    g_c.Add("unfreeze");
}

void MoveCoreTick(TickCtx& c) {
    g_nowMs = c.nowMs;
    if (!g_w.used) return;
    if (!g_w.started) {
        g_w.started = true;
        g_w.startMs = c.nowMs;
    }
    ++g_w.ticks;
    // Only look at an entity the context holds right now (a reference from an older tick may be gone).
    if (!Valid(c.ped) || !(Same(g_w.ent, c.ped) || Same(g_w.ent, c.veh))) {
        g_w.used = false;
        return;
    }
    const Vec3 at = N::GET_ENTITY_COORDS(g_w.ent, true);
    const bool arrived = Dist2(at, g_w.to) <= Dist2(at, g_w.from);  // nearer to the target than to the start
    const std::uint32_t ms = c.nowMs - g_w.startMs;
    if (arrived) {
        g_c.Add("arrived");
        if (g_w.deferred && LineDue(kLineLater, c.nowMs)) log::Line("move made later by=%s after_ticks=%u after_ms=%u", ByKey(g_w.by), g_w.ticks, ms);
        g_w.used = false;
    } else if (!g_w.deferred) {
        g_w.deferred = true;
        MoveNoteDeferred(g_w.by);
        if (LineDue(kLineDeferred, c.nowMs))
            log::Line("move deferred by=%s want=%.1f,%.1f,%.1f at=%.1f,%.1f,%.1f (core makes it later, drops it after 3 s)",
                  ByKey(g_w.by), g_w.to.x, g_w.to.y, g_w.to.z, at.x, at.y, at.z);
    } else if (ms > 3500) {
        g_c.Add("lost");
        if (LineDue(kLineLost, c.nowMs))
            log::Line("move LOST by=%s want=%.1f,%.1f,%.1f at=%.1f,%.1f,%.1f after_ms=%u", ByKey(g_w.by), g_w.to.x, g_w.to.y,
                  g_w.to.z, at.x, at.y, at.z, ms);
        g_w.used = false;
    }
}

}  // namespace ut
