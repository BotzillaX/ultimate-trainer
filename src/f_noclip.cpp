// Ultimate Trainer - NoClip (owner: Paket C). GPL-3.0-or-later, see LICENSE.
//
// Rebuilt after MOD samples/trainer/trainer.hpp:2028-2077 (GPL-3), bauplan §5.2, in our own structure.
// Every step names its source. Where no repository has the step it is marked [eigene Loesung] and has a
// log counter, so a test run can prove what it did.
//
// What it does, per tick, while on:
//   1. target = vehicle if the player uses one, else the ped                     MOD :310-315, :2044
//   2. target changed or switched off -> give the old one back, clear the state  MOD :2045-2049
//   3. switch on: want = GET_ENTITY_COORDS, gravity off, collision off. NO freeze MOD :2039-2043, :2050-2056
//   4. last tick moved: entity near want -> measure the height the call adds (lift),
//      else the core left the move out -> go on from the real position           MOD :2057-2065
//   5. Steuerung wie im alten Trainer (Kevin 08.12.: "das alte war gut"), ALT = r17-mod trainer.hpp:
//      linker Stick vor/zurueck/seitwaerts (Totzone 0.15), RT hoch, LT runter (Spielsteuerung, sonst direkter
//      Pad-Leser), Tastatur W/S A/D, Leertaste/E hoch, Strg/Q runter; Tastatur oder Pad, nicht addiert.
//      Keine Eingabe -> nichts schreiben                                            ALT :2698-2712
//   6. step = min(60, Tempo x Sprint 2 x Boost) x Streaming-Bremse x min(dt, 0.1),
//      dann der Sprungdeckel noclip.maxstep                                         ALT :2721-2737; Deckel [eigene Loesung] K4
//   7. Richtung FLACH aus Kamera -> Fahrzeug, unter 0.3 m GET_GAMEPLAY_CAM_ROT(2).z ALT :2713-2720
//      (Einheit: Bogenmass wie ALT :2716-2717, die Messung KE src/game.cpp:656-675 kann es umstellen)
//   8. want += step; MoveTo(target, want - lift); im Fahrzeug SET_ENTITY_HEADING zur Kamera;
//      REQUEST_COLLISION_AT_COORD am Ziel                                           MOD :2073-2075, move_core.cpp; ALT :2740-2744
//   9. switch off: gravity + collision on, velocity 0, invincible until landed, 8 s at most
//                                                                                 MOD :2046; KE src/noclip.cpp:65-70, 88-97, 117-127
// Never: FREEZE_ENTITY_POSITION (ALT :2694 friert ein, aber nur zusammen mit dem _NO_OFFSET-Setter; mit unserem
// SET_ENTITY_COORDS ist "eingefroren + jeden Tick setzen" der belegte Haenger MOD :2028-2033, review-absturz.md M2),
// the _NO_OFFSET natives, first flag false, dt without a limit (bauplan §5.2 "Ausdruecklich NICHT").
// Streaming-Bremse und REQUEST_COLLISION_AT_COORD sind seit 08.12. drin (Kevin: wie im alten Trainer, ALT :2723-2744;
// dort 15 min im Fahrzeug ohne Absturz) - bauplan §5.2 hatte sie als "Wirkung unbelegt" weggelassen.
//
// KE = ACDevkit/Kerosene (MIT, see THIRD_PARTY_NOTICES.md). Only the method is taken from it.
//
// Log (bauplan §7): "ut: noclip ON|OFF ...", "ut: noclip landed ...", "ut: noclip cam units=...",
// once per second while steering (wie ALT :2745-2753):
//   ut: noclip steer keys=f/s/u pad=x/y/up lift_game= lift_direct= sprint= boost= cam_to_player_m= heading_rad=
//       dir=cam|rot at= streaming= hold= brake= speed= step_m=
// and once per second while on:
//   ut: noclip on=1 target=veh|ped cam=deg|rad|rad? ticks= moves= deferred= capped= resync= boost_ticks=
//       dt_max_ms= dt_clamped= max_step_cm= lift_cm= lift_clamped= speed= maxstep_cm=
// Review 08.12. (board\review-absturz.md, review.md): M1 lift is limited (lift_clamped), M2 no start while the free
// camera holds the entity + freeze lifted at switch-on, M4 no start while an engine teleport runs (refused_tp_active),
// S1 unknown camera unit = radians (measured in Kevin's game), S5 NaN in noclip.maxstep.
#include "f_noclip.h"

#include "f_teleport.h"
#include "features.h"
#include "log.h"
#include "modules.h"
#include "move_core.h"
#include "settings.h"

#include <shvi/shvi.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

constexpr const char* kToggleId = "tp.noclip";
constexpr const char* kSpeedId = "tp.noclipspeed";

// Quelle: MOD samples/trainer/trainer.hpp:2494 (struct Noclip) + prevAt/lastStep for the check in step 4.
struct State {
    bool on = false, moved = false, vehicle = false;
    Ref entity{};
    Vec3 want{};    // the point we want the entity's centre at (what GET_ENTITY_COORDS reads)
    float lift = 0; // height SET_ENTITY_COORDS adds: it takes the foot point, the getter gives the centre (MOD :2028-2030)
    Vec3 prevAt{};  // where the entity was at the previous tick
    float lastStep = 0;
};
State g_s;

// Quelle: KE src/noclip.cpp:23-26 (g_landEnt, g_landPed, g_landUntil)
struct Landing {
    bool used = false;
    Ref ent{}, ped{};
    std::uint32_t startMs = 0;
};
Landing g_land;
constexpr std::uint32_t kLandMaxMs = 8000;  // Quelle: KE src/noclip.cpp:95

// Settings (read at switch-on and once per second while on).
std::vector<float> g_speeds;  // noclip.speeds, m/s
int g_speedIdx = 0;
float g_maxStep = 2.0f;       // noclip.maxstep, metres per tick (K4)
float g_boost = 4.0f;         // noclip.boost (KE src/noclip.cpp:152: x4)
bool g_foot = false;          // settings.noclipfoot (K2)
std::uint32_t g_cfgMs = 0;

// Camera rotation unit: 0 unknown, 1 degrees, 2 radians (states as KE src/game.cpp:641-642).
// Unknown = RADIANS (Review 08.12. S1): measured in Kevin's own game by the old trainer, ALT
// D:\VIctory-work\r17-mod\src\scripthook-vi\samples\trainer\trainer.hpp:2716-2717 "radians in this build (shvi.log
// 15:25: cam rot z 2.69 while the heading from positions was 2.93)". MOD :2071 uses degrees but marks it a guess (:2077).
// The measurement below (12 votes) still decides and can overrule this start value.
int g_degVotes = 0, g_radVotes = 0, g_units = 0;

log::Counters g_c("noclip");
NoclipHud g_hud;
std::uint32_t g_cappedMs = 0;
bool g_cappedSeen = false;

// Streaming-Bremse. Quelle: r17-mod trainer.hpp:2655-2658 (noclipStreaming_, noclipStreamMs_, noclipBrake_, noclipHold_).
int g_streaming = -1;
std::uint32_t g_streamMs = 0;
bool g_streamSeen = false;
float g_brake = 1.0f;
bool g_streamHold = false;
std::uint32_t g_steerLogMs = 0;  // Quelle: r17-mod trainer.hpp:2662 (noclipLogMs_)
bool g_steerLogSeen = false;
constexpr float kMaxSpeed = 60.0f;   // Quelle: r17-mod trainer.hpp:2721-2722 ("At most 60 m/s")
constexpr float kDeadZone = 0.15f;   // Quelle: r17-mod trainer.hpp:2708

// Natives, die NoClip nur nutzt, wenn es sie gibt (wie ALT exists_(...) :2702, :2707, :2729, :2744); ohne sie fliegt
// es trotzdem. Einmal beim Einschalten gelesen. Muster: input.cpp Have().
struct Opt {
    bool camCoord = false, streaming = false, collision = false, heading = false;
};
Opt g_opt;
bool Have(const char* name) { return !Caps().nativeExists || shvi::native_exists(name); }

// ------------------------------------------------------------------ scene lock (Kevin 09.12.)
// "bei Konversationen, Cutscenes oder in der Werkstatt kein NoClip". [eigene Loesung aus belegten Bausteinen]:
//  - IS_GAMEPLAY_CAM_RENDERING (NDB corroborated 0xB7CB1BED799F158E, schon in input.cpp:627 genutzt; Kevins Lauf
//    09.12. 18:04-18:38 zeigt scriptcam_ticks nur in Abschnitten, z. B. 18:05:17-18:05:31 direkt nach dem Laden)
//  - IS_CINEMATIC_CAM_RENDERING (NDB corroborated 0xCE552407408387F8, das Spiel selbst fragt es in "settings" und
//    "vehicleability_switchdriveassist" ab, script_hashes.tsv): die Kino-Kamera im Fahrzeug ist keine Szene.
// Spielkamera aus und keine Kino-Kamera = Skript-Kamera = Szene. [Vermutung]: Zwischensequenzen, Gespraechsszenen und
// Werkstatt schalten auf eine Skript-Kamera; der Beweis ist die Logzeile "noclip scene=scriptcam" im naechsten Lauf.
// Ein reines Geh-Gespraech ohne Kamerawechsel erkennt das NICHT (kein belegtes Native: IS_SCRIPTED_CONVERSATION_PLAYING
// hat in VI 1 unbekanntes Argument, _IS_ANY_CONVERSATION_PLAYING ist nur "guide").
// Start: sofort gesperrt. Laufendes NoClip: aus, wenn die Szene 500 ms haelt (kurzes Flackern wirft nicht ab).
// Zaehler: scene_ticks, scene_off, refused_scene.
bool g_sceneHaveCam = false, g_sceneHaveCine = false, g_sceneNatChecked = false;
bool g_sceneOn = false;
std::uint32_t g_sceneSinceMs = 0, g_sceneNatMs = 0;
constexpr std::uint32_t kSceneOffMs = 500;  // [eigene Loesung] Entprellung

bool SceneNow(std::uint32_t nowMs) {
    if (!g_sceneNatChecked || nowMs - g_sceneNatMs >= 2000) {  // Muster input.cpp:471-479 (Host bindet spaet)
        g_sceneNatChecked = true;
        g_sceneNatMs = nowMs;
        g_sceneHaveCam = Have("IS_GAMEPLAY_CAM_RENDERING");
        g_sceneHaveCine = Have("IS_CINEMATIC_CAM_RENDERING");
    }
    if (!g_sceneHaveCam) return false;
    if (N::IS_GAMEPLAY_CAM_RENDERING()) return false;
    if (g_sceneHaveCine && N::IS_CINEMATIC_CAM_RENDERING()) return false;
    return true;
}

void SceneUpdate(std::uint32_t nowMs) {
    const bool on = SceneNow(nowMs);
    if (on != g_sceneOn) {
        g_sceneOn = on;
        g_sceneSinceMs = nowMs;
        log::Line("noclip scene=%s", on ? "scriptcam" : "none");
    }
    if (on) g_c.Add("scene_ticks");
}
constexpr const char* kSceneText ="Szene/Werkstatt: Spielkamera aus";

// Totals of one session (ON .. OFF) for the OFF line.
struct Totals {
    long long ticks = 0, moves = 0, deferred = 0, capped = 0, resync = 0;
    float maxStep = 0;
    std::uint32_t startMs = 0;
};
Totals g_t;

float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// ------------------------------------------------------------------ settings
// noclip.speeds = "2,5,10,25,50,100" (bauplan §5.2 step 10; the table itself is [eigene Loesung], analyse-team2 §4).
void ParseSpeeds() {
    g_speeds.clear();
    const std::string s = settings::GetStr("noclip.speeds", "2,5,10,25,50,100");
    const char* p = s.c_str();
    while (*p) {
        char* end = nullptr;
        const float v = std::strtof(p, &end);
        if (end == p) {
            ++p;
            continue;
        }
        // 500 m/s is the upper end of MOD's speed setting (MOD trainer.hpp:1985 tp.step 1-500).
        if (std::isfinite(v) && v >= 0.1f && v <= 500.0f && g_speeds.size() < 12) g_speeds.push_back(v);
        p = end;
    }
    if (g_speeds.empty()) g_speeds = {2.0f, 5.0f, 10.0f, 25.0f, 50.0f, 100.0f};
}
int NearestSpeed(float v) {
    int best = 0;
    for (std::size_t i = 1; i < g_speeds.size(); ++i)
        if (std::fabs(g_speeds[i] - v) < std::fabs(g_speeds[static_cast<std::size_t>(best)] - v)) best = static_cast<int>(i);
    return best;
}
float Speed() { return g_speeds[static_cast<std::size_t>(g_speedIdx)]; }

void LoadConfig(std::uint32_t nowMs) {
    g_cfgMs = nowMs;
    // Upper limit 6 m: the largest jump per tick of the old trainer (analyse-team1 §3 point 4). Start 2.0 (K4).
    // Review 08.12. S5: "nan" in the file would pass Clamp and switch the cap off -> not finite = default.
    float ms = settings::GetFloat("noclip.maxstep", 2.0f), bo = settings::GetFloat("noclip.boost", 4.0f);
    if (!std::isfinite(ms)) ms = 2.0f;
    if (!std::isfinite(bo)) bo = 4.0f;
    g_maxStep = Clamp(ms, 0.05f, 6.0f);
    g_boost = Clamp(bo, 1.0f, 10.0f);
    g_foot = settings::GetBool("settings.noclipfoot", false);
}

void SetSpeedIndex(int i, bool save) {
    const int n = static_cast<int>(g_speeds.size());
    g_speedIdx = i < 0 ? 0 : i >= n ? n - 1 : i;
    if (Feature* f = FindFeature(kSpeedId)) f->i = g_speedIdx;
    g_hud.speedIndex = g_speedIdx;
    g_hud.speed = Speed();
    if (save) settings::SetFloat("tp.noclipspeed", Speed());
}

// ------------------------------------------------------------------ camera direction
// Quelle: KE src/game.cpp:644-648 (dirFrom) = MOD trainer.hpp:2071-2072 (same formula, degrees).
Vec3 DirFrom(const Vec3& rot, bool degrees) {
    const float k = degrees ? 0.01745329252f : 1.0f;
    const float pitch = rot.x * k, yaw = rot.z * k;
    return V3(-std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), std::sin(pitch));
}
float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Quelle: KE src/game.cpp:656-675 (learnRotationUnits): compare the camera's rotation, read as degrees and as
// radians, with the direction from the camera to the player; 12 clear votes decide. Why: the unit is
// documented both ways (MOD :2071 degrees "guess", analyse-team2 §4 "widerspruechlich belegt").
void LearnCamUnits(const Vec3& rot, const Vec3& playerAt) {
    if (g_units != 0) return;
    if (!N::IS_GAMEPLAY_CAM_RENDERING()) return;
    const Vec3 cam = N::GET_GAMEPLAY_CAM_COORD();
    Vec3 d = V3(playerAt.x - cam.x, playerAt.y - cam.y, playerAt.z + 0.4f - cam.z);
    const float len = std::sqrt(Dot(d, d));
    if (!(len > 1e-5f) || !std::isfinite(len)) return;
    d = V3(d.x / len, d.y / len, d.z / len);
    const float dd = Dot(DirFrom(rot, true), d), dr = Dot(DirFrom(rot, false), d);
    if (std::fabs(dd - dr) < 0.4f) return;  // this angle cannot tell them apart
    if (dd > 0.8f && dd > dr) ++g_degVotes;
    if (dr > 0.8f && dr > dd) ++g_radVotes;
    if (g_degVotes >= 12 && g_degVotes > g_radVotes * 4) g_units = 1;
    if (g_radVotes >= 12 && g_radVotes > g_degVotes * 4) g_units = 2;
    if (g_units != 0)
        log::Line("noclip cam units=%s votes_deg=%d votes_rad=%d", g_units == 1 ? "deg" : "rad", g_degVotes, g_radVotes);
}
bool CamIsDegrees() { return g_units == 1; }  // unknown = radians, ALT trainer.hpp:2716-2717 (see g_units)
const char* CamText() { return g_units == 1 ? "deg" : g_units == 2 ? "rad" : "rad?"; }

// ------------------------------------------------------------------ hold / release
// Quelle: MOD samples/trainer/trainer.hpp:2039-2043 (gravity and collision off hold the entity; no freeze)
void Hold(const Ref& e, bool vehicle, bool on) {
    if (vehicle) N::SET_VEHICLE_GRAVITY(e, !on);
    else N::SET_PED_GRAVITY(e, !on);
    N::SET_ENTITY_COLLISION(e, !on, !on, false);
}

// Does another feature keep this entity invincible? Then the landing must not switch it off.
// Idea: KE src/noclip.cpp:124-125. Ids as in MOD trainer.hpp:1386 (player.god) and :1707 (veh.god);
// if Paket D names them differently this finds nothing and D's own interval puts the flag back.
bool GodFeatureOn(const char* id) {
    const Feature* f = FindFeature(id);
    return f && f->kind == Kind::Toggle && f->on && f->blocked.empty();
}

void Release(TickCtx& c, const char* reason) {
    if (!g_s.on) return;
    // Quelle (idea): KE src/noclip.cpp:63 - only touch an entity that still exists.
    const bool exists = N::DOES_ENTITY_EXIST(g_s.entity);
    Vec3 at = g_s.want;
    if (exists) {
        Hold(g_s.entity, g_s.vehicle, false);                  // MOD :2046
        N::SET_ENTITY_VELOCITY(g_s.entity, V3(0, 0, 0));       // KE src/noclip.cpp:69
        // Invincible until landed, 8 s at most. Quelle: KE src/noclip.cpp:88-97, 117-127.
        N::SET_ENTITY_INVINCIBLE(g_s.entity, true);
        const bool pedToo = g_s.vehicle && Valid(c.ped);
        if (pedToo) N::SET_ENTITY_INVINCIBLE(c.ped, true);
        g_land = Landing{};
        g_land.used = true;
        g_land.ent = g_s.entity;
        if (pedToo) g_land.ped = c.ped;
        g_land.startMs = c.nowMs;
        at = N::GET_ENTITY_COORDS(g_s.entity, true);
    }
    log::Line("noclip OFF reason=%s target=%s exists=%d pos=%.1f,%.1f,%.1f secs=%.1f ticks=%lld moves=%lld deferred=%lld "
              "capped=%lld resync=%lld max_step_m=%.2f lift=%.2f",
              reason, g_s.vehicle ? "veh" : "ped", exists ? 1 : 0, at.x, at.y, at.z, (c.nowMs - g_t.startMs) / 1000.0f,
              g_t.ticks, g_t.moves, g_t.deferred, g_t.capped, g_t.resync, static_cast<double>(g_t.maxStep),
              static_cast<double>(g_s.lift));
    g_s = State{};
    g_hud.on = false;
    g_hud.boost = false;
    g_hud.sprint = false;
    g_hud.streamHold = false;
    g_hud.brake = 1.0f;
    g_hud.hintUntilMs = 0;
    g_hud.capped = false;
    g_c.Set("on", 0);
}

// Quelle: KE src/noclip.cpp:117-127 (endLanding)
void LandingTick(TickCtx& c) {
    if (!g_land.used) return;
    const bool exists = N::DOES_ENTITY_EXIST(g_land.ent);
    const std::uint32_t ms = c.nowMs - g_land.startMs;
    const bool airborne = exists && N::IS_ENTITY_IN_AIR(g_land.ent);
    if (airborne && ms < kLandMaxMs) return;
    // Flying again with the same entity: NoClip is on, nothing can hit it; the flag is cleared here anyway
    // after 8 s (collision is off, MOD :2042).
    const bool isPed = Same(g_land.ent, c.ped);
    if (exists && !GodFeatureOn(isPed ? "player.god" : "veh.god")) N::SET_ENTITY_INVINCIBLE(g_land.ent, false);
    if (Valid(g_land.ped) && Same(g_land.ped, c.ped) && !GodFeatureOn("player.god")) N::SET_ENTITY_INVINCIBLE(g_land.ped, false);
    log::Line("noclip landed invincible_ms=%u timeout=%d exists=%d", ms, ms >= kLandMaxMs ? 1 : 0, exists ? 1 : 0);
    g_land = Landing{};
}

// Why NoClip may not run right now, or nullptr. bauplan §5.2 step 0.
const char* Refusal(const TickCtx& c) {
    if (!Caps().noclipAllowed) return "Kern ABI < 1.10 ohne Move-Guard (K1)";  // MOD gta6_profile.cpp:1166-1173
    if (!Valid(c.ped)) return "kein Spieler";
    if (!c.inVehicle && !g_foot) return "zu Fuss gesperrt (settings.noclipfoot=0, K2)";
    return nullptr;
}

// Review 08.12. M2 + M4: extra reasons that only forbid the START (never switch a running NoClip off).
//  - the free camera holds the entity frozen (f_misc.cpp:192-193); frozen + moved every tick hung the game
//    (MOD trainer.hpp:2028-2033). Same check as f_misc.cpp:166 the other way round. [eigene Loesung]
//  - an engine teleport is still running (CH samples/trainer/trainer.hpp:4543-4546): the game wants to put the
//    player on the ground while NoClip would switch collision off. Counter: refused_tp_active.
const char* StartRefusal(const TickCtx& c) {
    if (const char* holder = MoveFrozenBy(c, c.Target())) {
        (void)holder;
        g_c.Add("refused_frozen");
        return "Freie Kamera haelt das Ziel (erst ausschalten)";
    }
    if (TeleportEngineActive()) {
        g_c.Add("refused_tp_active");
        return "Teleport laeuft noch";
    }
    // Kevin 09.12.: kein Start in Zwischensequenz/Gespraechsszene/Werkstatt (siehe SceneNow). Frisch gelesen, damit
    // auch der Start ueber das Menue im selben Tick die Sperre sieht.
    if (SceneNow(c.nowMs)) {
        g_c.Add("refused_scene");
        return kSceneText;
    }
    return nullptr;
}

// Totzone 0.15 und auf -1..1 begrenzt. Quelle: r17-mod trainer.hpp:2708.
float Dead(float v) { return std::fabs(v) < kDeadZone ? 0.0f : Clamp(v, -1.0f, 1.0f); }
// Tastatur oder Pad, nicht beides addiert: der groessere Betrag gewinnt. Quelle: r17-mod trainer.hpp:2663 (Pick).
float Pick(float a, float b) { return std::fabs(a) >= std::fabs(b) ? a : b; }

// Reine Rechnungen der Steuerung (ohne Natives), damit der Selbsttest unten genau diesen Code prueft.
struct Steer {
    float fwd = 0, side = 0, up = 0, padUp = 0;
};
// Quelle: r17-mod trainer.hpp:2708-2711.
Steer MixInput(float stickX, float stickY, float liftGame, float liftDirect, float keyF, float keyS, float keyU) {
    Steer s;
    s.padUp = liftGame;
    if (Dead(s.padUp) == 0.0f) s.padUp = liftDirect;  // :2709
    s.fwd = Pick(keyF, Dead(stickY));
    s.side = Pick(keyS, Dead(stickX));
    s.up = Pick(keyU, Dead(s.padUp));
    return s;
}
// Quelle: r17-mod trainer.hpp:2716-2720. camYawRad wird nur unter 0.3 m genutzt.
// Ich-Perspektive: Kamera hoechstens kFpCamM von der Figur (Kopf ~0,7 m ueber dem Figurpunkt; Kamera hinter der Figur
// steht mehrere Meter weg). [eigene Loesung], Beweis im Log: Zaehler fp_ticks und dir=fp in "noclip steer".
constexpr float kFpCamM = 1.2f;
bool FirstPersonCam(const Vec3& ped, const Vec3& cam) {
    const float dx = cam.x - ped.x, dy = cam.y - ped.y, dz = cam.z - ped.z;
    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    return std::isfinite(d) && d < kFpCamM;
}
float HeadingFrom(const Vec3& me, const Vec3& cam, float camYawRad, float& camLen, bool& fromCam) {
    const float dx = me.x - cam.x, dy = me.y - cam.y;
    camLen = std::sqrt(dx * dx + dy * dy);
    fromCam = std::isfinite(camLen) && camLen > 0.3f;
    return fromCam ? std::atan2(-dx, dy) : camYawRad;
}
// Quelle: r17-mod trainer.hpp:2731-2735. hold bleibt zwischen 300 und 600 wie es war.
float StreamBrake(int streaming, bool& hold) {
    if (streaming > 600) hold = true;
    else if (streaming < 300) hold = false;
    if (hold) return 0.0f;
    if (streaming > 150) return std::max(0.25f, 1.0f - 0.75f * static_cast<float>(streaming - 150) / 450.0f);
    return 1.0f;
}

// [eigene Lösung] Selbsttest beim Laden: shvi_sim hat keinen Spieler, NoclipTick laeuft dort nie. Feste Faelle aus
// dem Vorbild (r17-mod trainer.hpp:2708-2738); ctest erwartet die Zeile "noclip selftest ok" (CMakeLists SIM_ARGS).
void SelfTest() {
    int fail = 0;
    auto near = [](float a, float b) { return std::fabs(a - b) < 1e-3f; };
    auto check = [&](bool ok, const char* what) {
        if (!ok) {
            ++fail;
            log::Line("noclip selftest FAIL %s", what);
        }
    };
    // Stick: vor, seitwaerts, Totzone 0.15
    Steer s = MixInput(0.5f, 0.8f, 0, 0, 0, 0, 0);
    check(near(s.fwd, 0.8f) && near(s.side, 0.5f) && s.up == 0.0f, "stick vor/seite");
    s = MixInput(0.1f, -0.14f, 0, 0, 0, 0, 0);
    check(s.fwd == 0.0f && s.side == 0.0f, "totzone 0.15");
    // Trigger: Spielsteuerung zuerst, ist sie 0, der direkte Leser; RT hoch, LT runter
    s = MixInput(0, 0, 0.6f, 1.0f, 0, 0, 0);
    check(near(s.up, 0.6f), "rt spiel zuerst");
    s = MixInput(0, 0, 0.0f, -0.9f, 0, 0, 0);
    check(near(s.up, -0.9f), "lt direkt wenn spiel 0");
    // Tastatur oder Pad, groesserer Betrag gewinnt, nicht addiert
    s = MixInput(0, 0.5f, 0, 0, 1.0f, 0, 0);
    check(near(s.fwd, 1.0f), "taste schlaegt halben stick");
    s = MixInput(0, -0.9f, 0, 0, 0, 0, -1.0f);
    check(near(s.fwd, -0.9f) && near(s.up, -1.0f), "zurueck + strg runter");
    // Richtung: Kamera suedlich des Fahrzeugs -> vorwaerts = Norden (heading 0), rechts = Osten
    float len = 0;
    bool fromCam = false;
    float h = HeadingFrom(V3(0, 10, 0), V3(0, 0, 0), 2.0f, len, fromCam);
    check(fromCam && near(h, 0.0f) && near(-std::sin(h), 0.0f) && near(std::cos(h), 1.0f), "heading norden");
    h = HeadingFrom(V3(10, 0, 0), V3(0, 0, 0), 2.0f, len, fromCam);
    check(fromCam && near(-std::sin(h), 1.0f), "heading osten");
    h = HeadingFrom(V3(0.1f, 0.1f, 0), V3(0, 0, 0), 2.0f, len, fromCam);
    check(!fromCam && near(h, 2.0f), "unter 0.3 m kamera-gier");
    check(FirstPersonCam(V3(0, 0, 0), V3(0.2f, 0.1f, 0.7f)), "kamera im kopf = ich-perspektive");
    check(!FirstPersonCam(V3(0, 0, 0), V3(0, -4.0f, 1.0f)), "kamera hinter der figur = keine ich-perspektive");
    // Streaming-Bremse
    bool hold = false;
    check(StreamBrake(100, hold) == 1.0f && !hold, "bremse frei");
    check(near(StreamBrake(600, hold), 0.25f) && !hold, "bremse 600");
    check(StreamBrake(601, hold) == 0.0f && hold, "halt ueber 600");
    check(StreamBrake(400, hold) == 0.0f && hold, "halt bleibt bis 300");
    check(near(StreamBrake(299, hold), 1.0f - 0.75f * 149.0f / 450.0f) && !hold, "frei unter 300");
    if (fail == 0) log::Line("noclip selftest ok (steuerung wie r17-mod, 14 faelle)");
    else log::Line("noclip selftest FAILED n=%d", fail);
}

void CountTick(TickCtx& c) {
    ++g_t.ticks;
    g_c.Set("on", 1);
    g_c.Text("target", g_s.vehicle ? "veh" : "ped");
    g_c.Text("cam", CamText());
    g_c.Add("ticks");
    g_c.Add("moves", 0);
    g_c.Add("deferred", 0);
    g_c.Add("capped", 0);
    g_c.Add("resync", 0);
    g_c.Add("boost_ticks", 0);
    g_c.Max("dt_max_ms", static_cast<long long>(c.dt * 1000.0f + 0.5f));
    g_c.Add("dt_clamped", c.dt > 0.1f ? 1 : 0);
    g_c.Max("max_step_cm", 0);
    g_c.Set("lift_cm", static_cast<long long>(std::lround(g_s.lift * 100.0f)));
    g_c.Add("lift_clamped", 0);
    g_c.Set("speed", static_cast<long long>(std::lround(Speed())));
    g_c.Set("maxstep_cm", static_cast<long long>(std::lround(g_maxStep * 100.0f)));
    // Steuerung wie ALT (08.12.): Beweis-Zaehler. [eigene Loesung]
    g_c.Add("sprint_ticks", 0);
    g_c.Add("stream_hold_ticks", 0);
    g_c.Add("stream_brake_ticks", 0);
    g_c.Add("heading_sets", 0);
    g_c.Add("collision_req", 0);
    g_c.Max("streaming_max", g_streaming);
}

void UpdateHud(TickCtx& c, bool boost, bool sprint) {
    g_hud.on = g_s.on;
    g_hud.vehicle = g_s.vehicle;
    g_hud.boost = boost;
    g_hud.sprint = sprint;
    g_hud.streamHold = g_streamHold;
    g_hud.brake = g_brake;
    g_hud.maxSpeed = kMaxSpeed;
    g_hud.capped = g_cappedSeen && c.nowMs - g_cappedMs < 500;
    g_hud.speedIndex = g_speedIdx;
    g_hud.speedCount = static_cast<int>(g_speeds.size());
    g_hud.speed = Speed();
    g_hud.boostFactor = g_boost;
}

}  // namespace

const NoclipHud& NoclipState() { return g_hud; }
bool NoclipSceneBlocked() { return g_sceneOn; }

void NoclipInit() {
    settings::Define("noclip.boost", "4", "NoClip-Boost-Faktor beim Halten (KE noclip.cpp:152: x4), 1-10");
    ParseSpeeds();
    SelfTest();  // [eigene Lösung] prueft die Steuer-Rechnung, ctest erwartet "noclip selftest ok"
    LoadConfig(0);
    g_speedIdx = NearestSpeed(settings::GetFloat("tp.noclipspeed", 10.0f));  // start 10 m/s, bauplan §5.2 step 10

    // tp.noclip never starts switched on (schnittstellen.md §8, Auftrag Paket C). The toggle has no settingKey,
    // so the registry does not load it; an old "tp.noclip 1" in the file is put back to 0.
    if (settings::GetBool("tp.noclip", false)) {
        settings::SetBool("tp.noclip", false);
        log::Line("noclip: tp.noclip=1 in settings ignored, NoClip never starts on its own");
    }

    Feature f;
    f.id = kToggleId;
    f.label = "NoClip";
    f.cat = Category::TeleportNoclip;
    f.status = Status::E;  // experimental until Testplan §8-3 passed (NIT README.md:166-173 blocks its NoClip)
    f.beleg = "Steuerung r17-mod trainer.hpp:2698-2744; MOD trainer.hpp:2028-2077, :654-661; MOD gta6_profile.cpp:1166-1354; "
              "KE noclip.cpp:117-127, game.cpp:656-675";
    // Belegung, die Kevin im Menue sieht (Kevin 08.12.: Steuerung wie im alten Trainer, r17-mod trainer.hpp:2698-2722).
    f.desc = "Stick/WASD: vor, zurück, seitwärts zur Kamera · RT/Leertaste hoch · LT/Strg runter · Sprint/Umschalt ×2 · "
             "B halten Boost · Steuerkreuz links/rechts Tempo, hoch Start · max 60 m/s";
    f.kind = Kind::Toggle;
    f.needsCoreK1 = true;
    f.needs = {"SET_PED_GRAVITY", "SET_VEHICLE_GRAVITY", "SET_ENTITY_COLLISION", "SET_ENTITY_COORDS", "GET_ENTITY_COORDS",
               "GET_GAMEPLAY_CAM_ROT", "SET_ENTITY_VELOCITY", "SET_ENTITY_INVINCIBLE", "IS_ENTITY_IN_AIR", "DOES_ENTITY_EXIST",
               "IS_ENTITY_DEAD", "GET_ENTITY_HEADING", "FREEZE_ENTITY_POSITION"};
    f.run = [](TickCtx& c, Feature& self) {
        if (!self.on) return true;  // switching off is always allowed; NoclipTick gives the entity back
        LoadConfig(c.nowMs);
        const char* why = Refusal(c);
        if (!why && !g_s.on) why = StartRefusal(c);
        if (why) {
            self.on = false;
            self.readback = why;
            g_c.Add("refused");
            log::Line("noclip refused reason=%s abi=%u.%u", why, Caps().abiMajor, Caps().abiMinor);
            return false;
        }
        return true;
    };
    RegisterFeature(std::move(f));

    Feature s;
    s.id = kSpeedId;
    s.label = "NoClip-Tempo (m/s)";
    s.cat = Category::TeleportNoclip;
    s.status = Status::E;
    s.beleg = "bauplan 5.2 Z.10 (Stufen = eigene Loesung, analyse-team2 4); Wert = Stufen-Index 0..n-1";
    s.kind = Kind::Choice;  // no settingKey: tp.noclipspeed keeps m/s (old name), the registry would store the index
    for (float v : g_speeds) {
        char b[24];
        std::snprintf(b, sizeof(b), "%g", static_cast<double>(v));
        s.options.emplace_back(b);
    }
    s.imin = 0;
    s.imax = static_cast<int>(g_speeds.size()) - 1;
    s.i = g_speedIdx;
    s.run = [](TickCtx&, Feature& self) {
        SetSpeedIndex(self.i, true);
        char b[32];
        std::snprintf(b, sizeof(b), "%g m/s", static_cast<double>(Speed()));
        self.readback = b;
        return true;
    };
    RegisterFeature(std::move(s));

    g_hud.speedIndex = g_speedIdx;
    g_hud.speedCount = static_cast<int>(g_speeds.size());
    g_hud.speed = Speed();
    log::Line("noclip init speeds=%zu start=%g m/s maxstep=%.2f boost=%.1f foot=%d allowed=%d", g_speeds.size(),
              static_cast<double>(Speed()), static_cast<double>(g_maxStep), static_cast<double>(g_boost), g_foot ? 1 : 0,
              Caps().noclipAllowed ? 1 : 0);
}

void NoclipTick(TickCtx& c) {
    if (!Valid(c.ped)) return;  // Quelle: MOD trainer.hpp:318 - nothing without a player ped (loading)
    Feature* f = FindFeature(kToggleId);
    if (!f) return;
    LandingTick(c);
    SceneUpdate(c.nowMs);  // Kevin 09.12.: Szenen-Sperre, jeden Tick (auch wenn NoClip aus ist, fuer input.cpp)

    // noclip.toggle (design.md §2.6: 4x d-pad down / F11). Paket B only sets the action, this module switches.
    const ActionState& tg = c.actions[Action::NoclipToggle];
    if (tg.pressed && !c.uiHidden) ActivateFeature(*f, c, f->on ? "off" : "on", InputSrcName(tg.src));

    // ---- step 0: may it run? (K1, K2, blocked natives, death)
    const char* offReason = f->on ? nullptr : "toggle";
    if (f->on) {
        if (c.nowMs - g_cfgMs >= 1000) LoadConfig(c.nowMs);
        const char* why = !f->blocked.empty() ? f->blocked.c_str() : Refusal(c);
        if (!why && !g_s.on) why = StartRefusal(c);  // M2/M4: only the start, see StartRefusal
        if (!why && g_s.on && N::IS_ENTITY_DEAD(c.ped)) why = "Spieler tot";  // Quelle: KE src/noclip.cpp:226
        // Kevin 09.12.: Szene uebernimmt (Skript-Kamera >= 500 ms) -> aus, das Spiel bekommt Spieler/Fahrzeug zurueck
        // (Schwerkraft + Kollision an, Landeschutz wie beim normalen Ausschalten). Zaehler: scene_off.
        if (!why && g_s.on && g_sceneOn && c.nowMs - g_sceneSinceMs >= kSceneOffMs) {
            why = kSceneText;
            g_c.Add("scene_off");
        }
        // Old entity gone (new game, reload): do not grab the new one on our own. [eigene Loesung], counter: OFF line.
        if (!why && g_s.on && !Same(c.Target(), g_s.entity) && !N::DOES_ENTITY_EXIST(g_s.entity)) why = "Ziel weg";
        if (why) {
            f->on = false;
            offReason = why;
            if (!g_s.on) {  // blocked feature that was set to "on" (ActivateFeature sets it before the block check)
                g_c.Add("refused");
                log::Line("noclip refused reason=%s", why);
            }
        }
    }

    // ---- step 2: switched off, or got in or out of a vehicle. Quelle: MOD :2045-2049
    const Ref t = c.Target();
    if (!f->on || (g_s.on && !Same(t, g_s.entity))) {
        Release(c, f->on ? "Ziel gewechselt" : offReason);
        if (!f->on) return;
    }

    // ---- step 3: switch on. Quelle: MOD :2050-2056
    const Vec3 at = N::GET_ENTITY_COORDS(t, true);
    if (!Finite(at)) return;
    if (!g_s.on) {
        g_s = State{};
        g_s.on = true;
        g_s.entity = t;
        g_s.vehicle = c.inVehicle;
        g_s.want = at;
        g_s.prevAt = at;
        // Review 08.12. M2 [eigene Loesung]: lift a freeze another module may hold on this entity (the car a spawn job
        // holds, f_spawn.cpp:322, has no state to ask) before anything moves it - controlled, like f_misc.cpp:157-161.
        // The first move comes on a later tick (return below). Counter: "unfreeze" in "ut: move".
        MoveUnfreeze(t);
        Hold(t, c.inVehicle, true);
        // [eigene Loesung] stop the entity once, so it does not drift on with gravity and collision off and the
        // check in step 4 stays meaningful. Baustein: SET_ENTITY_VELOCITY(e, 0), KE src/noclip.cpp:69.
        N::SET_ENTITY_VELOCITY(t, V3(0, 0, 0));
        g_t = Totals{};
        g_t.startMs = c.nowMs;
        g_cappedSeen = false;
        TeleportRememberBack(at, N::GET_ENTITY_HEADING(t));  // design.md §5.1
        log::Line("noclip ON target=%s pos=%.1f,%.1f,%.1f speed=%g maxstep=%.2f boost=%.1f cam=%s", c.inVehicle ? "veh" : "ped",
                  at.x, at.y, at.z, static_cast<double>(Speed()), static_cast<double>(g_maxStep), static_cast<double>(g_boost),
                  CamText());
        // Einmal beim Einschalten unverwundbar. Quelle: r17-mod trainer.hpp:2695 (SET_ENTITY_INVINCIBLE(t, true)).
        // Geloest wird es beim Ausschalten ueber die Landung (Release/LandingTick, KE noclip.cpp:117-127), wie ALT
        // :2664-2670 + :2643-2651 (8 s Fallschutz). FREEZE aus ALT :2694 wird NICHT uebernommen (Kopfkommentar "Never").
        N::SET_ENTITY_INVINCIBLE(t, true);
        g_opt.camCoord = Have("GET_GAMEPLAY_CAM_COORD");
        g_opt.streaming = Have("GET_NUMBER_OF_STREAMING_REQUESTS");
        g_opt.collision = Have("REQUEST_COLLISION_AT_COORD");
        g_opt.heading = Have("SET_ENTITY_HEADING");
        g_streaming = -1;
        g_streamSeen = false;
        g_streamHold = false;
        g_brake = 1.0f;
        g_steerLogSeen = false;
        g_hud.hintUntilMs = c.nowMs + 6000;  // [eigene Loesung, Design] Pille zeigt 6 s die Belegung
        log::Line("noclip controls: stick=vor/zurueck/seitwaerts (flach zur Kamera) RT=hoch LT=runter sprint/shift=x2 B=boost "
                  "max=%.0f m/s opt cam_coord=%d streaming=%d collision=%d heading=%d",
                  static_cast<double>(kMaxSpeed), g_opt.camCoord ? 1 : 0, g_opt.streaming ? 1 : 0, g_opt.collision ? 1 : 0,
                  g_opt.heading ? 1 : 0);
        CountTick(c);
        UpdateHud(c, false, false);
        return;  // M2: nothing is moved in the tick that took the entity
    }
    CountTick(c);

    // ---- step 4: did the last move arrive? Quelle: MOD :2057-2065
    {
        const float dx = at.x - g_s.want.x, dy = at.y - g_s.want.y, dz = at.z - g_s.want.z;
        const bool closeBy = dx * dx + dy * dy < 0.25f && std::fabs(dz) < 2.0f;
        if (g_s.moved) {
            g_s.moved = false;
            // [eigene Loesung] MOD takes every difference below 2 m in height as "lift". With up/down keys and
            // steps up to noclip.maxstep a move that was left out can look like that. So: if the entity did not
            // move at all since the last tick although the step was clear, the move was left out. Counter: deferred.
            const float mx = at.x - g_s.prevAt.x, my = at.y - g_s.prevAt.y, mz = at.z - g_s.prevAt.z;
            const bool stayed = g_s.lastStep > 0.05f && mx * mx + my * my + mz * mz < 0.0004f;
            if (closeBy && !stayed) {
                g_s.lift += dz;  // held in place, so the difference is what the last move added (MOD :2061)
                // Review 08.12. M1 [eigene Loesung]: lift may never be larger than the jump cap, otherwise a wrong
                // lift moves the entity further per tick than noclip.maxstep allows (K4). A real lift is about
                // 0.55 m (vehicle) or 1 m (ped), MOD :2028-2030. Counter: lift_clamped.
                if (std::fabs(g_s.lift) > g_maxStep) {
                    g_s.lift = Clamp(g_s.lift, -g_maxStep, g_maxStep);
                    g_s.want = at;  // and go on from the real position, so the rest of the error cannot pile up in want
                    g_c.Add("lift_clamped");
                }
            } else {
                // M1: the entity DID move, but ended 2 m or more off in height -> the measured lift cannot be
                // trusted any more: measure it again from zero, as at switch-on. (Not when it simply stayed: then
                // the move was left out and lift is still right.) Counter: lift_clamped.
                if (!stayed && std::fabs(dz) >= 2.0f && g_s.lift != 0.0f) {
                    g_s.lift = 0.0f;
                    g_c.Add("lift_clamped");
                }
                g_s.want = at;   // the core left the move out (an update job was pending): go on from here (MOD :2063)
                ++g_t.deferred;
                g_c.Add("deferred");
                MoveNoteDeferred(MoveBy::Noclip);
            }
        } else if (!closeBy) {
            // [eigene Loesung] not moved by us, but the entity is somewhere else (teleport, a move the core made
            // later, physics): go on from the real position, so the next step is never larger than the cap.
            // Baustein: the same test and the same answer as MOD :2059-2063. Counter: resync.
            g_s.want = at;
            ++g_t.resync;
            g_c.Add("resync");
        }
    }
    g_s.prevAt = at;

    // ---- step 5: input (actions.h, filled by Paket B). bauplan §4.5 rule 1: only with the menu closed.
    const bool inputOk = !c.menuOpen && !c.uiHidden;
    float fwd = 0, side = 0, up = 0;
    float padX = 0, padY = 0, padUp = 0, liftGame = 0, liftDirect = 0, keyF = 0, keyS = 0, keyU = 0;
    bool boost = false, sprint = false;
    if (inputOk) {
        // speed steps (design.md §2.6: d-pad left/right, up = back to the start value 10 m/s)
        if (c.actions[Action::NoclipSpeedUp].pressed) SetSpeedIndex(g_speedIdx + 1, true);
        if (c.actions[Action::NoclipSpeedDown].pressed) SetSpeedIndex(g_speedIdx - 1, true);
        if (c.actions[Action::NoclipSpeedReset].pressed) SetSpeedIndex(NearestSpeed(10.0f), true);

        // Steuerung wie im alten Trainer (Kevin 08.12.). Quelle: r17-mod trainer.hpp:2698-2711.
        const ActionState& st = c.actions[Action::NoclipStick];    // Spielsteuerung MOVE_LR / -MOVE_UD (:2703-2704)
        const ActionState& ks = c.actions[Action::NoclipKeys];     // W/S, A/D (trainer_main.cpp:438-439)
        const ActionState& lf = c.actions[Action::NoclipLift];     // RT - LT: x Spiel (:2705), y direkter Leser (:2709)
        const ActionState& lk = c.actions[Action::NoclipLiftKeys]; // Leertaste/E - Strg/Q (trainer_main.cpp:440-441)
        padX = st.x;
        padY = st.y;
        liftGame = lf.x;
        liftDirect = lf.y;
        keyF = ks.y;
        keyS = ks.x;
        keyU = lk.x;
        // RT straight up, LT straight down (world height); keyboard or pad, not both added - :2708-2711
        const Steer s = MixInput(padX, padY, liftGame, liftDirect, keyF, keyS, keyU);
        padUp = s.padUp;
        fwd = s.fwd;
        side = s.side;
        up = s.up;
        sprint = c.actions[Action::NoclipSprint].down;  // Sprint oder Umschalt = x2, :2707 + :2722
        boost = c.actions[Action::NoclipBoost].down;    // B/Kreis halten (bisherige Belegung), KE src/noclip.cpp:152
    }
    UpdateHud(c, boost, sprint);
    const bool idle = fwd == 0.0f && side == 0.0f && up == 0.0f;
    if (idle && g_units != 0) return;  // not steering: nothing is written (r17-mod trainer.hpp:2712; MOD :2068)

    // ---- step 7: direction. Quelle: r17-mod trainer.hpp:2713-2720.
    // The camera rotation is read even without input while its unit is unknown (getters only), so the unit is
    // usually measured before the first move (KE src/game.cpp:656-675). It is only needed for the close-up case.
    const Vec3 rot = N::GET_GAMEPLAY_CAM_ROT(2);
    if (!Finite(rot)) return;
    if (g_units == 0) LearnCamUnits(rot, g_s.vehicle ? N::GET_ENTITY_COORDS(c.ped, true) : at);
    if (idle) return;  // not steering: nothing is written (r17-mod trainer.hpp:2712)
    // Where the camera looks, flat: from the camera to the player (third person). Close up (first person) the camera's
    // yaw instead. Quelle: r17-mod trainer.hpp:2713-2720 (heading in radians, 0 = north, forward = (-sin h, cos h)).
    const Vec3 cam = g_opt.camCoord ? N::GET_GAMEPLAY_CAM_COORD() : at;
    float camLen = 0;
    bool fromCam = false;
    // Kevin 10.12.: Ich-Perspektive (F7) im NoClip verbuggt. Die Kamera sitzt dann im Kopf der Figur, nicht dahinter;
    // "Kamera -> Fahrzeug" zeigt seitlich/rueckwaerts, und SET_ENTITY_HEADING dreht das Auto bei jedem Lenk-Tick weiter.
    // Dann wie vMenu die Blickrichtung der Kamera nehmen (vMenu f601fd3 NoClip.cs:350-357; Drehweg hier schon da:
    // r17-mod trainer.hpp:2716-2720). [eigene Loesung] nur die Erkennung: Kamera naeher als kFpCamM an der Figur.
    const Vec3 pedAt = g_s.vehicle ? N::GET_ENTITY_COORDS(c.ped, true) : at;
    const bool firstPerson = g_opt.camCoord && FirstPersonCam(pedAt, cam);
    if (firstPerson) g_c.Add("fp_ticks");
    const float yawRad = rot.z * (CamIsDegrees() ? 0.01745329252f : 1.0f);
    const float heading = firstPerson ? yawRad : HeadingFrom(at, cam, yawRad, camLen, fromCam);
    if (!std::isfinite(heading)) return;
    const Vec3 fdir = V3(-std::sin(heading), std::cos(heading), 0.0f);
    const Vec3 rdir = V3(std::cos(heading), std::sin(heading), 0.0f);

    // ---- step 6: speed. Quelle: r17-mod trainer.hpp:2721-2737.
    // At most 60 m/s, sprint (or Shift) doubles (:2721-2722). B-Boost (noclip.boost) bleibt als Faktor darauf, die
    // 60 m/s gelten auch dann.
    float speed = std::min(kMaxSpeed, Speed() * (sprint ? 2.0f : 1.0f) * (boost ? g_boost : 1.0f));
    // Streaming-Bremse, 4 Lesungen pro Sekunde, ueber 600 anhalten, unter 300 frei, ab 150 bremsen. Quelle:
    // r17-mod trainer.hpp:2723-2736 (dort [eigene Loesung] aus den Absturzlogs 26.11.-01.12.: 856-1688 offene Anfragen).
    if (!g_streamSeen || c.nowMs - g_streamMs >= 250) {
        g_streamSeen = true;
        g_streamMs = c.nowMs;
        g_streaming = g_opt.streaming ? static_cast<int>(N::GET_NUMBER_OF_STREAMING_REQUESTS()) : -1;
    }
    g_brake = StreamBrake(g_streaming, g_streamHold);
    speed *= g_brake;
    if (g_streamHold) g_c.Add("stream_hold_ticks");
    else if (g_brake < 1.0f) g_c.Add("stream_brake_ticks");
    if (sprint) g_c.Add("sprint_ticks");
    UpdateHud(c, boost, sprint);
    // Step = speed x min(dt, 0.1). Quelle: r17-mod trainer.hpp:2737 (= MOD :2067).
    const float v = speed * std::min(c.dt, 0.1f);
    Vec3 d = V3((fdir.x * fwd + rdir.x * side) * v, (fdir.y * fwd + rdir.y * side) * v, up * v);  // :2738
    float len = std::sqrt(Dot(d, d));
    // Once per second while steering, as r17-mod trainer.hpp:2745-2753 (keys, pad, triggers, direction, streaming,
    // brake, speed). Written before the early return, so a stop of the streaming brake shows too.
    if (!g_steerLogSeen || c.nowMs - g_steerLogMs >= 1000) {
        g_steerLogSeen = true;
        g_steerLogMs = c.nowMs;
        log::Line("noclip steer keys=%.0f/%.0f/%.0f pad=%.2f/%.2f/%.2f lift_game=%.2f lift_direct=%.2f sprint=%d boost=%d "
                  "fwd=%.2f side=%.2f up=%.2f cam_to_player_m=%.1f heading_rad=%.2f dir=%s cam_rot=%.2f,%.2f,%.2f "
                  "at=%.1f,%.1f,%.1f streaming=%d hold=%d brake=%.2f speed=%.1f step_m=%.3f",
                  static_cast<double>(keyF), static_cast<double>(keyS), static_cast<double>(keyU), static_cast<double>(padX),
                  static_cast<double>(padY), static_cast<double>(padUp), static_cast<double>(liftGame),
                  static_cast<double>(liftDirect), sprint ? 1 : 0, boost ? 1 : 0, static_cast<double>(fwd),
                  static_cast<double>(side), static_cast<double>(up), static_cast<double>(camLen),
                  static_cast<double>(heading), firstPerson ? "fp" : fromCam ? "cam" : "rot", static_cast<double>(rot.x),
                  static_cast<double>(rot.y), static_cast<double>(rot.z), static_cast<double>(at.x),
                  static_cast<double>(at.y), static_cast<double>(at.z), g_streaming, g_streamHold ? 1 : 0,
                  static_cast<double>(g_brake), static_cast<double>(speed), static_cast<double>(len));
    }
    // Streaming-Bremse haelt an (speed 0) oder Schritt zu klein: nichts schreiben. ALT schreibt dann dieselbe Stelle
    // erneut (:2739); wir lassen den Aufruf weg wie MOD :2068 ("no input -> call nothing").
    if (!std::isfinite(len) || len < 1e-4f) return;
    // [eigene Loesung] jump cap (Kevin K4): never more than noclip.maxstep metres in one tick. Counter: capped.
    if (len > g_maxStep) {
        const float k = g_maxStep / len;
        d = V3(d.x * k, d.y * k, d.z * k);
        len = g_maxStep;
        ++g_t.capped;
        g_c.Add("capped");
        g_cappedMs = c.nowMs;
        g_cappedSeen = true;
    }

    // ---- step 8: move. Quelle: MOD :2073-2075
    g_s.want = V3(g_s.want.x + d.x, g_s.want.y + d.y, g_s.want.z + d.z);
    MoveTo(t, V3(g_s.want.x, g_s.want.y, g_s.want.z - g_s.lift), MoveBy::Noclip);
    g_s.moved = true;
    g_s.lastStep = len;
    ++g_t.moves;
    if (len > g_t.maxStep) g_t.maxStep = len;
    g_c.Add("moves");
    g_c.Max("max_step_cm", static_cast<long long>(std::lround(len * 100.0f)));
    if (boost) g_c.Add("boost_ticks");

    // Kevin 03.12.: while moving, the vehicle turns to where the camera looks. Quelle: r17-mod trainer.hpp:2740-2743;
    // dort belegt mit vMenu (github.com/TomGrobbe/vMenu f601fd3, src/Legacy/Client/vMenu.Legacy.NoClip/NoClip.cs:356,
    // "Follow Cam": SetEntityHeading to the camera). Radians in this build (MOD trainer.hpp:2026: getter and setter
    // radians). Only in a vehicle: on foot no new per-frame write (ALT :2742).
    if (g_s.vehicle && g_opt.heading) {
        N::SET_ENTITY_HEADING(t, heading);
        g_c.Add("heading_sets");
    }
    // Collision at the target, every steering tick. Quelle: r17-mod trainer.hpp:2744 (El1xr jump.rs, every tick).
    if (g_opt.collision) {
        N::REQUEST_COLLISION_AT_COORD(g_s.want);
        g_c.Add("collision_req");
    }
}

}  // namespace ut
