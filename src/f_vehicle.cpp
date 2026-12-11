// Ultimate Trainer - vehicle features without spawning (owner: Paket D1, f_vehicle.cpp). GPL-3.0-or-later, see LICENSE.
// Spawning is Paket D2 (f_spawn.cpp).
//
// Main proof: Chiev VI docs/TRAINER.md:136-209 (= CH). Template for the calls: MOD samples/trainer/trainer.hpp:1690-1860
// (GPL-3), written here in our own structure. Every feature has `beleg` (Datei:Zeile).
//
// Boost (Kevin's duty, entscheidungen.md K6 + 08.12.): SET_VEHICLE_FORWARD_SPEED(veh, veh.boostkmh / 3.6, false),
// MOD trainer.hpp:1724-1728, CH TRAINER.md:179 ("boost" confirmed). Fired ONLY by ctx.actions[Action::VehBoost].pressed
// (Paket B input.cpp guards: fresh press, not after menu/pause/map close, not during NoClip; fragen.md 11:10).
// No own key polling here. A motorbike throws the rider off (CH TRAINER.md:219): the hint is in `beleg`.
//
// Owner-tick features (delete: CH TRAINER.md:147-148, MOD trainer.hpp:1770-1778) are registered with needsCoreK1
// and show BLOCKED on the old core ABI 1.7 (bauplan §2).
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

constexpr std::uint32_t kIntervalMs = 750;   // MOD trainer.hpp:246-247 (Settings::reapplyMs)

log::Counters g_c("vehicle");

struct Gate {
    std::uint32_t last = 0;
    bool Due(std::uint32_t now) {
        if (now - last < kIntervalMs) return false;
        last = now;
        return true;
    }
};
Gate g_godGate, g_repairGate, g_invisGate, g_gravGate;

bool NeedVeh(TickCtx& c, Feature& self) {
    if (c.inVehicle && Valid(c.veh)) return true;
    self.readback = "nicht im Fahrzeug";
    return false;
}

Feature Make(const char* id, const char* label, Kind kind, Status st, const char* beleg, std::vector<const char*> needs) {
    Feature f;
    f.id = id;
    f.label = label;
    f.cat = Category::Vehicle;
    f.kind = kind;
    f.status = st;
    f.beleg = beleg;
    f.needs = std::move(needs);
    return f;
}
Feature& Add(Feature f) { return RegisterFeature(std::move(f)); }

// Double press for dangerous actions (design.md §5.1: "Fahrzeug loeschen/explodieren"): Feature::confirm = true, the
// menu asks for the second press (menu.cpp Select). Review E 08.12.: the own readback way of D1 was replaced by it.

// ---------------------------------------------------------------- delete (needs a tick after a script that may own entities)
// Quelle: MOD trainer.hpp:1157-1175 (OnOwnerTick/StepOwnerWork: run at once when script_owner_tick()==OK, else wait,
// give up after 600 ticks), :1770-1778 (grab with SET_ENTITY_AS_MISSION_ENTITY, then DELETE_VEHICLE(address of the ref)).
// CH TRAINER.md:147: "DELETE_VEHICLE deletes only what the calling script owns -> owner tick after SET_ENTITY_AS_MISSION_ENTITY".
struct DeleteJob {
    bool pending = false;
    int waits = 0;
    bool verify = false;
    std::uint32_t askedMs = 0;
};
DeleteJob g_del;

void StepDelete(TickCtx& c) {
    if (g_del.verify) {  // CH TRAINER.md:179 "delete (the driver was on foot afterwards)" = the read-back
        if (!c.inVehicle) {
            g_del.verify = false;
            g_c.Add("deleted_ok");
            log::Line("veh delete done: driver is on foot after %u ms", c.nowMs - g_del.askedMs);
        } else if (c.nowMs - g_del.askedMs > 3000) {
            g_del.verify = false;
            g_c.Add("deleted_not_seen");
            log::Line("veh delete NOT seen: driver still in a vehicle after 3 s");
        }
    }
    if (!g_del.pending) return;
    if (shvi::script_owner_tick() != SHVI_OK) {
        if (++g_del.waits > 600) {  // MOD :1166-1168
            g_del.pending = false;
            g_c.Add("delete_dropped");
            log::Line("veh delete dropped: no owner tick in 600 ticks");
        }
        return;
    }
    g_del.pending = false;
    if (!c.inVehicle || !Valid(c.veh)) return;
    Ref v = c.veh;
    N::SET_ENTITY_AS_MISSION_ENTITY(v, true, true);
    N::DELETE_VEHICLE(shvi_p2u(&v));  // takes the address of the reference and clears it (MOD :1176 comment)
    g_del.verify = true;
    g_del.askedMs = c.nowMs;
    g_c.Add("delete_calls");
}

// ---------------------------------------------------------------- boost
// Watches the speed one second after a boost: bauplan §7 "ut: boost veh speed_before=... set=... after_1s=...".
struct BoostWatch {
    bool active = false;
    Ref veh{};
    std::uint32_t atMs = 0;
    float before = 0, set = 0;
};
BoostWatch g_bw;

bool DoBoost(TickCtx& c, Feature& self, const char* by) {
    if (!NeedVeh(c, self)) {
        g_c.Add("boost_no_vehicle");
        return false;
    }
    // 11.12. (Kevin): the menu value is km/h; the native takes m/s (1 m/s = 3.6 km/h, SI definition).
    const Feature* sp = FindFeature("veh.boostkmh");
    const float speed = (sp ? sp->f : 144.0f) / 3.6f;
    const float before = N::GET_ENTITY_SPEED(c.veh);
    N::SET_VEHICLE_FORWARD_SPEED(c.veh, speed, false);  // Quelle: MOD trainer.hpp:1725-1728
    g_bw = BoostWatch{true, c.veh, c.nowMs + 1000, before, speed};
    g_c.Add("boosts");
    char b[64];
    std::snprintf(b, sizeof(b), "before=%.0f km/h set=%.0f km/h", static_cast<double>(before) * 3.6,
                  static_cast<double>(speed) * 3.6);
    self.readback = b;
    log::Line("boost veh by=%s kmh_before=%.0f set=%.0f", by, static_cast<double>(before) * 3.6, static_cast<double>(speed) * 3.6);
    return true;
}

void StepBoostWatch(TickCtx& c) {
    if (!g_bw.active || c.nowMs < g_bw.atMs) return;
    g_bw.active = false;
    if (!Valid(c.veh) || c.veh.lo != g_bw.veh.lo || c.veh.hi != g_bw.veh.hi) {
        log::Line("boost veh kmh_before=%.0f set=%.0f after_1s=n/a (vehicle changed)", static_cast<double>(g_bw.before) * 3.6,
                  static_cast<double>(g_bw.set) * 3.6);
        return;
    }
    log::Line("boost veh kmh_before=%.0f set=%.0f after_1s=%.0f", static_cast<double>(g_bw.before) * 3.6,
              static_cast<double>(g_bw.set) * 3.6, static_cast<double>(N::GET_ENTITY_SPEED(c.veh)) * 3.6);
}

}  // namespace

void VehicleInit() {
    const Ref none{};

    // ---- Boost ------------------------------------------------------------------------------------------
    {   // Boost an/aus (setting veh.boost). The press itself comes from Paket B as Action::VehBoost.
        Feature f = Make("veh.boost", "Boost (Taste B)", Kind::Toggle, Status::B,
                         "CH docs/TRAINER.md:179; MOD trainer.hpp:1724-1728. Hinweis: Motorrad wirft den Fahrer ab (CH TRAINER.md:219)",
                         {"SET_VEHICLE_FORWARD_SPEED"});
        f.settingKey = "veh.boost";
        f.on = true;  // default of settings.cpp (veh.boost = 1)
        f.run = [](TickCtx&, Feature&) { return true; };
        Add(std::move(f));
    }
    {
        Feature f = Make("veh.boostkmh", "Boost-Tempo (km/h)", Kind::Float, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1724",
                         {});
        f.settingKey = "veh.boostkmh";  // km/h since 11.12.; same range as before: 5-150 m/s = 18-540 km/h
        f.f = 144.0f;
        f.fmin = 20.0f;
        f.fmax = 540.0f;
        f.fstep = 10.0f;
        f.run = [](TickCtx&, Feature&) { return true; };
        Add(std::move(f));
    }
    {   // Test/menu way to fire a boost without the key (testcmd "veh.boostnow"). Quelle: MOD :1725-1728 (the action veh.boost)
        Feature f = Make("veh.boostnow", "Boost jetzt", Kind::Action, Status::B,
                         "CH docs/TRAINER.md:179; MOD trainer.hpp:1725-1728. Hinweis: Motorrad wirft den Fahrer ab (CH TRAINER.md:219)",
                         {"SET_VEHICLE_FORWARD_SPEED", "GET_ENTITY_SPEED"});
        f.run = [](TickCtx& c, Feature& self) { return DoBoost(c, self, "cmd"); };
        Add(std::move(f));
    }

    // ---- Condition --------------------------------------------------------------------------------------
    {   // Reparieren. Quelle: MOD :1694-1703 (VI healths are 0..1, not 0..1000); CH TRAINER.md:179
        Feature f = Make("veh.repair", "Reparieren", Kind::Action, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1694-1703",
                         {"SET_VEHICLE_FIXED", "SET_VEHICLE_ENGINE_HEALTH", "SET_VEHICLE_BODY_HEALTH", "SET_VEHICLE_PETROL_TANK_HEALTH",
                          "GET_VEHICLE_ENGINE_HEALTH"});
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_VEHICLE_FIXED(c.veh);
            N::SET_VEHICLE_ENGINE_HEALTH(c.veh, 1.0f);
            N::SET_VEHICLE_BODY_HEALTH(c.veh, 1.0f);
            N::SET_VEHICLE_PETROL_TANK_HEALTH(c.veh, 1.0f);
            char b[40];
            std::snprintf(b, sizeof(b), "engine=%.2f", static_cast<double>(N::GET_VEHICLE_ENGINE_HEALTH(c.veh)));
            self.readback = b;
            return true;
        };
        Add(std::move(f));
    }
    {   // Auto-Reparatur. Quelle: MOD :1716-1720 (Hold::Interval) - the threshold 900 is MOD's literal, as tested in CH :179.
        // [Hinweis] VI healths are 0..1 (MOD :1699; NativeDB coverage.md:453 GET_VEHICLE_ENGINE_HEALTH "1 on an untouched
        // vehicle, 0 after EXPLODE_VEHICLE"), so SET_VEHICLE_FIXED runs at every interval; that is the tested form (CH :179).
        // Review E 08.12.: no repo with a VI-scale threshold found -> kept as tested, noted in board/review.md.
        Feature f = Make("veh.autorepair", "Auto-Reparatur", Kind::Toggle, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1716-1720",
                         {"SET_VEHICLE_FIXED", "GET_VEHICLE_ENGINE_HEALTH", "GET_VEHICLE_BODY_HEALTH"});
        f.tickWhileOn = true;
        f.run = [](TickCtx&, Feature&) { return true; };  // the work is in tick (MOD Hold::Interval)
        f.tick = [](TickCtx& c, Feature&) {
            if (!c.inVehicle || !g_repairGate.Due(c.nowMs)) return;
            // Kevin 11.12.2026: in first person the seated camera jumped ~0.8 cm for one frame every 751-779 ms (vodka
            // trace, agent ego5) - this interval re-fixing an untouched car. [eigene Loesung] on the VI scale noted above
            // (0..1, 1 = untouched): repair only once a health has dropped below untouched.
            if (N::GET_VEHICLE_ENGINE_HEALTH(c.veh) < 0.999f || N::GET_VEHICLE_BODY_HEALTH(c.veh) < 0.999f) {
                N::SET_VEHICLE_FIXED(c.veh);
                g_c.Add("autorepair_fixed");
            }
        };
        Add(std::move(f));
    }
    {   // Unverwundbar. ID MUST be "veh.god" (Paket C checks it, fragen.md 11:08). Quelle: MOD :1707-1715
        Feature f = Make("veh.god", "Unverwundbar", Kind::Toggle, Status::B, "CH docs/TRAINER.md:179 (invincible); MOD trainer.hpp:1707-1715",
                         {"SET_ENTITY_INVINCIBLE", "SET_VEHICLE_STRONG", "SET_VEHICLE_TYRES_CAN_BURST", "SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED"});
        f.tickWhileOn = true;
        auto apply = [](TickCtx& c, bool on) {
            N::SET_ENTITY_INVINCIBLE(c.veh, on);
            N::SET_VEHICLE_STRONG(c.veh, on);
            N::SET_VEHICLE_TYRES_CAN_BURST(c.veh, !on);
            N::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(c.veh, !on);
        };
        f.run = [apply](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            apply(c, self.on);
            return true;
        };
        f.tick = [apply](TickCtx& c, Feature& self) {
            if (c.inVehicle && g_godGate.Due(c.nowMs)) apply(c, self.on);
        };
        Add(std::move(f));
    }
    {   // Reifen platzen / reparieren. Quelle: MOD :1758-1761, :1804-1807; CH TRAINER.md:179 "burst / fix tyres"
        Feature f = Make("veh.bursttyres", "Reifen platzen lassen", Kind::Action, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1758-1761",
                         {"SET_VEHICLE_TYRE_BURST"});
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            for (int t = 0; t < 8; ++t) N::SET_VEHICLE_TYRE_BURST(c.veh, t, true, 1000.0f);
            return true;
        };
        Add(std::move(f));
        Feature g = Make("veh.fixtyres", "Reifen reparieren", Kind::Action, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1804-1807",
                         {"SET_VEHICLE_TYRE_FIXED"});
        g.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            for (int t = 0; t < 8; ++t) N::SET_VEHICLE_TYRE_FIXED(c.veh, t);
            return true;
        };
        Add(std::move(g));
    }

    // ---- Doors and locks ---------------------------------------------------------------------------------
    {   // Schloesser. Quelle: MOD :1739-1742; CH TRAINER.md:179 "locks"
        Feature f = Make("veh.locks", "Tuerschloesser", Kind::Choice, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1739-1742",
                         {"SET_VEHICLE_DOORS_LOCKED"});
        f.options = {"Keine", "Offen", "Zugesperrt", "Fuer Spieler zu", "Zu (Spieler drin)"};  // MOD :1740-1741
        f.i = 1;
        f.imin = 0;
        f.imax = 4;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_VEHICLE_DOORS_LOCKED(c.veh, self.i);
            return true;
        };
        Add(std::move(f));
    }
    {   // Tueren auf / zu. Quelle: MOD :1743-1749; CH TRAINER.md:179 "open / close doors"
        Feature f = Make("veh.opendoors", "Alle Tueren oeffnen", Kind::Action, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1743-1746",
                         {"SET_VEHICLE_DOOR_OPEN"});
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            for (int d = 0; d < 6; ++d) N::SET_VEHICLE_DOOR_OPEN(c.veh, d, false, true);
            return true;
        };
        Add(std::move(f));
        Feature g = Make("veh.closedoors", "Alle Tueren schliessen", Kind::Action, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1747-1749",
                         {"SET_VEHICLE_DOORS_SHUT"});
        g.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_VEHICLE_DOORS_SHUT(c.veh, true);
            return true;
        };
        Add(std::move(g));
    }

    // ---- Driving -----------------------------------------------------------------------------------------
    {   // Motor an/aus. Quelle: MOD :1721-1723 (Hold::None); CH TRAINER.md:182 "engine off / on (off delays the start by about 1 s)"
        Feature f = Make("veh.engine", "Motor laeuft", Kind::Toggle, Status::B, "CH docs/TRAINER.md:182; MOD trainer.hpp:1721-1723",
                         {"SET_VEHICLE_ENGINE_ON"});
        f.on = true;  // an engine normally runs: "off" = switch it off [eigene Lösung für den Startwert; MOD startet auf aus]
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_VEHICLE_ENGINE_ON(c.veh, self.on, true, false);
            return true;
        };
        Add(std::move(f));
    }
    {   // Stopp. Quelle: MOD :1729-1731; CH TRAINER.md:179 "stop"
        Feature f = Make("veh.stop", "Stopp", Kind::Action, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1729-1731",
                         {"SET_VEHICLE_FORWARD_SPEED"});
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_VEHICLE_FORWARD_SPEED(c.veh, 0.0f, false);
            return true;
        };
        Add(std::move(f));
    }
    {   // Motorleistung (Prozent). Quelle: MOD :1814-1819; CH TRAINER.md:172 (SET_VEHICLE_CHEAT_POWER_INCREASE changed nothing)
        Feature f = Make("veh.power", "Motorleistung (Prozent, 0 = normal)", Kind::Float, Status::B,
                         "CH docs/TRAINER.md:172; MOD trainer.hpp:1814-1819", {"MODIFY_VEHICLE_TOP_SPEED"});
        f.f = 0.0f;
        f.fmin = 0.0f;
        f.fmax = 300.0f;
        f.fstep = 25.0f;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::MODIFY_VEHICLE_TOP_SPEED(c.veh, self.f);
            return true;
        };
        Add(std::move(f));
    }
    {   // Tempolimit. Quelle: MOD :1820-1824; CH TRAINER.md:154 (SET_VEHICLE_MAX_SPEED wirkungslos, SET_ENTITY_MAX_SPEED 4.98 at 5)
        Feature f = Make("veh.maxspeed", "Tempolimit (m/s)", Kind::Float, Status::B, "CH docs/TRAINER.md:154; MOD trainer.hpp:1820-1824",
                         {"SET_ENTITY_MAX_SPEED"});
        f.f = 80.0f;
        f.fmin = 5.0f;
        f.fmax = 300.0f;
        f.fstep = 5.0f;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_ENTITY_MAX_SPEED(c.veh, self.f);
            char b[40];
            std::snprintf(b, sizeof(b), "limit=%.0f", static_cast<double>(self.f));
            self.readback = b;
            return true;
        };
        Add(std::move(f));
    }
    {   // Burnout (holds the car, SET_ENTITY_VELOCITY 0 every frame). Quelle: MOD :1799-1803; CH TRAINER.md:164, :196-199
        Feature f = Make("veh.burnout", "Burnout (haelt das Auto, Gas geben)", Kind::Toggle, Status::B,
                         "CH docs/TRAINER.md:164 (2026-12-07: 9 s Vollgas 1,3 m); MOD trainer.hpp:1799-1803", {"SET_ENTITY_VELOCITY"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) { return !self.on || NeedVeh(c, self); };
        f.tick = [](TickCtx& c, Feature&) {
            if (c.inVehicle && !NoclipActive()) N::SET_ENTITY_VELOCITY(c.veh, V3(0.0f, 0.0f, 0.0f));
        };
        Add(std::move(f));
    }
    {   // Unsichtbar. Quelle: MOD :1755-1757; CH TRAINER.md:179 "invisible"
        Feature f = Make("veh.invisible", "Fahrzeug unsichtbar", Kind::Toggle, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1755-1757",
                         {"SET_ENTITY_VISIBLE"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_ENTITY_VISIBLE(c.veh, !self.on);
            return true;
        };
        f.tick = [](TickCtx& c, Feature& self) {
            if (c.inVehicle && g_invisGate.Due(c.nowMs)) N::SET_ENTITY_VISIBLE(c.veh, !self.on);
        };
        Add(std::move(f));
    }
    {   // Schwerkraft aus. Quelle: MOD :1752-1754; CH TRAINER.md:167, :179 "no gravity"
        Feature f = Make("veh.nogravity", "Keine Schwerkraft (Fahrzeug)", Kind::Toggle, Status::B,
                         "CH docs/TRAINER.md:167,179; MOD trainer.hpp:1752-1754", {"SET_VEHICLE_GRAVITY"});
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::SET_VEHICLE_GRAVITY(c.veh, !self.on);
            return true;
        };
        f.tick = [](TickCtx& c, Feature& self) {
            if (c.inVehicle && g_gravGate.Due(c.nowMs)) N::SET_VEHICLE_GRAVITY(c.veh, !self.on);
        };
        Add(std::move(f));
    }

    // ---- Dangerous (double press) -------------------------------------------------------------------------
    {   // Explodieren. Quelle: MOD :1767-1769; CH TRAINER.md:179 "explode"
        Feature f = Make("veh.explode", "Explodieren (2x druecken)", Kind::Action, Status::B, "CH docs/TRAINER.md:179; MOD trainer.hpp:1767-1769",
                         {"EXPLODE_VEHICLE"});
        f.confirm = true;  // design.md §5.1, menu asks twice
        f.desc = "Sprengt das Fahrzeug, in dem du sitzt. Zweimal druecken.";
        f.run = [none](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            N::EXPLODE_VEHICLE(c.veh, true, false, none);
            return true;
        };
        Add(std::move(f));
    }
    {   // Loeschen (needs the owner tick). Quelle: MOD :1770-1779; CH TRAINER.md:147-148, :179
        Feature f = Make("veh.delete", "Fahrzeug loeschen (2x druecken)", Kind::Action, Status::B,
                         "CH docs/TRAINER.md:147-148,179 (Owner-Tick); MOD trainer.hpp:1157-1175, :1770-1779",
                         {"DELETE_VEHICLE", "SET_ENTITY_AS_MISSION_ENTITY"});
        f.needsCoreK1 = true;  // script_owner_tick = ABI 1.10 (bauplan §2)
        f.confirm = true;      // design.md §5.1, menu asks twice
        f.desc = "Loescht das Fahrzeug, in dem du sitzt (auf einem Owner-Tick). Zweimal druecken.";
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedVeh(c, self)) return false;
            g_del.pending = true;
            g_del.waits = 0;
            StepDelete(c);  // at once when this tick may own entities, else VehicleTick waits for the owner tick
            self.readback = g_del.pending ? "wartet auf Owner-Tick" : "angefordert";
            return true;
        };
        Add(std::move(f));
    }
}

void VehicleTick(TickCtx& c) {
    if (!Valid(c.ped)) return;
    // Boost: only from the action B filled (input.cpp), switched by the setting veh.boost (MOD :1724-1728).
    if (c.actions[Action::VehBoost].pressed) {
        const Feature* on = FindFeature("veh.boost");
        Feature* me = FindFeature("veh.boostnow");
        if (on && on->on && me && me->blocked.empty()) {
            Feature tmp;  // readback only goes to the log line written in DoBoost
            DoBoost(c, tmp, c.actions[Action::VehBoost].src == InputSrc::Pad ? "pad" : "kbd");
        } else {
            g_c.Add("boost_off_or_blocked");
        }
    }
    StepBoostWatch(c);
    StepDelete(c);
}

}  // namespace ut
