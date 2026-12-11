// Ultimate Trainer - ScriptMain loop + feature registry (owner: Paket A). GPL-3.0-or-later, see LICENSE.
//
// One script fiber (script_register, not tick_register: bauplan §3 "Plugin-Modell"). Each tick:
// context (dt, ped, vehicle) -> modules -> test commands -> menu -> one log line per second -> script_wait(0).
// Template: MOD samples/trainer/trainer_main.cpp:276-363 (loop) and samples/trainer/trainer.hpp:304-318 (context).
#include "features.h"
#include "log.h"
#include "modules.h"
#include "settings.h"

#include <shvi/natives_full.hpp>
#include <shvi/platform.h>
#include <shvi/shvi.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

// Quelle: MOD samples/trainer/trainer_main.cpp:25-28
std::uint32_t NowMs() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// ------------------------------------------------------------------ feature registry
std::vector<Feature>& Registry() {
    static std::vector<Feature> v;
    return v;
}
int g_lastOk = -1, g_lastBlocked = -1, g_lastExp = -1;

// 10.12. (Kevin: "Einstellungen sofort speichern, beim naechsten Start wieder da"): every Toggle/Int/Float/Choice
// without its own settingKey is saved under its id, except these. Quelle: r17-mod (our fork of modpapi/scripthook-vi)
// commit 57e6fab, samples/trainer/trainer.hpp:2296-2308 NoSave/Saved (one-shot or dangerous states are not kept;
// all other non-action features are). The list holds the ids of that list that exist here, plus:
//  - spawn.vclass/vmodel/pgroup/pmodel, weapon.cat/sel: pickers, like spawn.model/weapon.pick in the r17 list;
//  - tp.noclipspeed: kept in m/s under the same key by f_noclip.cpp:225/502 (the feature value is an index, :548);
//  - time.pause: "kein settingKey (startet nie von selbst)", board/review.md:23 (PAUSE_CLOCK only on an owner tick);
//  - misc.freecam: [eigene Entscheidung] takes over the camera on an owner tick (f_misc.cpp:351-361), not in r17.
bool NoSave(const std::string& id) {
    static const char* const k[] = {
        "player.setwanted", "tp.noclip", "tp.noclipspeed", "tp.x", "tp.y", "tp.z", "time.hour", "time.minute",
        "time.preset", "time.pause", "world.pause", "veh.burnout", "veh.engine", "veh.nogravity", "veh.locks",
        "spawn.vclass", "spawn.vmodel", "spawn.pgroup", "spawn.pmodel", "weapon.cat", "weapon.sel", "misc.freecam"};
    for (const char* n : k)
        if (id == n) return true;
    return false;
}

void LoadPersisted(Feature& f) {
    if (f.settingKey.empty() && f.kind != Kind::Action && !NoSave(f.id)) f.settingKey = f.id;
    if (f.settingKey.empty()) return;
    const char* k = f.settingKey.c_str();
    switch (f.kind) {
        case Kind::Toggle: settings::Define(k, f.on ? "1" : "0"); f.on = settings::GetBool(k, f.on); break;
        case Kind::Int:
        case Kind::Choice: {
            settings::Define(k, std::to_string(f.i).c_str());
            const int v = settings::GetInt(k, f.i);
            // Quelle: r17-mod 57e6fab trainer.hpp:2425-2430 (clamp Int, drop a Choice index outside the list)
            if (f.kind == Kind::Choice && !f.options.empty() && (v < 0 || v >= static_cast<int>(f.options.size()))) break;
            f.i = f.imax > f.imin ? (v < f.imin ? f.imin : v > f.imax ? f.imax : v) : v;
            break;
        }
        case Kind::Float: {
            char b[32];
            std::snprintf(b, sizeof(b), "%g", static_cast<double>(f.f));
            settings::Define(k, b);
            const float v = settings::GetFloat(k, f.f);
            f.f = f.fmax > f.fmin ? (v < f.fmin ? f.fmin : v > f.fmax ? f.fmax : v) : v;  // r17 trainer.hpp:2424
            break;
        }
        case Kind::Action: break;
    }
}

void SavePersisted(const Feature& f) {
    if (f.settingKey.empty()) return;
    const char* k = f.settingKey.c_str();
    switch (f.kind) {
        case Kind::Toggle: settings::SetBool(k, f.on); break;
        case Kind::Int:
        case Kind::Choice: settings::SetInt(k, f.i); break;
        case Kind::Float: settings::SetFloat(k, f.f); break;
        case Kind::Action: break;
    }
}

// ------------------------------------------------------------------ per tick
log::Counters g_tickLog("tick");  // bauplan §7: "ut: tick n=… dt_max_ms=… menu_open=0/1" once per second
bool g_haveCore = false;          // PLAYER_PED_ID bound (MOD trainer.hpp:273 haveCore_)
bool g_haveVehNative = false;     // GET_VEHICLE_PED_IS_USING bound (MOD trainer.hpp:313)

// Quelle: MOD samples/trainer/trainer.hpp:304-318 (Trainer::Tick context part)
void UpdateContext(TickCtx& c, std::uint32_t now, std::uint32_t& last) {
    c.dt = last ? (now - last) / 1000.0f : 0.0f;
    c.nowMs = now;
    last = now;
    ++c.tick;
    c.ped = Ref{};
    c.veh = Ref{};
    c.inVehicle = false;
    if (!g_haveCore) return;
    c.ped = N::PLAYER_PED_ID();
    if (Valid(c.ped) && g_haveVehNative) {
        c.veh = N::GET_VEHICLE_PED_IS_USING(c.ped, false);
        c.inVehicle = Valid(c.veh);
    }
}

void TickRegistry(TickCtx& c) {
    if (!Valid(c.ped)) return;  // MOD trainer.hpp:318: no feature ticks without a player ped
    for (auto& f : Registry())
        if (f.kind == Kind::Toggle && f.on && f.tickWhileOn && f.blocked.empty() && f.tick) f.tick(c, f);
}

}  // namespace

// ------------------------------------------------------------------ registry API (features.h)
const char* CategoryName(Category c) {
    // design.md §4. "Fahrzeug holen" -> "Spawnen" (Review E 08.12., fragen.md [11:24] BAU-D2: the category also holds
    // people and objects). Enum name VehicleSpawn stays.
    static const char* const n[] = {"Gerade aktiv", "Favoriten", "Teleport & NoClip", "Fahrzeug", "Spawnen", "Spieler",
                                    "Waffen", "Welt · Zeit · Wetter", "Sonstiges", "Einstellungen", "Test/Beta"};
    auto i = static_cast<std::size_t>(c);
    return i < sizeof(n) / sizeof(n[0]) ? n[i] : "?";
}

std::vector<Feature>& Features() { return Registry(); }

Feature& RegisterFeature(Feature f) {
    if (f.beleg.empty()) log::Line("feature %s registered WITHOUT beleg (bauplan §6 needs one)", f.id.c_str());
    if (FindFeature(f.id)) log::Line("feature %s registered twice", f.id.c_str());
    LoadPersisted(f);
    Registry().push_back(std::move(f));
    return Registry().back();
}

Feature* FindFeature(const std::string& id) {
    for (auto& f : Registry())
        if (f.id == id) return &f;
    return nullptr;
}

// Quelle (Idee): MOD samples/trainer/trainer.hpp:272-300 Refresh - natives the build does not bind make the
// feature unavailable, with the reason visible (never silent).
void RefreshFeatures() {
    const HostCaps& caps = Caps();
    g_haveCore = shvi::native_exists("PLAYER_PED_ID");
    g_haveVehNative = shvi::native_exists("GET_VEHICLE_PED_IS_USING");
    int ok = 0, blocked = 0, exp = 0;
    for (auto& f : Registry()) {
        std::string why;
        if (!f.staticBlock.empty()) why = f.staticBlock;
        else if (f.needsCoreK1 && !caps.noclipAllowed) why = "Kern ABI 1.10 fehlt (K1)";
        else if (!caps.nativeExists && !f.needs.empty()) why = "Kern ohne native_exists (ABI 1.5)";
        else {
            for (const char* n : f.needs) {
                if (!shvi::native_exists(n)) {
                    why = why.empty() ? std::string("Native fehlt: ") + n : why + ", " + n;
                }
            }
        }
        f.blocked = why;
        if (!why.empty()) ++blocked;
        else if (f.status == Status::E) ++exp;
        else ++ok;
    }
    if (ok != g_lastOk || blocked != g_lastBlocked || exp != g_lastExp) {
        log::Line("features n=%zu ok=%d exp=%d blocked=%d core_natives=%s", Registry().size(), ok, exp, blocked,
                  g_haveCore ? "yes" : "no");
        for (const auto& f : Registry())
            if (!f.blocked.empty()) log::Line("feature %s blocked(%s)", f.id.c_str(), f.blocked.c_str());
        g_lastOk = ok;
        g_lastBlocked = blocked;
        g_lastExp = exp;
    }
}

std::string FeatureValueText(const Feature& f) {
    char b[64];
    switch (f.kind) {
        case Kind::Toggle: return f.on ? "on" : "off";
        case Kind::Int: return std::to_string(f.i);
        case Kind::Choice:
            return f.i >= 0 && static_cast<std::size_t>(f.i) < f.options.size() ? f.options[static_cast<std::size_t>(f.i)]
                                                                                 : std::to_string(f.i);
        case Kind::Float: std::snprintf(b, sizeof(b), "%g", static_cast<double>(f.f)); return b;
        case Kind::Action: return "run";
    }
    return "";
}

// Quelle: MOD samples/trainer/trainer_main.cpp:116-122 (RunStep: toggle = arg != "off", Int/Choice atoi, Float atof)
bool ActivateFeature(Feature& f, TickCtx& c, const std::string& arg, const char* by) {
    if (f.kind == Kind::Toggle && !arg.empty()) f.on = arg != "off" && arg != "0";
    else if ((f.kind == Kind::Int || f.kind == Kind::Choice) && !arg.empty()) {
        int v = std::atoi(arg.c_str());
        if (f.imax > f.imin) v = v < f.imin ? f.imin : v > f.imax ? f.imax : v;
        f.i = v;
    } else if (f.kind == Kind::Float && !arg.empty()) {
        float v = static_cast<float>(std::atof(arg.c_str()));
        if (f.fmax > f.fmin) v = v < f.fmin ? f.fmin : v > f.fmax ? f.fmax : v;
        f.f = v;
    }
    const std::string val = FeatureValueText(f) + " by=" + (by ? by : "?");
    if (!f.blocked.empty()) {
        log::Feat(f.id.c_str(), val.c_str(), false, f.blocked.c_str());
        return false;
    }
    SavePersisted(f);
    f.readback.clear();
    bool ok = f.run ? f.run(c, f) : true;
    log::Feat(f.id.c_str(), val.c_str(), ok, ok ? nullptr : "run refused", f.readback.empty() ? nullptr : f.readback.c_str());
    return ok;
}

// ------------------------------------------------------------------ the script fiber
void ScriptMain(void*) {
    // The shvi folder from this plugin's own path. Quelle: MOD samples/trainer/trainer_main.cpp:225-234
    std::string shviDir;
    {
        char dir[1024] = {};
        shvi_mod_data_dir(dir, sizeof(dir));
        shviDir = dir;
    }
    settings::Load(shviDir + "ultimate_settings.txt");

    // Every package registers its features and settings keys once (script fiber: natives allowed).
    InputInit();
    MenuInit();
    NoclipInit();
    TeleportInit();
    PlayerInit();
    VehicleInit();
    WeaponsInit();
    WorldInit();
    MiscInit();
    testcmd::Init(shviDir + "ultimate_cmd.txt");
    RefreshFeatures();
    log::Line("started: %zu features, settings %s, commands %sultimate_cmd.txt", Features().size(), settings::Path().c_str(),
              shviDir.c_str());

    TickCtx ctx;
    std::uint32_t last = 0, lastRefresh = NowMs(), lastFlush = NowMs(), lastSync = NowMs();
    for (;;) {
        const std::uint32_t now = NowMs();
        // The host binds its native table once the game is ready: look again every 2 s (MOD trainer_main.cpp:277-279).
        if (now - lastRefresh >= 2000) {
            lastRefresh = now;
            RefreshFeatures();
        }
        UpdateContext(ctx, now, last);

        InputTick(ctx);  // Paket B: actions first, so every feature sees this tick's input
        NoclipTick(ctx);
        TeleportTick(ctx);
        PlayerTick(ctx);
        VehicleTick(ctx);
        WeaponsTick(ctx);
        WorldTick(ctx);
        MiscTick(ctx);
        TickRegistry(ctx);
        if (Valid(ctx.ped)) testcmd::Step(ctx);  // MOD trainer_main.cpp:320: commands only with a player ped
        MenuTick(ctx);   // Paket B: draws last

        // 10.12.: values changed outside ActivateFeature (e.g. weather.clear switches weather.hold off, f_world.cpp:256)
        // are picked up too: compare all persisted features every 500 ms (SetRaw is a no-op when unchanged), then
        // write once. Quelle: r17-mod 57e6fab trainer.hpp:4946-4951 StepAutosave + :2363-2369 (serialized from the
        // feature state, written only when the text changed).
        if (now - lastSync >= 500) {
            lastSync = now;
            for (const auto& f : Registry()) SavePersisted(f);
        }
        settings::Flush(now);

        // bauplan §7: one counter line per second, never per tick.
        g_tickLog.Add("n");
        g_tickLog.Max("dt_max_ms", static_cast<long long>(ctx.dt * 1000.0f + 0.5f));
        g_tickLog.Set("menu_open", ctx.menuOpen ? 1 : 0);
        g_tickLog.Set("ped", Valid(ctx.ped) ? 1 : 0);
        g_tickLog.Set("veh", ctx.inVehicle ? 1 : 0);
        if (now - lastFlush >= 1000) {
            lastFlush = now;
            log::Counters::FlushAll();
        }
        shvi::wait(0);  // Quelle: MOD trainer_main.cpp:362
    }
}

}  // namespace ut
