// Ultimate Trainer - spawn vehicles, people and objects; delete what we spawned; owner-tick queue.
// Owner: Paket D2. GPL-3.0-or-later, see LICENSE.
//
// The way (MOD = modpapi/scripthook-vi bfb9a3e, GPL-3.0; CH = Lechefdev/chiev-vi, GPL-3.0; KE = ACDevkit/Kerosene, MIT):
//   * Creation is async in GTA VI: the game's own script wrappers in module "native" (program 0x48391B87) start it and
//     return a Task. Vehicle: MOD samples/trainer/trainer.hpp:877-913 (12-cell block, core-built wrapper 0xFFFFFF01);
//     ped: :1101-1131 (wrapper 0x18247, SHVI_E_NOT_READY -> retry); object: :1237-1252 (wrapper 0x1BE38).
//     Models are the full 64-bit key (MOD :125-131, CH docs/TRAINER.md:326-332).
//   * The Task must be pinned (ABI 1.7 script_object_pin) or the request dies (MOD :1215-1226, CH TRAINER.md:301-325).
//   * "Completed at once with no entity" = engine gate refused this tick -> retry on a later tick, max 30 (MOD :1132-1141,
//     :1193-1214). Result = entity reference at task +0x28 (MOD :995-1001, :1072; CH trainer.hpp:5056-5059).
//   * A task that is still running is never unpinned (CH samples/trainer/trainer.hpp:5051-5052: it corrupted the heap).
//   * Delete only on an owner tick after SET_ENTITY_AS_MISSION_ENTITY (MOD :1175-1192, :1770-1777; CH TRAINER.md:147;
//     CH trainer.hpp:5136-5153 delete queue, keeps the vehicle the player sits in). DELETE_OBJECT: CH trainer.hpp:1849-1853.
//   * Around it (idea, KE src/vehicles.cpp:335-424, MIT; same flow in CH trainer.hpp:5030-5135): hold the car you sit in
//     still while the new one is made, get in (SET_PED_INTO_VEHICLE seat -1), carry the speed over (> 2 m/s).
//   * Bring the last spawned entity in front: MOD :1951-1955 idea (spawn.charbring), but through our MoveTo(…, Launch)
//     (move.h, fragen.md [11:08] PAKET C -> PAKET D: no own SET_ENTITY_COORDS).
//   * Model lists: spawn_models.inc = MOD trainer_models.inc tables (names from ragetools/vi-data@83e3ab2). The local
//     D:\VIctory-scripthook\shvi\trainer_vehicle_catalog.txt (197 entries) is a subset of these 327 (same name + key).
// Every feature here needs core ABI >= 1.10 (owner tick, task pin, script calls) -> needsCoreK1 (bauplan §2, K1).
#include "f_spawn.h"

#include "f_noclip.h"  // NoclipActive(): Review E 08.12., see SpawnTick
#include "features.h"
#include "log.h"
#include "move.h"

#include <shvi/natives_full.hpp>
#include <shvi/shvi.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;
using ModelKey = std::uint64_t;

struct SpawnModel {
    std::uint32_t hash;  // joaat(name)
    ModelKey key;        // 64-bit model key (what the creation takes)
    const char* name;
    const char* label;   // vehicles: display name; peds: nullptr
    const char* group;   // vehicles: class; peds: name prefix
};
#include "spawn_models.inc"

log::Counters g_ow("owner");
log::Counters g_sp("spawn");

// ------------------------------------------------------------------ owner tick queue (MOD trainer.hpp:1151-1174)
struct OwnerWork {
    const char* what;
    std::function<void(TickCtx&)> work;
};
std::vector<OwnerWork> g_ownerWork;
int g_ownerWaits = 0;
TickCtx* g_ownerCtx = nullptr;

bool IsOwnerTick() {
    // shvi::script_owner_tick answers OK on hosts without the call (shvi.hpp:298-300): ask Caps() too.
    return Caps().ownerTick && shvi::script_owner_tick() == SHVI_OK;
}

// ------------------------------------------------------------------ helpers
bool Same(const Ref& a, const Ref& b) { return a.lo == b.lo && a.hi == b.hi; }  // MOD trainer.hpp:112
Vec3 V(float x, float y, float z) { return Vec3{x, y, z, 0.0f}; }               // MOD trainer.hpp:115
float Dist2(const Vec3& a, const Vec3& b) {                                       // MOD trainer.hpp:118-121
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}
std::uint64_t PackXY(const Vec3& v) { return shvi_f2u(v.x) | (static_cast<std::uint64_t>(shvi_f2u(v.y)) << 32); }  // MOD :123

// 64-bit model key of an entity; the generated wrapper types it as 32 bits (MOD trainer.hpp:125-131).
ModelKey ModelOf(const Ref& r) { return shvi::invoke<std::uint64_t>(shvi::sdk::EngineHash("GET_ENTITY_MODEL"), r.lo, r.hi); }

float FeatF(const char* id, float def) {
    const Feature* f = FindFeature(id);
    return f ? f->f : def;
}
bool FeatOn(const char* id) {
    const Feature* f = FindFeature(id);
    return f && f->on;
}

// Point ahead of the player: MOD trainer.hpp:748-750 (spawn.distance, default 6 m, :1864).
Vec3 Ahead(const TickCtx& c) {
    const Vec3 p = N::GET_ENTITY_COORDS(c.ped, true), fw = N::GET_ENTITY_FORWARD_VECTOR(c.ped);
    const float d = FeatF("spawn.distance", 6.0f);
    return V(p.x + fw.x * d, p.y + fw.y * d, p.z + fw.z * d);
}

// Entities of one kind around the player, nearest first. Quelle: MOD trainer.hpp:635-652 (buffer 512).
std::vector<Ref> Nearby(const TickCtx& c, std::uint32_t kind, float radius, bool skipOwn) {
    std::vector<Ref> buf(512);
    int n = shvi::world_get_all(kind, buf.data(), static_cast<int>(buf.size()));
    if (n < 0) n = 0;
    buf.resize(static_cast<std::size_t>(std::min<int>(n, static_cast<int>(buf.size()))));
    const Vec3 me = N::GET_ENTITY_COORDS(c.ped, true);
    std::vector<std::pair<float, Ref>> out;
    for (const Ref& r : buf) {
        if (!Valid(r) || (skipOwn && (Same(r, c.ped) || Same(r, c.veh)))) continue;
        const float d = Dist2(N::GET_ENTITY_COORDS(r, false), me);
        if (d <= radius * radius) out.emplace_back(d, r);
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Ref> refs;
    for (auto& p : out) refs.push_back(p.second);
    return refs;
}

// ------------------------------------------------------------------ the spawn job (one at a time)
// Script wrappers in module "native" (MOD trainer.hpp:914-922, build 1794606036).
constexpr std::uint32_t kNativeModule = 0x48391B87u, kCreatePedWrapper = 0x18247u, kCreateObjectWrapper = 0x1BE38u,
                        kCreateVehicleWrapper = 0xFFFFFF01u;
enum class What : std::uint8_t { Vehicle, Ped, Object };
const char* WhatName(What w) { return w == What::Vehicle ? "vehicle" : w == What::Ped ? "ped" : "object"; }
std::uint32_t KindOf(What w) {
    return w == What::Vehicle ? SHVI_ENTITY_VEHICLE : w == What::Ped ? SHVI_ENTITY_PED : SHVI_ENTITY_OBJECT;
}

struct Job {
    bool active = false;
    bool watching = false;  // task started and pinned, waiting for the entity
    What what = What::Vehicle;
    ModelKey model = 0;
    std::string name;
    Vec3 pos{};
    std::uint64_t task = 0, pin = 0;
    std::uint32_t startMs = 0, nextTry = 0;
    int tries = 0;  // "refused at once" (MOD Retry.attempts, max 30)
    int waits = 0;  // SHVI_E_NOT_READY ticks (MOD Retry.waits, max 600)
    bool seat = false;
    float speed = 0.0f;
    Ref held{};     // the player's car, held still while the new one is made (KE vehicles.cpp:377-380)
};
Job g_job;

struct Spawned {
    Ref ref;
    What what;
};
std::vector<Spawned> g_spawned;
std::uint32_t g_now = 0;  // nowMs of the current tick (set in SpawnTick / Start)

// Task word 2 bits 16..23 = state (3 running, 5 done) and the result at +0x28 (MOD trainer.hpp:700-703, :995-1001, :1135-1141).
// The task is a script object we do not own: read it fault-guarded (SDK shvi.hpp:188-200 ReadMemory, like MOD guarded::Copy :53-75).
int TaskState(std::uint64_t task) {
    std::uint64_t q[4] = {};
    if (!task || !shvi::sdk::ReadMemory(q, task, sizeof(q))) return -1;
    return static_cast<int>((q[2] >> 16) & 0xFF);
}
Ref TaskResult(std::uint64_t task) {
    Ref r{};
    if (!task || !shvi::sdk::ReadMemory(&r, task + 0x28, sizeof(r))) return Ref{};
    return r;
}

void ReleaseHeld() {  // KE vehicles.cpp:381; CH trainer.hpp:4998-5001 (KeroRelease)
    if (Valid(g_job.held) && N::DOES_ENTITY_EXIST(g_job.held)) N::FREEZE_ENTITY_POSITION(g_job.held, false);
    g_job.held = Ref{};
}

void Unpin(std::uint64_t& pin) {
    if (!pin) return;
    const int rc = shvi::script_object_unpin(pin);
    g_sp.Add(rc == SHVI_OK ? "unpinned" : "unpin_failed");
    pin = 0;
}

void EndJob(const char* how) {
    ReleaseHeld();
    log::Line("spawn %s %s end: %s after %u ms (tries=%d waits=%d)", WhatName(g_job.what), g_job.name.c_str(), how,
              g_now - g_job.startMs, g_job.tries, g_job.waits);
    g_job = Job{};
}

// One creation call. Quelle: MOD trainer.hpp:879-913 (vehicle), :1101-1131 (ped), :1237-1252 (object).
void Attempt(TickCtx& c) {
    const Vec3 p = Ahead(c);
    g_job.pos = p;
    std::uint64_t a[13] = {};
    std::uint32_t argc = 0, wrapper = 0;
    if (g_job.what == What::Vehicle) {
        // The 12-cell block as the game's initializer leaves it: model +0x00, -1 +0x1C, position +0x20, heading +0x30,
        // byte +0x3A = 1, byte +0x45 = 1, -1.0f +0x54 (MOD :877-890); 13th cell = cancellation token 0 (MOD :898-899).
        a[0] = g_job.model;
        a[3] = 0xFFFFFFFFull << 32;
        a[4] = PackXY(p);
        a[5] = shvi_f2u(p.z);
        a[6] = shvi_f2u(N::GET_ENTITY_HEADING(c.ped));
        a[7] = 1ull << 16;
        a[8] = 1ull << 40;
        a[10] = static_cast<std::uint64_t>(shvi_f2u(-1.0f)) << 32;
        argc = 13;
        wrapper = kCreateVehicleWrapper;
    } else if (g_job.what == What::Ped) {
        a[0] = g_job.model;  // MOD :1105-1111
        a[1] = PackXY(p);
        a[2] = shvi_f2u(p.z);
        a[3] = shvi_f2u(N::GET_ENTITY_HEADING(c.ped));
        a[6] = 1;
        a[10] = 1;
        argc = 13;
        wrapper = kCreatePedWrapper;
    } else {
        a[0] = g_job.model;  // MOD :1241-1244
        a[1] = PackXY(p);
        a[2] = shvi_f2u(p.z);
        argc = 10;
        wrapper = kCreateObjectWrapper;
    }
    std::uint64_t task = 0;
    g_sp.Add("calls");
    const int rc = shvi::script_function_call(kNativeModule, wrapper, a, argc, &task, 1);
    if (rc == SHVI_E_NOT_READY && g_job.what == What::Ped) {  // MOD :1114-1125: no thread that may own a ped this tick
        g_sp.Add("not_ready");
        g_job.nextTry = 0;
        if (++g_job.waits > 600) EndJob("no script thread that may own a ped in 600 ticks");
        return;
    }
    if (rc != SHVI_OK || !task) {  // MOD :904-905
        g_sp.Add("call_failed");
        log::Line("spawn %s %s: script call status %d task 0x%llX", WhatName(g_job.what), g_job.name.c_str(), rc,
                  static_cast<unsigned long long>(task));
        EndJob("call failed");
        return;
    }
    if (TaskState(task) == 5 && !Valid(TaskResult(task))) {  // MOD :1132-1141, :1193-1208: refused at once
        g_sp.Add("refused_at_once");
        if (++g_job.tries > 30) { EndJob("still refused after 30 tries"); return; }
        g_job.nextTry = c.nowMs + 100;
        return;
    }
    std::uint64_t pin = 0;
    const int prc = shvi::script_object_pin(task, &pin);  // MOD :1215-1226
    if (prc != SHVI_OK || !pin) {
        g_sp.Add("pin_failed");
        log::Line("spawn %s %s: task 0x%llX could not be pinned (status %d)", WhatName(g_job.what), g_job.name.c_str(),
                  static_cast<unsigned long long>(task), prc);
        if (g_job.what == What::Vehicle) { EndJob("vehicle task not pinned (MOD :909-912)"); return; }
    } else {
        g_sp.Add("pinned");
    }
    g_job.task = task;
    g_job.pin = pin;
    g_job.watching = true;
}

void Finish(TickCtx& c, const Ref& made) {
    Unpin(g_job.pin);  // completed: safe to release (CH trainer.hpp:5058)
    g_spawned.push_back({made, g_job.what});
    g_sp.Add("made");
    const Vec3 at = N::GET_ENTITY_COORDS(made, false);
    std::string how;
    if (g_job.what == What::Vehicle && g_job.seat && Valid(c.ped)) {
        N::SET_PED_INTO_VEHICLE(c.ped, made, -1);  // KE vehicles.cpp:411-414; CH trainer.hpp:5126-5129
        how += " seated";
        if (g_job.speed > 2.0f) {                   // KE vehicles.cpp:423; CH trainer.hpp:5133
            N::SET_VEHICLE_FORWARD_SPEED(made, g_job.speed, false);
            how += " speed";
        }
    }
    log::Line("spawn %s %s made %llX:%llX at %.1f,%.1f,%.1f (%.1f m from the request point)%s", WhatName(g_job.what),
              g_job.name.c_str(), static_cast<unsigned long long>(made.lo), static_cast<unsigned long long>(made.hi),
              static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z),
              static_cast<double>(std::sqrt(Dist2(at, g_job.pos))), how.c_str());
    EndJob("made");
}

void StepJob(TickCtx& c) {
    if (!g_job.active || !Valid(c.ped)) return;
    if (!g_job.watching) {
        if (c.nowMs >= g_job.nextTry) Attempt(c);
        return;
    }
    const Ref made = TaskResult(g_job.task);
    if (Valid(made)) { Finish(c, made); return; }
    if (TaskState(g_job.task) == 5) {  // done without an entity: try again on a later tick (CH trainer.hpp:5060-5073)
        g_sp.Add("done_empty");
        Unpin(g_job.pin);
        g_job.watching = false;
        g_job.task = 0;
        if (++g_job.tries > 30) { EndJob("completed without an entity 30 times"); return; }
        g_job.nextTry = c.nowMs + 100;
        return;
    }
    if (c.nowMs - g_job.startMs >= 90000) {  // MOD :1019, :1095-1098: 90 s
        bool done = false;
        shvi::script_task_is_completed(g_job.task, &done);
        if (done) Unpin(g_job.pin);
        else { g_sp.Add("leaked_pins"); g_job.pin = 0; }  // a running task is never released (CH trainer.hpp:5051-5052)
        g_sp.Add("timeout");
        EndJob("no entity after 90 s");
    }
}

bool Start(TickCtx& c, What what, ModelKey model, const std::string& name, Feature& self) {
    if (!model) { self.readback = "kein Modell"; return false; }
    if (g_job.active) {
        g_sp.Add("busy");
        self.readback = "laeuft noch: " + g_job.name;
        return false;
    }
    g_job = Job{};
    g_job.active = true;
    g_job.what = what;
    g_job.model = model;
    g_job.name = name;
    g_job.startMs = g_now = c.nowMs;
    if (what == What::Vehicle) {
        g_job.seat = FeatOn("spawn.seat");
        g_job.speed = c.inVehicle ? N::GET_ENTITY_SPEED(c.veh) : 0.0f;  // KE vehicles.cpp:355; CH trainer.hpp:5034
        if (g_job.seat && c.inVehicle) {                                // KE vehicles.cpp:377-380; CH trainer.hpp:5035
            g_job.held = c.veh;
            N::FREEZE_ENTITY_POSITION(c.veh, true);
        }
    }
    g_sp.Add("requests");
    char b[64];
    std::snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(model));
    self.readback = name + " " + b;
    Attempt(c);
    return true;
}

std::string ModelName(ModelKey key) {
    for (const auto& m : kSpawnVehicleModels)
        if (m.key == key) return m.name;
    for (const auto& m : kSpawnPedModels)
        if (m.key == key) return m.name;
    char b[32];
    std::snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(key));
    return b;
}

// Delete on an owner tick (MOD :1175-1192; CH trainer.hpp:5136-5153). Takes the address of the reference (MOD :1184).
void DeleteSpawned(bool onlyLast) {
    OnOwnerTick(onlyLast ? "spawn.deletelast" : "spawn.deleteall", [onlyLast](TickCtx& c) {
        int deleted = 0, kept = 0, gone = 0, inside = 0;
        std::vector<Spawned> left;
        const std::size_t from = onlyLast && !g_spawned.empty() ? g_spawned.size() - 1 : 0;
        for (std::size_t i = 0; i < g_spawned.size(); ++i) {
            const Spawned s = g_spawned[i];
            if (i < from) { left.push_back(s); continue; }
            if (!N::DOES_ENTITY_EXIST(s.ref)) { ++gone; continue; }
            if (s.what == What::Vehicle && c.inVehicle && Same(s.ref, c.veh)) { ++inside; left.push_back(s); continue; }
            Ref e = s.ref;
            N::SET_ENTITY_AS_MISSION_ENTITY(e, true, true);
            if (s.what == What::Ped) N::DELETE_PED(shvi_p2u(&e));
            else if (s.what == What::Vehicle) N::DELETE_VEHICLE(shvi_p2u(&e));
            else N::DELETE_OBJECT(shvi_p2u(&e));
            if (N::DOES_ENTITY_EXIST(s.ref)) { ++kept; left.push_back(s); }
            else ++deleted;
        }
        g_spawned = std::move(left);
        g_sp.Add("deleted", deleted);
        g_sp.Add("kept_by_game", kept);
        log::Line("spawn delete%s: deleted=%d kept_by_game=%d already_gone=%d player_inside=%d left=%zu", onlyLast ? "last" : "all",
                  deleted, kept, gone, inside, g_spawned.size());
    });
}

// ------------------------------------------------------------------ menu lists (Bedienung = design freedom)
// German class names for the vehicle classes of the list (presentation only).
const char* ClassDe(const char* cls) {
    static const char* const map[][2] = {
        {"Sedan", "Limousinen"},       {"Sport", "Sportwagen"},        {"Super", "Supersportwagen"}, {"Sport classic", "Sport-Klassiker"},
        {"Muscle", "Muscle-Cars"},     {"Coupe", "Coupes"},            {"Compact", "Kompakte"},      {"SUV", "SUVs"},
        {"Off road", "Gelaende"},      {"Pickup", "Pick-ups"},         {"Van", "Transporter"},       {"Motorcycle", "Motorraeder"},
        {"Cycle", "Fahrraeder"},       {"Emergency", "Einsatzfahrzeuge"}, {"Service", "Service"},   {"Commercial", "Nutzfahrzeuge"},
        {"Industrial", "Industrie"},   {"Industrial vehicle", "Industrie"}, {"Utility", "Arbeitsfahrzeuge"}, {"Military", "Militaer"},
        {"Helicopter", "Hubschrauber"}, {"Plane", "Flugzeuge"},        {"Boat", "Boote"},            {"Rail", "Schiene (EXP)"},
    };
    for (const auto& m : map)
        if (std::string(cls) == m[0]) return m[1];
    return cls;
}

// 4 vehicles of the list have no display name (label nullptr): show the model name then.
const char* LabelOf(const SpawnModel* m) { return m->label ? m->label : m->name; }

std::vector<std::string> g_vClasses;               // German class names, menu order
std::vector<std::vector<const SpawnModel*>> g_vByClass;
std::vector<std::string> g_pGroups;                // ped name prefixes
std::vector<std::vector<const SpawnModel*>> g_pByGroup;

void BuildLists() {
    static const char* const order[] = {"Sportwagen", "Supersportwagen", "Sport-Klassiker", "Muscle-Cars", "Limousinen", "Coupes",
                                        "Kompakte", "SUVs", "Gelaende", "Pick-ups", "Transporter", "Motorraeder", "Fahrraeder",
                                        "Einsatzfahrzeuge", "Service", "Nutzfahrzeuge", "Industrie", "Arbeitsfahrzeuge", "Militaer",
                                        "Hubschrauber", "Flugzeuge", "Boote", "Schiene (EXP)"};
    // "Schiene (EXP)": Review E 08.12. - trains from this list are not confirmed in game (CH TRAINER.md:180 names only
    // "vehicle by name"); stays marked experimental, Kevin decides (fragen.md).
    for (const char* o : order) { g_vClasses.emplace_back(o); g_vByClass.emplace_back(); }
    for (const auto& m : kSpawnVehicleModels) {
        const std::string de = ClassDe(m.group);
        auto it = std::find(g_vClasses.begin(), g_vClasses.end(), de);
        if (it == g_vClasses.end()) { g_vClasses.push_back(de); g_vByClass.emplace_back(); it = g_vClasses.end() - 1; }
        g_vByClass[static_cast<std::size_t>(it - g_vClasses.begin())].push_back(&m);
    }
    for (auto& v : g_vByClass)
        std::sort(v.begin(), v.end(), [](const SpawnModel* a, const SpawnModel* b) { return std::string(LabelOf(a)) < LabelOf(b); });
    for (const auto& m : kSpawnPedModels) {
        auto it = std::find(g_pGroups.begin(), g_pGroups.end(), m.group);
        if (it == g_pGroups.end()) { g_pGroups.emplace_back(m.group); g_pByGroup.emplace_back(); it = g_pGroups.end() - 1; }
        g_pByGroup[static_cast<std::size_t>(it - g_pGroups.begin())].push_back(&m);
    }
    for (auto& v : g_pByGroup)
        std::sort(v.begin(), v.end(), [](const SpawnModel* a, const SpawnModel* b) { return std::string(a->name) < b->name; });
}

const SpawnModel* Picked(const char* groupId, const char* modelId, const std::vector<std::vector<const SpawnModel*>>& by) {
    const Feature* g = FindFeature(groupId);
    const Feature* m = FindFeature(modelId);
    if (!g || !m || g->i < 0 || static_cast<std::size_t>(g->i) >= by.size()) return nullptr;
    const auto& list = by[static_cast<std::size_t>(g->i)];
    if (m->i < 0 || static_cast<std::size_t>(m->i) >= list.size()) return nullptr;
    return list[static_cast<std::size_t>(m->i)];
}

void FillModelOptions(Feature& model, const std::vector<const SpawnModel*>& list, bool vehicle) {
    model.options.clear();
    for (const SpawnModel* m : list) model.options.push_back(vehicle ? std::string(LabelOf(m)) + " (" + m->name + ")" : m->name);
    if (model.options.empty()) model.options.emplace_back("(leer)");
    model.imin = 0;
    model.imax = static_cast<int>(model.options.size()) - 1;
    if (model.i > model.imax || model.i < 0) model.i = 0;
}

Feature Base(const char* id, const char* label, Kind kind, Status st, const char* beleg) {
    Feature f;
    f.id = id;
    f.label = label;
    f.cat = Category::VehicleSpawn;
    f.status = st;
    f.kind = kind;
    f.beleg = beleg;
    f.needsCoreK1 = true;  // owner tick / task pin / script call: core ABI >= 1.10 (bauplan §2)
    return f;
}

}  // namespace

// ------------------------------------------------------------------ owner tick API (f_spawn.h)
void OnOwnerTick(const char* what, std::function<void(TickCtx&)> work) {
    // MOD :1157-1161: at once on an owner tick, else queued. The context is the module's own tick ctx.
    if (g_ownerCtx && g_ownerWork.empty() && IsOwnerTick()) {
        g_ow.Add("ran_now");
        work(*g_ownerCtx);
        return;
    }
    g_ow.Add("queued");
    if (g_ownerWork.empty()) g_ownerWaits = 0;
    g_ownerWork.push_back({what, std::move(work)});
}

void OwnerWorkStep(TickCtx& c) {
    g_ownerCtx = &c;  // the ScriptMain ctx lives for the whole session (tick.cpp ScriptMain)
    if (g_ownerWork.empty()) return;
    if (!IsOwnerTick()) {  // MOD :1162-1170
        g_ow.Add("waits");
        if (++g_ownerWaits > 600) {
            g_ow.Add("dropped", static_cast<long long>(g_ownerWork.size()));
            for (const auto& w : g_ownerWork) log::Line("owner: no owner tick in 600 ticks, dropped %s", w.what);
            g_ownerWork.clear();
        }
        return;
    }
    auto work = std::move(g_ownerWork);
    g_ownerWork.clear();
    g_ow.Max("wait_ticks", g_ownerWaits);
    for (auto& w : work) {
        g_ow.Add("ran_later");
        w.work(c);
    }
    g_ownerWaits = 0;
}

void SpawnInit() {
    BuildLists();
    const char* kVeh = "MOD trainer.hpp:877-913, :1865-1879; CH docs/TRAINER.md:180 (vehicle by name and by copy)";
    const char* kPed = "MOD trainer.hpp:1101-1131, :1882-1890, :1959-1960; CH docs/TRAINER.md:146, :180, :314-336";
    {
        Feature f = Base("spawn.distance", "Abstand vor mir (m)", Kind::Float, Status::B, "MOD trainer.hpp:748-750, :1864");
        f.needsCoreK1 = false;
        f.f = 6.0f; f.fmin = 1.0f; f.fmax = 50.0f; f.fstep = 1.0f;
        f.settingKey = "spawn.distance";
        f.run = [](TickCtx&, Feature&) { return true; };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.seat", "Einsteigen + Tempo uebernehmen", Kind::Toggle, Status::E,
                         "Idee KE src/vehicles.cpp:355, :377-380, :411-423 (MIT); CH trainer.hpp:5030-5035, :5126-5133");
        f.needsCoreK1 = false;
        f.on = true;
        f.settingKey = "spawn.seat";
        f.desc = "Neues Fahrzeug: einsteigen, eigenes haelt solange still, Tempo wird uebernommen.";
        f.run = [](TickCtx&, Feature&) { return true; };
        RegisterFeature(std::move(f));
    }
    // --- vehicles
    {
        Feature f = Base("spawn.vclass", "Fahrzeugklasse", Kind::Choice, Status::B, "MOD trainer_models.inc:1144-1472 (Klasse)");
        f.needsCoreK1 = false;
        f.options = g_vClasses;
        f.imin = 0; f.imax = static_cast<int>(f.options.size()) - 1;
        f.run = [](TickCtx&, Feature& self) {
            if (Feature* m = FindFeature("spawn.vmodel")) {
                m->i = 0;
                FillModelOptions(*m, g_vByClass[static_cast<std::size_t>(std::clamp(self.i, 0, self.imax))], true);
            }
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.vmodel", "Fahrzeug", Kind::Choice, Status::B, "MOD trainer_models.inc:1144-1472 (ragetools/vi-data@83e3ab2)");
        f.needsCoreK1 = false;
        FillModelOptions(f, g_vByClass.empty() ? std::vector<const SpawnModel*>{} : g_vByClass[0], true);
        f.run = [](TickCtx&, Feature&) { return true; };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.vehicle", "Fahrzeug spawnen", Kind::Action, Status::B, kVeh);
        f.needs = {"VI_CREATE_VEHICLE_ASYNC", "GET_ENTITY_COORDS", "GET_ENTITY_FORWARD_VECTOR", "GET_ENTITY_HEADING",
                   "SET_PED_INTO_VEHICLE", "SET_VEHICLE_FORWARD_SPEED", "GET_ENTITY_SPEED", "FREEZE_ENTITY_POSITION"};
        f.run = [](TickCtx& c, Feature& self) {
            const SpawnModel* m = Picked("spawn.vclass", "spawn.vmodel", g_vByClass);
            return m && Start(c, What::Vehicle, m->key, m->name, self);
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.vehiclecopy", "Fahrzeug kopieren (meins/naechstes)", Kind::Action, Status::B, kVeh);
        f.needs = {"VI_CREATE_VEHICLE_ASYNC", "GET_ENTITY_MODEL", "GET_ENTITY_COORDS", "GET_ENTITY_FORWARD_VECTOR",
                   "GET_ENTITY_HEADING", "SET_PED_INTO_VEHICLE", "SET_VEHICLE_FORWARD_SPEED", "GET_ENTITY_SPEED",
                   "FREEZE_ENTITY_POSITION"};
        f.run = [](TickCtx& c, Feature& self) {  // MOD :1868-1878
            Ref src = c.veh;
            if (!c.inVehicle) {
                auto v = Nearby(c, SHVI_ENTITY_VEHICLE, 100.0f, true);
                if (!v.empty()) src = v.front();
            }
            if (!Valid(src)) { self.readback = "kein Fahrzeug in 100 m"; return false; }
            const ModelKey k = ModelOf(src);
            return Start(c, What::Vehicle, k, ModelName(k), self);
        };
        RegisterFeature(std::move(f));
    }
    // --- people
    {
        Feature f = Base("spawn.pgroup", "Personen-Gruppe (Namensanfang)", Kind::Choice, Status::B, "MOD trainer_models.inc:6-1142");
        f.needsCoreK1 = false;
        for (std::size_t i = 0; i < g_pGroups.size(); ++i)
            f.options.push_back(g_pGroups[i] + " (" + std::to_string(g_pByGroup[i].size()) + ")");
        f.imin = 0; f.imax = static_cast<int>(f.options.size()) - 1;
        f.run = [](TickCtx&, Feature& self) {
            if (Feature* m = FindFeature("spawn.pmodel")) {
                m->i = 0;
                FillModelOptions(*m, g_pByGroup[static_cast<std::size_t>(std::clamp(self.i, 0, self.imax))], false);
            }
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.pmodel", "Person", Kind::Choice, Status::B, "MOD trainer_models.inc:6-1142");
        f.needsCoreK1 = false;
        FillModelOptions(f, g_pByGroup.empty() ? std::vector<const SpawnModel*>{} : g_pByGroup[0], false);
        f.run = [](TickCtx&, Feature&) { return true; };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.ped", "Person spawnen", Kind::Action, Status::B, kPed);
        f.needs = {"GET_ENTITY_COORDS", "GET_ENTITY_FORWARD_VECTOR", "GET_ENTITY_HEADING"};
        f.run = [](TickCtx& c, Feature& self) {
            const SpawnModel* m = Picked("spawn.pgroup", "spawn.pmodel", g_pByGroup);
            return m && Start(c, What::Ped, m->key, m->name, self);
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.pedcopy", "Person kopieren (naechste)", Kind::Action, Status::B, kPed);
        f.needs = {"GET_ENTITY_MODEL", "GET_ENTITY_COORDS", "GET_ENTITY_FORWARD_VECTOR", "GET_ENTITY_HEADING"};
        f.run = [](TickCtx& c, Feature& self) {  // MOD :1884-1890
            auto v = Nearby(c, SHVI_ENTITY_PED, 100.0f, true);
            if (v.empty()) { self.readback = "keine Person in 100 m"; return false; }
            const ModelKey k = ModelOf(v.front());
            return Start(c, What::Ped, k, ModelName(k), self);
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.clone", "Mich klonen", Kind::Action, Status::B, kPed);
        f.needs = {"GET_ENTITY_MODEL", "GET_ENTITY_COORDS", "GET_ENTITY_FORWARD_VECTOR", "GET_ENTITY_HEADING"};
        f.run = [](TickCtx& c, Feature& self) {  // MOD :1959-1960
            const ModelKey k = ModelOf(c.ped);
            return Start(c, What::Ped, k, ModelName(k), self);
        };
        RegisterFeature(std::move(f));
    }
    // --- objects (copy only: no checked short list of object names; MOD's 26 533 names are too many for a menu)
    {
        Feature f = Base("spawn.objectcopy", "Objekt kopieren (naechstes)", Kind::Action, Status::B,
                         "MOD trainer.hpp:1237-1252, :1963-1968; CH docs/TRAINER.md:180 (object copy)");
        f.needs = {"GET_ENTITY_MODEL", "GET_ENTITY_COORDS", "GET_ENTITY_FORWARD_VECTOR"};
        f.run = [](TickCtx& c, Feature& self) {
            auto v = Nearby(c, SHVI_ENTITY_OBJECT, 60.0f, true);
            if (v.empty()) { self.readback = "kein Objekt in 60 m"; return false; }
            const ModelKey k = ModelOf(v.front());
            return Start(c, What::Object, k, ModelName(k), self);
        };
        RegisterFeature(std::move(f));
    }
    // --- after the spawn
    {
        Feature f = Base("spawn.bringlast", "Zuletzt gespawntes herholen", Kind::Action, Status::E,
                         "Idee MOD trainer.hpp:1951-1955 (charbring); Weg: move.h MoveTo(..., Launch), fragen.md [11:08]");
        f.needs = {"DOES_ENTITY_EXIST", "GET_ENTITY_COORDS", "GET_ENTITY_FORWARD_VECTOR", "SET_ENTITY_COORDS"};
        f.run = [](TickCtx& c, Feature& self) {
            if (g_spawned.empty() || !N::DOES_ENTITY_EXIST(g_spawned.back().ref)) { self.readback = "nichts gespawnt"; return false; }
            MoveTo(g_spawned.back().ref, Ahead(c), MoveBy::Launch);
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.deletelast", "Zuletzt gespawntes loeschen", Kind::Action, Status::B,
                         "MOD trainer.hpp:1175-1192; CH docs/TRAINER.md:147, :180 (delete spawned); CH trainer.hpp:5136-5153");
        f.needs = {"DELETE_PED", "DELETE_VEHICLE", "DELETE_OBJECT", "SET_ENTITY_AS_MISSION_ENTITY", "DOES_ENTITY_EXIST"};
        f.run = [](TickCtx&, Feature& self) {
            if (g_spawned.empty()) { self.readback = "nichts gespawnt"; return false; }
            DeleteSpawned(true);
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("spawn.deleteall", "Alles Gespawnte loeschen", Kind::Action, Status::B,
                         "MOD trainer.hpp:1175-1192; CH docs/TRAINER.md:147, :180 (delete spawned); CH trainer.hpp:5136-5153");
        f.needs = {"DELETE_PED", "DELETE_VEHICLE", "DELETE_OBJECT", "SET_ENTITY_AS_MISSION_ENTITY", "DOES_ENTITY_EXIST"};
        f.confirm = true;
        f.desc = "Loescht alles, was der Trainer gespawnt hat (nicht das Fahrzeug, in dem du sitzt).";
        f.run = [](TickCtx&, Feature& self) {
            self.readback = "n=" + std::to_string(g_spawned.size());
            DeleteSpawned(false);
            return true;
        };
        RegisterFeature(std::move(f));
    }
}

void SpawnTick(TickCtx& c) {
    g_now = c.nowMs;
    // Review E 08.12. [eigene Loesung]: the held car (FREEZE, KE vehicles.cpp:377-381) must not stay frozen while
    // NoClip moves it every tick (bauplan §5.2 forbids freeze + move). KE holds only a few frames; here the job is
    // async (up to 90 s), so let go as soon as NoClip holds an entity.
    if (Valid(g_job.held) && NoclipActive()) {
        ReleaseHeld();
        g_sp.Add("held_released_noclip");
    }
    StepJob(c);
    g_sp.Set("job", g_job.active ? 1 : 0);
    g_sp.Set("spawned", static_cast<long long>(g_spawned.size()));
}

}  // namespace ut
