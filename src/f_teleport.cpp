// Ultimate Trainer - teleport (owner: Paket C). GPL-3.0-or-later, see LICENSE.
//
// bauplan §5.4. Two ways to get somewhere, both from the sources:
//   engine  START_PLAYER_TELEPORT(GET_PLAYER_INDEX(), p, GET_ENTITY_HEADING(ped), 1,1,1,0,0,1)
//           Quelle: MOD samples/trainer/trainer.hpp:2020-2024 (checked 2026-12-06: on the ground; with all six
//           false the player fell under the map), NIT vendor/shvi/samples/trainer/trainer.hpp:667-679 (every
//           player/vehicle teleport goes this way after two direct moves were followed by an access violation,
//           NIT README.md:166-173). The engine loads the area itself and fades the screen.
//   direct  MoveTo (move_core.cpp) = SET_ENTITY_COORDS with the first flag true.
//           Quelle: MOD trainer.hpp:654-661; small steps MOD :1985-1996 (no fade, NIT :680-684).
// Waypoint always uses the engine teleport. Steps (forward/up/down) always use MoveTo. Coordinates, slots and
// "back" use the way chosen in tp.method (default engine, bauplan §5.4; direct = MOD :2004-2015).
// Every action is refused within 500 ms of the last one (NIT :672-677; MOD docs/TRAINER.md:161 proved two
// teleports a second).
//
// Log (bauplan §7): "ut: tp streamed|direct|step what=... to=x,y,z dist_m=...", "ut: tp result ..." 3 s after an
// engine teleport, and once per second "ut: tp streamed= direct= steps= refused_busy= refused_noclip= refused_tp_active=
// refused_frozen= no_waypoint=".
// Review 08.12.: M4 no teleport while IS_PLAYER_TELEPORT_ACTIVE (CH samples/trainer/trainer.hpp:4543-4556);
// M2 no direct move of an entity the free camera holds frozen, a held car is released first; M5 "direct" is experimental.
#include "f_teleport.h"

#include "f_noclip.h"
#include "features.h"
#include "log.h"
#include "modules.h"
#include "move_core.h"
#include "settings.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

constexpr int kSlots = 9;                 // design.md §4 "Speicherplaetze (9)"
constexpr std::uint32_t kLockMs = 500;    // Quelle: NIT vendor/shvi/samples/trainer/trainer.hpp:673
constexpr std::uint32_t kResultMs = 3000; // when the "tp result" line is written

log::Counters g_c("tp");
std::uint32_t g_lastMs = 0;
bool g_haveLast = false;

struct Place {
    bool used = false;
    Vec3 pos{};
    float heading = 0;  // radians (MOD trainer.hpp:113)
};
Place g_back;

// One engine teleport is watched until kResultMs: where did the player end up?
struct Result {
    bool used = false;
    Vec3 to{};
    std::uint32_t startMs = 0;
};
Result g_result;

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
float Dist(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Quelle: NIT vendor/shvi/samples/trainer/trainer.hpp:672-677 (500 ms gap against stacked presses)
bool Busy(TickCtx& c, Feature& self) {
    if (g_haveLast && c.nowMs - g_lastMs < kLockMs) {
        g_c.Add("refused_busy");
        self.readback = "zu schnell (500 ms Sperre)";
        return true;
    }
    return false;
}
void Stamp(TickCtx& c) {
    g_lastMs = c.nowMs;
    g_haveLast = true;
}

// Review 08.12. M4. Quelle: CH samples/trainer/trainer.hpp:4543-4546 (asks IS_PLAYER_TELEPORT_ACTIVE, guarded by
// exists_). While the engine teleport runs (fade, loading: seconds) a second START_PLAYER_TELEPORT or a MoveTo into
// it is in no source, so it is refused. Counter: refused_tp_active.
bool TpActive(Feature& self) {
    if (!TeleportEngineActive()) return false;
    g_c.Add("refused_tp_active");
    self.readback = "Teleport laeuft noch";
    return true;
}

bool UseEngine() { return settings::GetInt("tp.method", 0) == 0; }

void Readback(Feature& self, const char* how, const Vec3& p, float dist) {
    char b[96];
    std::snprintf(b, sizeof(b), "%s:%.1f,%.1f,%.1f:dist_m=%.0f", how, p.x, p.y, p.z, static_cast<double>(dist));
    self.readback = b;
}

// Engine teleport of the player (with the vehicle he uses). Quelle: MOD trainer.hpp:2020-2023, NIT :671-678
bool Streamed(TickCtx& c, Feature& self, const Vec3& p, const char* what) {
    if (!Valid(c.ped) || !Finite(p)) return false;
    // [eigene Loesung] not while NoClip holds the entity (collision and gravity are off there; what the engine
    // teleport does with such an entity is not in any source). Counter: refused_noclip.
    if (NoclipActive()) {
        g_c.Add("refused_noclip");
        self.readback = "NoClip erst ausschalten";
        return false;
    }
    if (TpActive(self)) return false;
    if (Busy(c, self)) return false;
    const Vec3 me = N::GET_ENTITY_COORDS(c.Target(), true);
    TeleportRememberBack(me, N::GET_ENTITY_HEADING(c.Target()));
    Stamp(c);
    N::START_PLAYER_TELEPORT(N::GET_PLAYER_INDEX(), p, N::GET_ENTITY_HEADING(c.ped), true, true, true, false, false, true);
    g_c.Add("streamed");
    g_result = Result{true, p, c.nowMs};
    const float d = Dist(me, p);
    log::Line("tp streamed what=%s to=%.1f,%.1f,%.1f from=%.1f,%.1f,%.1f dist_m=%.0f veh=%d", what, p.x, p.y, p.z, me.x, me.y,
              me.z, static_cast<double>(d), c.inVehicle ? 1 : 0);
    Readback(self, "streamed", p, d);
    return true;
}

// Direct move of the player or his vehicle. Quelle: MOD trainer.hpp:654-661 (through MoveTo), heading :2007-2008
bool Direct(TickCtx& c, Feature& self, const Vec3& p, const float* heading, const char* what, bool step) {
    if (!Valid(c.ped) || !Finite(p)) return false;
    if (TpActive(self)) return false;
    const Ref t = c.Target();
    // Review 08.12. M2 [eigene Loesung]: never move a frozen entity (MOD trainer.hpp:2028-2033). The free camera
    // holds c.Target() frozen while it is on (f_misc.cpp:192-193) -> refuse, as f_misc.cpp:166 does the other way round.
    if (const char* holder = MoveFrozenBy(c, t)) {
        g_c.Add("refused_frozen");
        self.readback = "Freie Kamera erst ausschalten";
        log::Line("tp refused what=%s reason=frozen holder=%s", what, holder);
        return false;
    }
    if (Busy(c, self)) return false;
    // A car the spawn job holds (f_spawn.cpp:322) has no state we can ask: lift the freeze first, in a controlled
    // way like f_misc.cpp:157 (move_core.cpp MoveUnfreeze, counter "unfreeze" in "ut: move").
    if (c.inVehicle) MoveUnfreeze(t);
    const Vec3 me = N::GET_ENTITY_COORDS(t, true);
    if (!step) TeleportRememberBack(me, N::GET_ENTITY_HEADING(t));
    Stamp(c);
    g_result.used = false;  // a newer move: the "tp result" of an older engine teleport would be wrong now
    MoveTo(t, p, MoveBy::Teleport);
    if (heading) N::SET_ENTITY_HEADING(t, *heading);
    g_c.Add(step ? "steps" : "direct");
    const float d = Dist(me, p);
    if (!step)
        log::Line("tp direct what=%s to=%.1f,%.1f,%.1f from=%.1f,%.1f,%.1f dist_m=%.0f veh=%d", what, p.x, p.y, p.z, me.x, me.y,
                  me.z, static_cast<double>(d), c.inVehicle ? 1 : 0);
    Readback(self, step ? "step" : "direct", p, d);
    return true;
}

// Coordinates, slots, back: the way chosen in tp.method.
bool Far(TickCtx& c, Feature& self, const Place& pl, const char* what) {
    if (UseEngine()) return Streamed(c, self, pl.pos, what);
    return Direct(c, self, pl.pos, &pl.heading, what, false);
}

// ------------------------------------------------------------------ slots in ultimate_settings.txt
// "tp.slotN x,y,z,heading" (empty = not used). Kept on disk through
// settings.h (Paket A) so Kevin's places survive a restart. Idea of slots: MOD trainer.hpp:1997-2009.
std::string SlotKey(int n) { return "tp.slot" + std::to_string(n); }
Place LoadSlot(int n) {
    Place p;
    const std::string v = settings::GetStr(SlotKey(n).c_str(), "");
    float x = 0, y = 0, z = 0, h = 0;
    if (std::sscanf(v.c_str(), "%f,%f,%f,%f", &x, &y, &z, &h) == 4) {
        p.pos = Vec3{x, y, z, 0.0f};
        p.heading = h;
        p.used = Finite(p.pos) && std::isfinite(h);
    }
    return p;
}
void SaveSlot(int n, const Place& p) {
    char b[96];
    std::snprintf(b, sizeof(b), "%.2f,%.2f,%.2f,%.4f", static_cast<double>(p.pos.x), static_cast<double>(p.pos.y),
                  static_cast<double>(p.pos.z), static_cast<double>(p.heading));
    settings::SetStr(SlotKey(n).c_str(), b);
}

Feature Base(const char* id, const char* label, Kind kind, const char* beleg) {
    Feature f;
    f.id = id;
    f.label = label;
    f.cat = Category::TeleportNoclip;
    f.status = Status::B;  // bauplan §6: teleports confirmed in game, Chiev docs/TRAINER.md:124, 181
    f.kind = kind;
    f.beleg = beleg;
    return f;
}
float FloatOf(const char* id, float def) {
    const Feature* f = FindFeature(id);
    return f ? f->f : def;
}
int IntOf(const char* id, int def) {
    const Feature* f = FindFeature(id);
    return f ? f->i : def;
}

}  // namespace

bool TeleportEngineActive() {
    return shvi::native_exists("IS_PLAYER_TELEPORT_ACTIVE") && N::IS_PLAYER_TELEPORT_ACTIVE();
}

void TeleportRememberBack(const Vec3& pos, float heading) {
    if (!Finite(pos)) return;
    g_back.used = true;
    g_back.pos = pos;
    g_back.heading = std::isfinite(heading) ? heading : 0.0f;
}

void TeleportInit() {
    for (int n = 1; n <= kSlots; ++n)
        settings::Define(SlotKey(n).c_str(), "", n == 1 ? "Speicherplaetze: x,y,z,richtung (leer = frei)" : nullptr);

    // --- waypoint. Quelle: MOD trainer.hpp:1975-1982 (waypoint natives, z fallback), NIT :667-679 (engine teleport)
    {
        Feature f = Base("tp.waypoint", "Zum Wegpunkt", Kind::Action,
                         "MOD trainer.hpp:1975-1982, :2020-2024; NIT trainer.hpp:667-679; CH docs/TRAINER.md:181");
        f.needs = {"IS_WAYPOINT_ACTIVE", "_GET_WAYPOINT_COORDS", "START_PLAYER_TELEPORT", "GET_PLAYER_INDEX", "GET_ENTITY_HEADING",
                   "GET_ENTITY_COORDS"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!N::IS_WAYPOINT_ACTIVE()) {
                g_c.Add("no_waypoint");
                self.readback = "kein Wegpunkt gesetzt";
                return false;
            }
            const Vec3 w = N::_GET_WAYPOINT_COORDS();
            const Vec3 me = N::GET_ENTITY_COORDS(c.Target(), true);
            return Streamed(c, self, V3(w.x, w.y, w.z != 0.0f ? w.z : me.z), "waypoint");  // z rule: MOD :1980
        };
        RegisterFeature(std::move(f));
    }
    // --- back to the last place (design.md §5.1; idea KE FEATURES.md:33)
    {
        Feature f = Base("tp.back", "Zurück zum letzten Ort", Kind::Action, "design.md 5.1; Weg wie tp.go");
        f.needs = {"START_PLAYER_TELEPORT", "GET_PLAYER_INDEX", "GET_ENTITY_HEADING", "GET_ENTITY_COORDS", "SET_ENTITY_COORDS",
                   "SET_ENTITY_HEADING"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!g_back.used) {
                self.readback = "noch kein Ort gemerkt";
                return false;
            }
            const Place target = g_back;  // Far() overwrites g_back with the place we leave
            return Far(c, self, target, "back");
        };
        RegisterFeature(std::move(f));
    }
    // --- way for coordinates / slots / back
    {
        Feature f = Base("tp.method", "Teleport-Art", Kind::Choice, "engine: MOD :2020-2024, NIT :667-679; direkt: MOD :654-661, :2004-2015");
        // Review 08.12. M5: "direct" over a long distance is documented both ways (CH docs/TRAINER.md:161: 90 teleports
        // without a fault; NIT README.md:166-170: two direct moves, then an access violation) -> experimental.
        f.status = Status::E;
        f.desc = "Engine = Standard. Direkt ist experimentell: bei Nitrous folgte auf zwei direkte Spruenge ein Absturz (NIT README.md:166-170).";
        f.options = {"Engine (lädt Umgebung, blendet ab)", "Direkt (experimentell, ohne Abblenden)"};
        f.imin = 0;
        f.imax = 1;
        f.i = 0;
        f.settingKey = "tp.method";
        f.run = [](TickCtx&, Feature& self) {
            self.readback = self.i == 0 ? "engine" : "direct";
            return true;
        };
        RegisterFeature(std::move(f));
    }
    // --- small steps, always direct. Quelle: MOD trainer.hpp:1985-1996
    {
        Feature f = Base("tp.step", "Schrittweite (m)", Kind::Float, "MOD trainer.hpp:1985 (dort 1-500; hier 1-50 fuer kleine Schritte, bauplan 5.4)");
        f.f = 5.0f;
        f.fmin = 1.0f;
        f.fmax = 50.0f;
        f.fstep = 1.0f;
        f.settingKey = "tp.step";
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.forward", "Schritt vor", Kind::Action, "MOD trainer.hpp:1986-1990; CH docs/TRAINER.md:124, 181");
        f.needs = {"GET_ENTITY_FORWARD_VECTOR", "GET_ENTITY_COORDS", "SET_ENTITY_COORDS"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!Valid(c.ped)) return false;
            const float d = FloatOf("tp.step", 5.0f);
            const Vec3 p = N::GET_ENTITY_COORDS(c.Target(), true), fw = N::GET_ENTITY_FORWARD_VECTOR(c.Target());
            return Direct(c, self, V3(p.x + fw.x * d, p.y + fw.y * d, p.z + fw.z * d), nullptr, "forward", true);
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.up", "Schritt hoch", Kind::Action, "MOD trainer.hpp:1991-1993");
        f.needs = {"GET_ENTITY_COORDS", "SET_ENTITY_COORDS"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!Valid(c.ped)) return false;
            const Vec3 p = N::GET_ENTITY_COORDS(c.Target(), true);
            return Direct(c, self, V3(p.x, p.y, p.z + FloatOf("tp.step", 5.0f)), nullptr, "up", true);
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.down", "Schritt runter", Kind::Action, "MOD trainer.hpp:1994-1996");
        f.needs = {"GET_ENTITY_COORDS", "SET_ENTITY_COORDS"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!Valid(c.ped)) return false;
            const Vec3 p = N::GET_ENTITY_COORDS(c.Target(), true);
            return Direct(c, self, V3(p.x, p.y, p.z - FloatOf("tp.step", 5.0f)), nullptr, "down", true);
        };
        RegisterFeature(std::move(f));
    }
    // --- slots. Quelle: MOD trainer.hpp:1997-2009
    {
        Feature f = Base("tp.slot", "Speicherplatz", Kind::Int, "MOD trainer.hpp:1997; design.md 4 (9 Plaetze)");
        f.i = 1;
        f.imin = 1;
        f.imax = kSlots;
        f.istep = 1;
        f.settingKey = "tp.slot";
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.save", "Ort speichern", Kind::Action, "MOD trainer.hpp:1998-2003");
        f.needs = {"GET_ENTITY_COORDS", "GET_ENTITY_HEADING"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!Valid(c.ped)) return false;
            Place p;
            p.used = true;
            p.pos = N::GET_ENTITY_COORDS(c.Target(), true);
            p.heading = N::GET_ENTITY_HEADING(c.Target());
            if (!Finite(p.pos)) return false;
            const int n = IntOf("tp.slot", 1);
            SaveSlot(n, p);
            char b[96];
            std::snprintf(b, sizeof(b), "slot%d:%.1f,%.1f,%.1f", n, p.pos.x, p.pos.y, p.pos.z);
            self.readback = b;
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.load", "Zum Speicherplatz", Kind::Action, "MOD trainer.hpp:2004-2009; Weg: tp.method (bauplan 5.4)");
        f.needs = {"START_PLAYER_TELEPORT", "GET_PLAYER_INDEX", "GET_ENTITY_HEADING", "GET_ENTITY_COORDS", "SET_ENTITY_COORDS",
                   "SET_ENTITY_HEADING"};
        f.run = [](TickCtx& c, Feature& self) {
            const Place p = LoadSlot(IntOf("tp.slot", 1));
            if (!p.used) {
                self.readback = "Speicherplatz leer";
                return false;
            }
            return Far(c, self, p, "slot");
        };
        RegisterFeature(std::move(f));
    }
    // --- coordinates. Quelle: MOD trainer.hpp:2010-2019 (ranges and steps as there)
    {
        Feature f = Base("tp.x", "X", Kind::Float, "MOD trainer.hpp:2010");
        f.f = 0.0f; f.fmin = -20000.0f; f.fmax = 20000.0f; f.fstep = 10.0f;
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.y", "Y", Kind::Float, "MOD trainer.hpp:2011");
        f.f = 0.0f; f.fmin = -20000.0f; f.fmax = 20000.0f; f.fstep = 10.0f;
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.z", "Z", Kind::Float, "MOD trainer.hpp:2012");
        f.f = 50.0f; f.fmin = -500.0f; f.fmax = 5000.0f; f.fstep = 5.0f;
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.go", "Zu X Y Z", Kind::Action, "MOD trainer.hpp:2013-2015, :2020-2024; Weg: tp.method (bauplan 5.4)");
        f.needs = {"START_PLAYER_TELEPORT", "GET_PLAYER_INDEX", "GET_ENTITY_HEADING", "GET_ENTITY_COORDS", "SET_ENTITY_COORDS",
                   "SET_ENTITY_HEADING"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!Valid(c.ped)) return false;
            Place p;
            p.used = true;
            p.pos = V3(FloatOf("tp.x", 0.0f), FloatOf("tp.y", 0.0f), FloatOf("tp.z", 50.0f));
            p.heading = N::GET_ENTITY_HEADING(c.Target());  // keep the heading
            return Far(c, self, p, "coords");
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("tp.fill", "Aktuellen Ort in X Y Z eintragen", Kind::Action, "MOD trainer.hpp:2016-2019");
        f.needs = {"GET_ENTITY_COORDS"};
        f.run = [](TickCtx& c, Feature& self) {
            if (!Valid(c.ped)) return false;
            const Vec3 p = N::GET_ENTITY_COORDS(c.Target(), true);
            if (!Finite(p)) return false;
            if (Feature* x = FindFeature("tp.x")) x->f = p.x;
            if (Feature* y = FindFeature("tp.y")) y->f = p.y;
            if (Feature* z = FindFeature("tp.z")) z->f = p.z;
            char b[96];
            std::snprintf(b, sizeof(b), "%.1f,%.1f,%.1f", p.x, p.y, p.z);
            self.readback = b;
            return true;
        };
        RegisterFeature(std::move(f));
    }
}

void TeleportTick(TickCtx& c) {
    MoveCoreTick(c);  // did the last single MoveTo arrive? (move_core.cpp)
    if (!g_result.used || !Valid(c.ped)) return;
    if (c.nowMs - g_result.startMs < kResultMs) return;
    // [eigene Loesung] proof line for Testplan §8-5: where is the player 3 s after the engine teleport?
    // Baustein: GET_ENTITY_COORDS (MOD trainer.hpp:1979).
    const Vec3 at = N::GET_ENTITY_COORDS(c.Target(), true);
    const float dx = at.x - g_result.to.x, dy = at.y - g_result.to.y;
    log::Line("tp result after_ms=%u want=%.1f,%.1f,%.1f at=%.1f,%.1f,%.1f err_xy_m=%.1f dz_m=%.1f", c.nowMs - g_result.startMs,
              g_result.to.x, g_result.to.y, g_result.to.z, at.x, at.y, at.z, static_cast<double>(std::sqrt(dx * dx + dy * dy)),
              static_cast<double>(at.z - g_result.to.z));
    g_c.Add(dx * dx + dy * dy < 25.0f ? "arrived" : "not_arrived");
    g_result.used = false;
}

}  // namespace ut
