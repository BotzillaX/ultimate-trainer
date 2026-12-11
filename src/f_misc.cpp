// Ultimate Trainer - miscellaneous features: clear area, traffic/pedestrian density, colour filter, free camera,
// position/entity logs (owner: Paket D1, f_misc.cpp). GPL-3.0-or-later, see LICENSE.
//
// Main proof: Chiev VI docs/TRAINER.md:136-209 (= CH). Template for the calls: MOD samples/trainer/trainer.hpp (GPL-3),
// written here in our own structure. Every feature has `beleg` (Datei:Zeile).
//
// Feature ids: "misc.*" (D2 owns f_world.cpp with time/weather and may use "world.*"). Clear area and densities are
// shown in the category World (bauplan §6 puts them under "Welt"), the rest under Misc.
//
// Owner tick: the free camera (CREATE_CAMERA faulted without an owning script, CH TRAINER.md:149,184;
// MOD trainer.hpp:802-840) is registered with needsCoreK1 (ABI 1.10, bauplan §2) and shows BLOCKED on the old core.
// Clear area: MOD trainer.hpp:2193-2197 calls CLEAR_AREA directly (no owner tick), confirmed in CH TRAINER.md:183
// (144 -> 104 peds); the bauplan's remark "(Owner-Tick)" for it is not in that code [Abweichung, gemeldet].
//
// Not built: HUD hiding (CH TRAINER.md:261, no natives), money (:245).
#include "f_noclip.h"
#include "features.h"
#include "log.h"
#include "modules.h"
#include "move_core.h"
#include "settings.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

constexpr std::uint32_t kIntervalMs = 750;  // MOD trainer.hpp:246-247
constexpr float kDegToRad = 0.017453292f;   // MOD trainer.hpp:113

log::Counters g_c("misc");

Feature Make(const char* id, const char* label, Category cat, Kind kind, Status st, const char* beleg, std::vector<const char*> needs) {
    Feature f;
    f.id = id;
    f.label = label;
    f.cat = cat;
    f.kind = kind;
    f.status = st;
    f.beleg = beleg;
    f.needs = std::move(needs);
    return f;
}
Feature& Add(Feature f) { return RegisterFeature(std::move(f)); }

bool NeedPed(TickCtx& c, Feature& self) {
    if (Valid(c.ped)) return true;
    self.readback = "kein Spieler-Ped";
    return false;
}

// joaat of a lower-cased name. Quelle: MOD samples/trainer/trainer_models.hpp:37-46 (HashName32)
constexpr std::uint32_t HashName32(std::string_view s) {
    std::uint32_t h = 0;
    for (char ch : s) {
        const char l = (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch - 'A' + 'a') : ch;
        h += static_cast<std::uint8_t>(l);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

// ---------------------------------------------------------------- clear area (double press)
struct Watch {  // counts around the player before/after, logged 1.5 s later (CH TRAINER.md:183 "144 -> 104 peds")
    bool active = false;
    std::uint32_t atMs = 0;
    int peds = 0, vehs = 0;
    float radius = 0;
};
Watch g_clearWatch;

// Counts entities of one kind within radius of the player. Quelle: MOD trainer.hpp:636-651 (Nearby), shvi::world_get_all.
int CountNear(TickCtx& c, std::uint32_t kind, float radius) {
    std::vector<Ref> buf(512);
    int n = shvi::world_get_all(kind, buf.data(), static_cast<int>(buf.size()));
    if (n < 0) n = 0;
    n = std::min<int>(n, static_cast<int>(buf.size()));
    const Vec3 me = N::GET_ENTITY_COORDS(c.ped, true);
    int in = 0;
    for (int i = 0; i < n; ++i) {
        const Ref& r = buf[static_cast<std::size_t>(i)];
        if (!Valid(r) || (r.lo == c.ped.lo && r.hi == c.ped.hi) || (r.lo == c.veh.lo && r.hi == c.veh.hi && Valid(c.veh))) continue;
        const Vec3 p = N::GET_ENTITY_COORDS(r, false);
        const float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        if (dx * dx + dy * dy + dz * dz <= radius * radius) ++in;
    }
    return in;
}

// ---------------------------------------------------------------- colour filter
// Quelle: MOD trainer.hpp:844-858 (modifier names from ragetools/vi-data timecycles.json, as the MOD comment says)
struct ColourFilter {
    const char* label;
    const char* modifier;
};
constexpr ColourFilter kFilters[] = {
    {"Aus", nullptr},          {"Vice Neon", "MISSION_Prolgue_intro19"}, {"Miami Pink", "TC_MOD_Volume_Test"},
    {"Golden Hour", "MISSION_Prolgue_intro24"}, {"Synthwave", "MISSION_Prolgue_intro18"}, {"Noir", "Game_MeditationEndFail_Dark"},
    {"Alter Film", "Overlay_DroneDesat"}, {"Nachtsicht", "EquipmentNightVision_Dark"},
};
constexpr int kFilterCount = static_cast<int>(sizeof(kFilters) / sizeof(kFilters[0]));
std::uint32_t g_filterGate = 0;

void ApplyFilter() {
    const Feature* f = FindFeature("misc.filter");
    const Feature* s = FindFeature("misc.tcstrength");
    const int i = std::clamp(f ? f->i : 0, 0, kFilterCount - 1);
    if (!kFilters[i].modifier) {
        N::CLEAR_TIMECYCLE_MODIFIER();
        return;
    }
    N::SET_TRANSITION_TIMECYCLE_MODIFIER(static_cast<std::int32_t>(HashName32(kFilters[i].modifier)), 0.0f);
    N::SET_TIMECYCLE_MODIFIER_STRENGTH(s ? s->f : 1.0f);
}

// ---------------------------------------------------------------- free camera (owner tick)
// Quelle: MOD trainer.hpp:802-840 (StepFreecam), CH TRAINER.md:149 (needs the owner tick), :184 (view moves, fov changes,
// returns on off). Differences: no W/S keyboard input (MOD noclipInput_), only the sticks via GET_CONTROL_NORMAL.
struct Freecam {
    bool on = false;
    std::int32_t cam = 0;
    Vec3 pos{}, rot{};  // rot as GET_GAMEPLAY_CAM_ROT(2): x pitch, z yaw (degrees, MOD :819-820)
    Ref frozen{};
    int waits = 0;
};
Freecam g_cam;
std::vector<std::int32_t> g_camDestroy;  // cameras that wait for an owner tick to be destroyed (MOD :809)

bool OwnerOk() { return shvi::script_owner_tick() == SHVI_OK; }

void StepFreecam(TickCtx& c, Feature& f) {
    constexpr std::uint32_t kScripted = 0x019286A9u;  // default_scripted_camera (MOD :803)
    constexpr std::uint32_t kLookLR = 0xA987235Fu, kLookUD = 0xD2047988u, kMoveLR = 0x4D8FB4C1u, kMoveUD = 0xFDA83190u;  // MOD :804
    // Review E 08.12. [eigene Loesung, Gegenstueck zum Check unten]: NoClip took the entity while the camera holds it
    // frozen -> end the camera in this same tick (unfreeze). Frozen + moved every tick is what bauplan §5.2 forbids
    // ("FREEZE_ENTITY_POSITION + jedes Tick setzen", MOD trainer.hpp:2028-2033 Haenger nach 3 s). f_noclip.cpp itself
    // does not look at the free camera.
    if (f.on && g_cam.on && NoclipActive()) {
        f.on = false;
        g_c.Add("freecam_off_noclip");
        log::Line("freecam OFF: NoClip took the entity");
    }
    if (!f.on) {
        if (!g_cam.on) return;
        N::RENDER_SCRIPT_CAMS(false, false, 0, true, false, 0);
        if (Valid(g_cam.frozen)) N::FREEZE_ENTITY_POSITION(g_cam.frozen, false);
        g_camDestroy.push_back(g_cam.cam);  // a camera belongs to the script that made it
        g_cam = Freecam{};
        g_c.Add("freecam_off");
        log::Line("freecam OFF");
        return;
    }
    if (!Valid(c.ped)) return;
    if (!g_cam.on) {
        if (NoclipActive()) {  // [eigene Loesung] two systems holding the same entity
            f.on = false;
            g_c.Add("freecam_refused_noclip");
            return;
        }
        // CREATE_CAMERA registers with the running script: after a script that owns nothing it faulted (MOD :813-815).
        if (!OwnerOk()) {
            if (++g_cam.waits > 600) {  // [eigene Loesung] MOD waits without limit; we give up like StepOwnerWork (MOD :1166)
                f.on = false;
                g_cam.waits = 0;
                log::Line("freecam gave up: no owner tick in 600 ticks");
            }
            return;
        }
        g_cam.cam = N::CREATE_CAMERA(kScripted, true);
        if (!g_cam.cam) {
            log::Line("freecam: no camera was created");
            f.on = false;
            return;
        }
        g_cam.on = true;
        g_cam.waits = 0;
        g_cam.pos = N::GET_GAMEPLAY_CAM_COORD();
        g_cam.rot = N::GET_GAMEPLAY_CAM_ROT(2);
        const float fov = N::GET_GAMEPLAY_CAM_FOV();
        if (Feature* ff = FindFeature("misc.freecamfov")) ff->f = std::clamp(fov, ff->fmin, ff->fmax);
        g_cam.frozen = c.Target();
        N::FREEZE_ENTITY_POSITION(g_cam.frozen, true);
        N::SET_CAM_ACTIVE(g_cam.cam, true);
        N::RENDER_SCRIPT_CAMS(true, false, 0, true, false, 0);
        g_c.Add("freecam_on");
        log::Line("freecam ON cam=%d", static_cast<int>(g_cam.cam));
    } else {  // the frame that creates the camera only places it (MOD :826)
        const float dt = std::min(c.dt, 0.1f);
        g_cam.rot.z -= N::GET_CONTROL_NORMAL(0, kLookLR) * 90.0f * dt;
        g_cam.rot.x = std::clamp(g_cam.rot.x - N::GET_CONTROL_NORMAL(0, kLookUD) * 90.0f * dt, -89.0f, 89.0f);
        const float yaw = g_cam.rot.z * kDegToRad, pitch = g_cam.rot.x * kDegToRad;
        const Vec3 fwd = V3(-std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), std::sin(pitch));
        const Vec3 right = V3(std::cos(yaw), std::sin(yaw), 0.0f);
        const Feature* sp = FindFeature("misc.freecamspeed");
        const float step = (sp ? sp->f : 10.0f) * dt;
        const float fw = -N::GET_CONTROL_NORMAL(0, kMoveUD) * step, rt = N::GET_CONTROL_NORMAL(0, kMoveLR) * step;
        g_cam.pos = V3(g_cam.pos.x + fwd.x * fw + right.x * rt, g_cam.pos.y + fwd.y * fw + right.y * rt, g_cam.pos.z + fwd.z * fw);
    }
    const Feature* fov = FindFeature("misc.freecamfov");
    N::SET_CAM_COORD(g_cam.cam, g_cam.pos, false);
    N::SET_CAM_ROT(g_cam.cam, g_cam.rot, 2, false);
    N::SET_CAM_FOV(g_cam.cam, fov ? fov->f : 50.0f);
}

}  // namespace

void MiscInit() {
    // ---- World: clear area, densities ----------------------------------------------------------------------
    {   // Radius for clear area. Quelle: MOD :2192 (world.radius 5..300, default 30)
        Feature f = Make("misc.radius", "Radius (m)", Category::World, Kind::Float, Status::B, "MOD trainer.hpp:2192; CH docs/TRAINER.md:183", {});
        f.f = 30.0f;
        f.fmin = 5.0f;
        f.fmax = 300.0f;
        f.fstep = 5.0f;
        f.run = [](TickCtx&, Feature&) { return true; };
        Add(std::move(f));
    }
    {   // Gebiet raeumen. Quelle: MOD :2193-2197 (mask 0x0B5C0583 "the mask shipped scripts pass most often (44 of 150 literal call sites)"
        // and 0 clears nothing); CH TRAINER.md:183 (peds 144 -> 104 within the radius), design.md §5.1 double press.
        Feature f = Make("misc.cleararea", "Gebiet raeumen (2x druecken)", Category::World, Kind::Action, Status::B,
                         "CH docs/TRAINER.md:183; MOD trainer.hpp:2193-2197", {"CLEAR_AREA", "GET_ENTITY_COORDS"});
        f.confirm = true;  // design.md §5.1 double press, done by the menu (Review E 08.12. replaced D1's own readback way)
        f.desc = "Raeumt Personen und Fahrzeuge im Radius (Radius-Zeile darueber). Zweimal druecken.";
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            const Feature* r = FindFeature("misc.radius");
            const float radius = r ? r->f : 30.0f;
            g_clearWatch = Watch{true, c.nowMs + 1500, CountNear(c, SHVI_ENTITY_PED, radius), CountNear(c, SHVI_ENTITY_VEHICLE, radius), radius};
            N::CLEAR_AREA(N::GET_ENTITY_COORDS(c.ped, true), radius, 0x0B5C0583);
            g_c.Add("cleararea_calls");
            char b[64];
            std::snprintf(b, sizeof(b), "vorher peds=%d fz=%d (r=%.0f)", g_clearWatch.peds, g_clearWatch.vehs, static_cast<double>(radius));
            self.readback = b;
            return true;
        };
        Add(std::move(f));
    }
    {   // Verkehrsdichte. Quelle: MOD :2165-2174; CH TRAINER.md:183 (density 0 for 20 s: 431 -> 344 vehicles)
        Feature f = Make("misc.traffic", "Verkehrsdichte", Category::World, Kind::Float, Status::B, "CH docs/TRAINER.md:183; MOD trainer.hpp:2165",
                         {});
        f.f = 1.0f;
        f.fmin = 0.0f;
        f.fmax = 3.0f;
        f.fstep = 0.1f;
        f.run = [](TickCtx&, Feature&) { return true; };
        Add(std::move(f));
        Feature g = Make("misc.holdtraffic", "Verkehrsdichte anwenden", Category::World, Kind::Toggle, Status::B,
                         "CH docs/TRAINER.md:183; MOD trainer.hpp:2166-2174 (Hold::Frame)",
                         {"SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", "SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME",
                          "SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME"});
        g.tickWhileOn = true;
        g.run = [](TickCtx&, Feature&) { return true; };
        g.tick = [](TickCtx&, Feature&) {
            const Feature* d = FindFeature("misc.traffic");
            const float v = d ? d->f : 1.0f;
            N::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(v);
            N::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(v);
            N::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(v);
        };
        Add(std::move(g));
    }
    {   // Fussgaengerdichte. Quelle: MOD :2175-2183; CH TRAINER.md:183 (144 -> 95 peds at 0)
        Feature f = Make("misc.peds", "Fussgaengerdichte", Category::World, Kind::Float, Status::B, "CH docs/TRAINER.md:183; MOD trainer.hpp:2175", {});
        f.f = 1.0f;
        f.fmin = 0.0f;
        f.fmax = 3.0f;
        f.fstep = 0.1f;
        f.run = [](TickCtx&, Feature&) { return true; };
        Add(std::move(f));
        Feature g = Make("misc.holdpeds", "Fussgaengerdichte anwenden", Category::World, Kind::Toggle, Status::B,
                         "CH docs/TRAINER.md:183; MOD trainer.hpp:2176-2183 (Hold::Frame)",
                         {"SET_PED_DENSITY_MULTIPLIER_THIS_FRAME", "SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME"});
        g.tickWhileOn = true;
        g.run = [](TickCtx&, Feature&) { return true; };
        g.tick = [](TickCtx&, Feature&) {
            const Feature* d = FindFeature("misc.peds");
            const float v = d ? d->f : 1.0f;
            N::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(v);
            N::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(v);
        };
        Add(std::move(g));
    }

    // ---- Misc: colour filter -----------------------------------------------------------------------------------
    {   // Farbfilter. Quelle: MOD :2262-2263 (the 2nd argument "is taken for a blend time"), :844-858; CH TRAINER.md:184 (screenshot)
        Feature f = Make("misc.filter", "Farbfilter", Category::Misc, Kind::Choice, Status::B, "CH docs/TRAINER.md:184; MOD trainer.hpp:844-858, :2262-2263",
                         {"SET_TRANSITION_TIMECYCLE_MODIFIER", "SET_TIMECYCLE_MODIFIER_STRENGTH", "CLEAR_TIMECYCLE_MODIFIER"});
        for (const ColourFilter& cf : kFilters) f.options.emplace_back(cf.label);
        f.i = 0;
        f.imin = 0;
        f.imax = kFilterCount - 1;
        f.run = [](TickCtx&, Feature&) {
            ApplyFilter();
            return true;
        };
        Add(std::move(f));
    }
    {   // Staerke. Quelle: MOD :2277-2278
        Feature f = Make("misc.tcstrength", "Farbfilter-Staerke", Category::Misc, Kind::Float, Status::B, "CH docs/TRAINER.md:184; MOD trainer.hpp:2277-2278",
                         {"SET_TIMECYCLE_MODIFIER_STRENGTH"});
        f.f = 1.0f;
        f.fmin = 0.0f;
        f.fmax = 2.0f;
        f.fstep = 0.1f;
        f.run = [](TickCtx&, Feature& self) {
            N::SET_TIMECYCLE_MODIFIER_STRENGTH(self.f);
            return true;
        };
        Add(std::move(f));
    }
    {   // Farbfilter halten. Quelle: MOD :2264-2265 (Hold::Interval: "the game's own effects replace the modifier")
        Feature f = Make("misc.filterhold", "Farbfilter halten", Category::Misc, Kind::Toggle, Status::E,
                         "MOD trainer.hpp:2264-2265 (.guess = true in MOD); CH docs/TRAINER.md:184",
                         {"SET_TRANSITION_TIMECYCLE_MODIFIER", "SET_TIMECYCLE_MODIFIER_STRENGTH", "CLEAR_TIMECYCLE_MODIFIER"});
        f.tickWhileOn = true;
        f.run = [](TickCtx&, Feature& self) {
            if (self.on) ApplyFilter();
            return true;
        };
        f.tick = [](TickCtx& c, Feature&) {
            if (c.nowMs - g_filterGate < kIntervalMs) return;
            g_filterGate = c.nowMs;
            ApplyFilter();
        };
        Add(std::move(f));
    }
    {   // Effekte loeschen. Quelle: MOD :2273-2276
        Feature f = Make("misc.clearfx", "Bildeffekte loeschen", Category::Misc, Kind::Action, Status::E, "MOD trainer.hpp:2273-2276",
                         {"ANIMPOSTFX_STOP_ALL", "CLEAR_TIMECYCLE_MODIFIER"});
        f.run = [](TickCtx&, Feature&) {
            N::ANIMPOSTFX_STOP_ALL();
            N::CLEAR_TIMECYCLE_MODIFIER();
            return true;
        };
        Add(std::move(f));
    }

    // ---- Misc: free camera (owner tick) -----------------------------------------------------------------------------
    {
        Feature f = Make("misc.freecam", "Freie Kamera (Sticks)", Category::Misc, Kind::Toggle, Status::B,
                         "CH docs/TRAINER.md:149,184 (Owner-Tick); MOD trainer.hpp:802-840, :2266-2270",
                         {"CREATE_CAMERA", "DESTROY_CAM", "SET_CAM_ACTIVE", "SET_CAM_COORD", "SET_CAM_ROT", "SET_CAM_FOV", "RENDER_SCRIPT_CAMS",
                          "GET_GAMEPLAY_CAM_COORD", "GET_GAMEPLAY_CAM_ROT", "GET_GAMEPLAY_CAM_FOV", "GET_CONTROL_NORMAL", "FREEZE_ENTITY_POSITION"});
        f.needsCoreK1 = true;  // script_owner_tick = ABI 1.10 (bauplan §2)
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            StepFreecam(c, self);
            return true;
        };
        f.tick = [](TickCtx& c, Feature& self) { StepFreecam(c, self); };
        Add(std::move(f));
        Feature s = Make("misc.freecamspeed", "Freie Kamera: Tempo (m/s)", Category::Misc, Kind::Float, Status::B, "MOD trainer.hpp:2271", {});
        s.f = 10.0f;
        s.fmin = 1.0f;
        s.fmax = 200.0f;
        s.fstep = 5.0f;
        s.run = [](TickCtx&, Feature&) { return true; };
        Add(std::move(s));
        Feature v = Make("misc.freecamfov", "Freie Kamera: Blickfeld", Category::Misc, Kind::Float, Status::B,
                         "CH docs/TRAINER.md:184 (field of view changes); MOD trainer.hpp:2272", {});
        v.f = 50.0f;
        v.fmin = 10.0f;
        v.fmax = 130.0f;
        v.fstep = 5.0f;
        v.run = [](TickCtx&, Feature&) { return true; };
        Add(std::move(v));
    }

    // ---- Misc: logs ---------------------------------------------------------------------------------------------------
    {   // Position loggen. Quelle: MOD :2280-2285; CH TRAINER.md:120 (status line with real position)
        Feature f = Make("misc.logpos", "Position loggen", Category::Misc, Kind::Action, Status::B, "CH docs/TRAINER.md:120; MOD trainer.hpp:2280-2285",
                         {"GET_ENTITY_COORDS", "GET_ENTITY_HEADING"});
        f.run = [](TickCtx& c, Feature& self) {
            if (!NeedPed(c, self)) return false;
            const Vec3 p = N::GET_ENTITY_COORDS(c.Target(), true);
            char b[96];
            std::snprintf(b, sizeof(b), "%.3f, %.3f, %.3f heading %.1f deg", static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z),
                          static_cast<double>(N::GET_ENTITY_HEADING(c.Target()) * 57.29578f));  // headings are radians (MOD :112-113)
            self.readback = b;
            log::Line("position %s", b);
            return true;
        };
        Add(std::move(f));
    }
    {   // Entity-Zaehler. Quelle: MOD :2472-2478; CH TRAINER.md:120 area ("Entity counts (world_get_all) 30 peds, 146 vehicles, 4,290 objects")
        Feature f = Make("misc.counts", "Entities zaehlen (Log)", Category::Misc, Kind::Action, Status::B, "CH docs/TRAINER.md:119-120; MOD trainer.hpp:2472-2478", {});
        f.run = [](TickCtx&, Feature& self) {
            char b[96];
            std::snprintf(b, sizeof(b), "peds=%d vehicles=%d objects=%d", shvi::world_get_all(SHVI_ENTITY_PED, nullptr, 0),
                          shvi::world_get_all(SHVI_ENTITY_VEHICLE, nullptr, 0), shvi::world_get_all(SHVI_ENTITY_OBJECT, nullptr, 0));
            self.readback = b;
            log::Line("counts %s", b);
            return true;
        };
        Add(std::move(f));
    }
}

void MiscTick(TickCtx& c) {
    // Destroy cameras of a finished free camera once a tick may own entities (MOD :809, StepOwnerWork :1162-1175).
    if (!g_camDestroy.empty() && OwnerOk()) {
        for (std::int32_t cam : g_camDestroy) N::DESTROY_CAM(cam, false);
        g_camDestroy.clear();
    }
    if (!Valid(c.ped)) return;
    if (g_clearWatch.active && c.nowMs >= g_clearWatch.atMs) {
        g_clearWatch.active = false;
        log::Line("cleararea r=%.0f peds %d -> %d vehicles %d -> %d", static_cast<double>(g_clearWatch.radius), g_clearWatch.peds,
                  CountNear(c, SHVI_ENTITY_PED, g_clearWatch.radius), g_clearWatch.vehs, CountNear(c, SHVI_ENTITY_VEHICLE, g_clearWatch.radius));
    }
}

}  // namespace ut
