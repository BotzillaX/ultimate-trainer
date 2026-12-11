// Ultimate Trainer - player features (owner: Paket D1, f_player.cpp). GPL-3.0-or-later, see LICENSE.
//
// Main proof: Chiev VI docs/TRAINER.md:136-209 (= CH, run on larp 2026-12-06/07, Xbox 1.0.2.1).
// Template for the calls: MOD samples/trainer/trainer.hpp (GPL-3), written here in our own structure.
// Every feature has `beleg` (Datei:Zeile). Status B = confirmed in CH TRAINER.md, E = ran without fault, no read-back.
//
// Re-applying toggles: MOD Hold::Interval (trainer.hpp:121 Hold, Settings::reapplyMs = 750 ms, :246-247) and
// Hold::Frame (every tick). The registry calls `tick` every tick while a toggle is on (features.h tickWhileOn),
// the 750 ms gate is done here.
//
// Not built (bauplan §6 "Nicht aufnehmen"): armour/vitals (CH TRAINER.md:201 vitals read -1 in free roam, :110 and
// :471 armour has no native of its own), special ability off (:192).
#include "f_noclip.h"
#include "features.h"
#include "log.h"
#include "modules.h"
#include "move_core.h"
#include "settings.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

constexpr std::uint32_t kIntervalMs = 750;  // Quelle: MOD trainer.hpp:246-247 (Settings::reapplyMs = 750)

log::Counters g_c("player");

// Interval gate per toggle (MOD Feature::lastApply, trainer.hpp:337-339).
struct Gate {
    std::uint32_t last = 0;
    bool Due(std::uint32_t now) {
        if (now - last < kIntervalMs) return false;
        last = now;
        return true;
    }
};

bool NeedPed(TickCtx& c, Feature& self) {
    if (Valid(c.ped)) return true;
    self.readback = "kein Spieler-Ped";
    return false;
}

Feature& Add(Feature f) { return RegisterFeature(std::move(f)); }

Feature Make(const char* id, const char* label, Kind kind, Status st, const char* beleg, std::vector<const char*> needs) {
    Feature f;
    f.id = id;
    f.label = label;
    f.cat = Category::Player;
    f.kind = kind;
    f.status = st;
    f.beleg = beleg;
    f.needs = std::move(needs);
    return f;
}

// ---------------------------------------------------------------- launch / jump (state machine per tick)
// Quelle: MOD trainer.hpp:1529-1535 (launch 12 m/s), :1569-1574 (jump 5 m/s), :2447-2465 StepFrameHolds.
// CH TRAINER.md:156, :161, :166: on foot velocity is overridden, so the ped is raised frame by frame with
// SET_ENTITY_COORDS (first flag true) at launch speed minus gravity. The height is kept in launchZ because
// SET_ENTITY_COORDS takes the feet and GET_ENTITY_COORDS gives the centre (MOD :2449-2455, CH :226-227).
// The move itself goes ONLY through MoveTo(..., MoveBy::Launch) (Paket C), no own SET_ENTITY_COORDS.
struct Launch {
    float speed = 0.0f;  // m/s, > 0 = running
    float z = 0.0f;      // foot height we want
    std::uint32_t lastMs = 0;
    float z0 = 0.0f, zMax = 0.0f;
};
Launch g_launch;

bool StartLaunch(TickCtx& c, Feature& self, float speed, const char* what) {
    if (!NeedPed(c, self)) return false;
    if (c.inVehicle) {
        self.readback = "nur zu Fuss";
        return false;
    }
    if (NoclipActive()) {
        self.readback = "NoClip erst ausschalten";
        return false;
    }
    if (g_launch.speed > 0.0f) {
        self.readback = "laeuft schon";
        return false;
    }
    g_launch.speed = speed;
    g_launch.lastMs = c.nowMs;
    g_launch.z = N::GET_ENTITY_COORDS(c.ped, true).z - 1.0f;  // the feet (MOD :1534)
    g_launch.z0 = g_launch.z;
    g_launch.zMax = g_launch.z;
    g_c.Add(what);
    char b[64];
    std::snprintf(b, sizeof(b), "start z_fuss=%.2f v=%.0f", static_cast<double>(g_launch.z), static_cast<double>(speed));
    self.readback = b;
    return true;
}

void LaunchTick(TickCtx& c) {
    if (g_launch.speed <= 0.0f) return;
    if (!Valid(c.ped) || c.inVehicle || NoclipActive()) {  // [eigene Loesung] abort cleanly; MOD has no such guard
        g_launch.speed = 0.0f;
        g_c.Add("launch_aborted");
        return;
    }
    // Quelle: MOD :2452-2461 (dt from the ms clock, clamp 0..0.1; then z += v*dt; x/y re-read; v -= 9.8*dt)
    const float dt = std::clamp(static_cast<float>(c.nowMs - g_launch.lastMs) / 1000.0f, 0.0f, 0.1f);
    g_launch.lastMs = c.nowMs;
    g_launch.z += g_launch.speed * dt;
    const Vec3 p = N::GET_ENTITY_COORDS(c.ped, true);
    MoveTo(c.ped, V3(p.x, p.y, g_launch.z), MoveBy::Launch);
    g_launch.speed -= 9.8f * dt;
    g_launch.zMax = std::max(g_launch.zMax, g_launch.z);
    g_c.Add("launch_steps");
    if (g_launch.speed <= 0.0f)
        log::Line("player launch end rise_m=%.2f", static_cast<double>(g_launch.zMax - g_launch.z0));
}

// ---------------------------------------------------------------- state of toggles that are held
Gate g_godGate, g_autoHealGate, g_neverGate, g_offGate;

}  // namespace

void PlayerInit() {
    const Ref none{};

    // ---- Health ---------------------------------------------------------------------------------------
    {   // Unverwundbar. ID MUST be "player.god" (Paket C checks it, fragen.md 11:08).
        Feature f = Make("player.god", "Unverwundbar", Kind::Toggle, Status::E,
                         "CH docs/TRAINER.md:125 (laeuft, kein Readback); MOD trainer.hpp:1386-1387", {"SET_ENTITY_INVINCIBLE"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            N::SET_ENTITY_INVINCIBLE(c.ped, self.on);
            return true;
        };
        f.tick = [](TickCtx& c, Feature& self) {  // Hold::Interval (MOD :1386)
            if (g_godGate.Due(c.nowMs)) N::SET_ENTITY_INVINCIBLE(c.ped, self.on);
        };
        Add(std::move(f));
    }
    {   // Heilen. Quelle: MOD :1422-1424
        Feature f = Make("player.heal", "Heilen", Kind::Action, Status::E, "CH docs/TRAINER.md:125; MOD trainer.hpp:1422-1424",
                         {"SET_ENTITY_HEALTH", "GET_ENTITY_MAX_HEALTH"});
        f.run = [none](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            N::SET_ENTITY_HEALTH(c.ped, N::GET_ENTITY_MAX_HEALTH(c.ped, false), none, false, false);
            char b[48];
            std::snprintf(b, sizeof(b), "health=%d max=%d", N::GET_ENTITY_HEALTH(c.ped), N::GET_ENTITY_MAX_HEALTH(c.ped, false));
            self.readback = b;
            return true;
        };
        Add(std::move(f));
    }
    {   // Gesundheit halten. Quelle: MOD :1425-1432 (Hold::Interval)
        Feature f = Make("player.autoheal", "Gesundheit halten", Kind::Toggle, Status::E, "CH docs/TRAINER.md:125; MOD trainer.hpp:1425-1432",
                         {"SET_ENTITY_HEALTH", "GET_ENTITY_MAX_HEALTH", "GET_ENTITY_HEALTH"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) { return NeedPed(c, self); };
        f.tick = [none](TickCtx& c, Feature&) {
            if (!g_autoHealGate.Due(c.nowMs)) return;
            const int mx = N::GET_ENTITY_MAX_HEALTH(c.ped, false);
            if (N::GET_ENTITY_HEALTH(c.ped) < mx) N::SET_ENTITY_HEALTH(c.ped, mx, none, false, false);
        };
        Add(std::move(f));
    }
    {   // Max. Gesundheit auf 200 + heilen. Quelle: MOD :1452-1457; CH TRAINER.md:122 (130->200), :165, :191 (Jason 180->200)
        Feature f = Make("player.maxhealth", "Max. Gesundheit auf 200 und heilen", Kind::Action, Status::B,
                         "CH docs/TRAINER.md:122,165,191; MOD trainer.hpp:1452-1457", {"SET_PED_MAX_HEALTH", "SET_ENTITY_HEALTH"});
        f.run = [none](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            N::SET_PED_MAX_HEALTH(c.ped, 200);
            N::SET_ENTITY_HEALTH(c.ped, 200, none, false, false);
            char b[48];
            std::snprintf(b, sizeof(b), "health=%d max=%d", N::GET_ENTITY_HEALTH(c.ped), N::GET_ENTITY_MAX_HEALTH(c.ped, false));
            self.readback = b;
            return true;
        };
        Add(std::move(f));
    }

    // ---- Wanted level ----------------------------------------------------------------------------------
    {   // Fahndung loeschen. Quelle: MOD :1461-1462; CH TRAINER.md:177
        Feature f = Make("player.clearwanted", "Fahndung loeschen", Kind::Action, Status::B, "CH docs/TRAINER.md:177; MOD trainer.hpp:1461-1462",
                         {"CLEAR_PLAYER_WANTED_LEVEL", "GET_PLAYER_WANTED_LEVEL"});
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            N::CLEAR_PLAYER_WANTED_LEVEL(c.ped);  // MOD passes the ped (:1462)
            self.readback = "wanted=" + std::to_string(N::GET_PLAYER_WANTED_LEVEL(c.ped));
            return true;
        };
        Add(std::move(f));
    }
    {   // Nie gesucht. Quelle: MOD :1463-1471 (Hold::Interval); CH TRAINER.md:177
        Feature f = Make("player.neverwanted", "Nie gesucht", Kind::Toggle, Status::B, "CH docs/TRAINER.md:177; MOD trainer.hpp:1463-1471",
                         {"CLEAR_PLAYER_WANTED_LEVEL", "SET_MAX_WANTED_LEVEL", "GET_PLAYER_WANTED_LEVEL"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            if (self.on) {
                N::SET_MAX_WANTED_LEVEL(0);
                if (N::GET_PLAYER_WANTED_LEVEL(c.ped) > 0) N::CLEAR_PLAYER_WANTED_LEVEL(c.ped);
            } else {
                N::SET_MAX_WANTED_LEVEL(5);  // "the command clamps at 6; 5 is the stock story maximum" (MOD :1469)
            }
            self.readback = "wanted=" + std::to_string(N::GET_PLAYER_WANTED_LEVEL(c.ped));
            return true;
        };
        f.tick = [](TickCtx& c, Feature&) {
            if (!g_neverGate.Due(c.nowMs)) return;
            N::SET_MAX_WANTED_LEVEL(0);
            if (N::GET_PLAYER_WANTED_LEVEL(c.ped) > 0) N::CLEAR_PLAYER_WANTED_LEVEL(c.ped);
        };
        Add(std::move(f));
    }
    {   // Fahndungsstufe setzen. Quelle: MOD :1472-1477 (the raise native never lowers, so clear first); CH TRAINER.md:177
        Feature f = Make("player.setwanted", "Fahndungsstufe setzen", Kind::Int, Status::B, "CH docs/TRAINER.md:177; MOD trainer.hpp:1472-1477",
                         {"VI_RAISE_PLAYER_WANTED_LEVEL", "CLEAR_PLAYER_WANTED_LEVEL", "GET_PLAYER_WANTED_LEVEL"});
        f.i = 0;
        f.imin = 0;
        f.imax = 5;
        f.istep = 1;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            N::CLEAR_PLAYER_WANTED_LEVEL(c.ped);
            if (self.i > 0) N::VI_RAISE_PLAYER_WANTED_LEVEL(c.ped, self.i);
            self.readback = "wanted=" + std::to_string(N::GET_PLAYER_WANTED_LEVEL(c.ped));
            return true;
        };
        Add(std::move(f));
    }
    {   // Max. Fahndungsstufe. Quelle: MOD :1478-1479; CH TRAINER.md:123 (6 -> 3 -> 5)
        Feature f = Make("player.maxwanted", "Max. Fahndungsstufe", Kind::Int, Status::B, "CH docs/TRAINER.md:123; MOD trainer.hpp:1478-1479",
                         {"SET_MAX_WANTED_LEVEL"});
        f.i = 5;
        f.imin = 0;
        f.imax = 6;
        f.istep = 1;
        f.run = [](TickCtx&, Feature& self) {
            N::SET_MAX_WANTED_LEVEL(self.i);
            return true;
        };
        Add(std::move(f));
    }
    {   // Fahndungssystem aus. Quelle: MOD :1480-1481 (Hold::Interval); CH TRAINER.md:177 "stays 0 while on, 2 when off"
        Feature f = Make("player.wantedoff", "Fahndungssystem aus", Kind::Toggle, Status::B, "CH docs/TRAINER.md:177; MOD trainer.hpp:1480-1481",
                         {"_SET_DISABLE_PLAYER_WANTED_LEVEL", "GET_PLAYER_WANTED_LEVEL"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            N::_SET_DISABLE_PLAYER_WANTED_LEVEL(c.ped, self.on);
            self.readback = "wanted=" + std::to_string(N::GET_PLAYER_WANTED_LEVEL(c.ped));
            return true;
        };
        f.tick = [](TickCtx& c, Feature& self) {
            if (g_offGate.Due(c.nowMs)) N::_SET_DISABLE_PLAYER_WANTED_LEVEL(c.ped, self.on);
        };
        Add(std::move(f));
    }

    // ---- Movement --------------------------------------------------------------------------------------
    {   // Spieltempo (Zeitlupe). Quelle: MOD :2101-2105 (range 0.05..1.0, hold every frame); CH TRAINER.md:178 "scale, hold scale"
        Feature f = Make("player.timescale", "Spieltempo", Kind::Float, Status::B, "CH docs/TRAINER.md:178; MOD trainer.hpp:2101-2102",
                         {"SET_TIME_SCALE"});
        f.cat = Category::World;  // Review E 08.12.: shown in "Welt · Zeit · Wetter" next to Pause (fragen.md [11:24] BAU-D2)
        f.f = 1.0f;
        f.fmin = 0.05f;
        f.fmax = 1.0f;
        f.fstep = 0.05f;
        f.run = [](TickCtx&, Feature& self) {
            N::SET_TIME_SCALE(self.f);
            return true;
        };
        Add(std::move(f));
    }
    {   // Spieltempo halten. Quelle: MOD :2103-2105 (Hold::Frame, 1.0 when off)
        Feature f = Make("player.holdtimescale", "Spieltempo halten", Kind::Toggle, Status::B, "CH docs/TRAINER.md:178; MOD trainer.hpp:2103-2105",
                         {"SET_TIME_SCALE"});
        f.cat = Category::World;  // Review E 08.12. (see player.timescale). Registration order unchanged: world.pause still ticks last.
        f.tickWhileOn = true;
        f.run = [](TickCtx&, Feature& self) {
            const Feature* s = FindFeature("player.timescale");
            N::SET_TIME_SCALE(self.on ? (s ? s->f : 1.0f) : 1.0f);
            return true;
        };
        f.tick = [](TickCtx&, Feature&) {
            const Feature* s = FindFeature("player.timescale");
            N::SET_TIME_SCALE(s ? s->f : 1.0f);
        };
        Add(std::move(f));
    }
    {   // Bewegungsrate 0.2..1.15. Quelle: MOD :1502-1503 ("the engine takes 0 to 1.15 and drops the whole call for anything else"); CH TRAINER.md:153
        Feature f = Make("player.moverate", "Bewegungsrate", Kind::Float, Status::B, "CH docs/TRAINER.md:153; MOD trainer.hpp:1500-1503",
                         {"SET_PED_MOVE_RATE_OVERRIDE"});
        f.f = 1.0f;
        f.fmin = 0.2f;
        f.fmax = 1.15f;
        f.fstep = 0.05f;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            N::SET_PED_MOVE_RATE_OVERRIDE(c.ped, std::clamp(self.f, 0.2f, 1.15f));
            return true;
        };
        Add(std::move(f));
    }
    {   // Bewegungsrate halten. Quelle: MOD :1504-1508 (Hold::Frame)
        Feature f = Make("player.fastrun", "Bewegungsrate halten", Kind::Toggle, Status::B, "CH docs/TRAINER.md:153; MOD trainer.hpp:1504-1508",
                         {"SET_PED_MOVE_RATE_OVERRIDE"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            const Feature* r = FindFeature("player.moverate");
            // off: back to 1.0 [eigene Loesung, MOD writes nothing on off]; the value 1.0 is the neutral rate of the range
            N::SET_PED_MOVE_RATE_OVERRIDE(c.ped, self.on && r ? std::clamp(r->f, 0.2f, 1.15f) : 1.0f);
            return true;
        };
        f.tick = [](TickCtx& c, Feature&) {
            const Feature* r = FindFeature("player.moverate");
            if (r) N::SET_PED_MOVE_RATE_OVERRIDE(c.ped, std::clamp(r->f, 0.2f, 1.15f));
        };
        Add(std::move(f));
    }
    {   // Launch. Quelle: MOD :1529-1536; CH TRAINER.md:156 (2.95 -> 10.64 m), :161 first flag true
        Feature f = Make("player.launch", "Hochschleudern (zu Fuss)", Kind::Action, Status::B,
                         "CH docs/TRAINER.md:156,161,166; MOD trainer.hpp:1529-1536, :2447-2461", {"GET_ENTITY_COORDS", "SET_ENTITY_COORDS"});
        f.run = [](TickCtx& c, Feature& self) { return StartLaunch(c, self, 12.0f, "launch"); };
        Add(std::move(f));
    }
    {   // Sprung (kleiner Launch). Quelle: MOD :1569-1574; CH TRAINER.md:166 (3.14 -> ~4.5 m)
        Feature f = Make("player.jump", "Sprung", Kind::Action, Status::B, "CH docs/TRAINER.md:166; MOD trainer.hpp:1569-1574",
                         {"GET_ENTITY_COORDS", "SET_ENTITY_COORDS"});
        f.run = [](TickCtx& c, Feature& self) { return StartLaunch(c, self, 5.0f, "jump"); };
        Add(std::move(f));
    }

    // ---- Logging ---------------------------------------------------------------------------------------
    {   // Charakter loggen. Quelle: MOD :2290-2295; CH TRAINER.md:163 ("Prints the name (player_lucia)")
        Feature f = Make("player.logchar", "Charakter loggen", Kind::Action, Status::B, "CH docs/TRAINER.md:163; MOD trainer.hpp:2290-2295",
                         {"VI_GET_PLAYER_CHARACTER_HASH", "GET_PLAYER_INDEX"});
        f.run = [](TickCtx&, Feature& self) {
            const auto h = static_cast<std::uint32_t>(N::VI_GET_PLAYER_CHARACTER_HASH(N::GET_PLAYER_INDEX()));
            // names: MOD trainer_data.inc:248-249 (kCharacters)
            const char* name = h == 0x072B3FF4u ? "player_jason" : h == 0xD058819Fu ? "player_lucia" : "other";
            char b[64];
            std::snprintf(b, sizeof(b), "%s (0x%08X)", name, h);
            self.readback = b;
            log::Line("player character %s", b);
            return true;
        };
        Add(std::move(f));
    }
}

void PlayerTick(TickCtx& c) {
    if (!Valid(c.ped)) {
        g_launch.speed = 0.0f;
        return;
    }
    LaunchTick(c);
}

}  // namespace ut
