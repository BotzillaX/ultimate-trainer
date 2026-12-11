// Ultimate Trainer - input (owner: Paket B). GPL-3.0-or-later, see LICENSE.
//
// One input source for every pad: the game's own control actions (IS_CONTROL_PRESSED / GET_CONTROL_NORMAL,
// group 0 and 2), plus the keyboard from the host's keyboard_register callback (bauplan §4.1, design.md §2).
// Which button does what = board\design.md. Technique = bauplan §4. Interface = actions.h / context.h.
//
// Order per tick (design.md §2.4, Beleg enVI scripthook-vi samples/trainer/trainer.hpp:1363 "Read ... before
// DISABLE (IS_CONTROL_PRESSED goes false after)"; viper controls.rs:133-134 "it reads as up"):
//   1. read every control  2. decide (menu, NoClip gestures, boost guard)  3. disable for the game.
// DISABLE_CONTROL_ACTION only holds for one input update -> every tick (viper controls.rs:125-128).
//
// Marks: [Beleg] source named · [Vermutung] unproven, logged so Kevin's test shows it · [eigene Lösung] built
// from proven parts, no repo had it · [Design] free choice (Kevin allowed creativity in operation/look).
//
// Control hashes = joaat("INPUT_...") (MOD src/games/gta6/vi_ui_adapters.h:18-20). Candidate tags:
//   [S]  name passed by the shipped VI scripts: MOD nativedb/db/1794606036/names/script_hashes.tsv
//   [E]  enVI scripthook-vi samples/trainer/trainer.hpp:1374-1428 (its pad reader)
//   [A]  MOD src/games/gta6/vi_ui_adapters.h:30-35 (kMenuControls)
//   [OT] old trainer.asi (REA, fragen.md 10:50): MOVE_LR/UD, SCRIPT_RT/LT, SPRINT
//   [G5] GTA V name only, NOT seen in VI -> [Vermutung], the input probe (debug.inputprobe=1) settles it.
// The lists per button are settings (input.pad.<button>), so the probe result can be set without a rebuild.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "f_noclip.h"  // NoclipSceneBlocked(): Kevin 09.12. keine NoClip-Tipps in Szenen/Werkstatt
#include "features.h"
#include "input.h"
#include "log.h"
#include "modules.h"
#include "pad_direct.h"
#include "settings.h"

#include <shvi/natives_full.hpp>
#include <shvi/shvi.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

// Quelle: MOD src/core/joaat.h:20-38 (RAGE atStringHash, pinned against the VI binary), GPL-3.
constexpr std::uint32_t Joaat(std::string_view s) {
    std::uint32_t h = 0;
    for (char c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        else if (c == '\\') c = '/';
        h += static_cast<std::uint8_t>(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
static_assert(Joaat("INPUT_MOVE_LR") == 0x4D8FB4C1u, "MOD vi_ui_adapters.h:37");
static_assert(Joaat("INPUT_SCRIPT_RT") == 0x26E9CD17u, "script_hashes.tsv input_script_rt");
static_assert(Joaat("INPUT_SCRIPT_PAD_DOWN") == 0xB1DA5574u, "script_hashes.tsv input_script_pad_down");
// NoClip: dieselben Hashes wie der alte Trainer (r17-mod trainer.hpp:2699 kLT, kSprint).
static_assert(Joaat("INPUT_SCRIPT_LT") == 0x2B314A1Eu, "r17-mod trainer.hpp:2699 kLT");
static_assert(Joaat("INPUT_SPRINT") == 0x8FFC75D6u, "r17-mod trainer.hpp:2699 kSprint");
static_assert(Joaat("INPUT_SCRIPT_RRIGHT") == 0x22A3B800u, "script_hashes.tsv input_script_rright");
static_assert(Joaat("INPUT_FRONTEND_PAUSE") == 0xD82E0BD2u, "script_hashes.tsv input_frontend_pause");
static_assert(Joaat("INPUT_MAP") == 0xE31C6A41u, "script_hashes.tsv input_map");

// ------------------------------------------------------------------ logical buttons
enum Btn : int { kDUp, kDDown, kDLeft, kDRight, kA, kB, kX, kY, kLB, kRB, kLT, kRT, kL3, kR3, kPause, kMap, kBtnCount };
constexpr int kDigitalLast = kR3;  // DUp..R3 = the buttons we may block; Pause/Map never (design.md §2.4)

struct BtnDef {
    const char* key;       // settings key input.pad.<key>
    const char* label;     // log name
    const char* read;      // default candidates we READ (comma list of INPUT_ names or 0xHEX)
    const char* block;     // extra game actions DISABLED together with this button (design.md §1.1 game use)
    bool analog;
};
// read lists: SCRIPT_* first (generic per-button actions, [S]/[G5]), then FRONTEND_* ([E]/[A]).
// block lists: the game actions on that button per quelle-steuerung-ps5.md, names [S] where the scripts use them.
const BtnDef kBtn[kBtnCount] = {
    {"dup", "dpad_up", "INPUT_SCRIPT_PAD_UP,INPUT_FRONTEND_UP", "INPUT_PHONE", false},                         // [G5][E,A]; PHONE [S,A]
    {"ddown", "dpad_down", "INPUT_SCRIPT_PAD_DOWN,INPUT_FRONTEND_DOWN", "INPUT_REVEAL_HUD,INPUT_SELECT_RADAR_MODE", false},  // [S,E][E,A]; [S]
    {"dleft", "dpad_left", "INPUT_SCRIPT_PAD_LEFT,INPUT_FRONTEND_LEFT", "", false},                           // [S][S,A]
    {"dright", "dpad_right", "INPUT_SCRIPT_PAD_RIGHT,INPUT_FRONTEND_RIGHT", "INPUT_DETONATE", false},          // [S][S,A]; [S]
    {"a", "a_cross", "INPUT_SCRIPT_RDOWN,INPUT_FRONTEND_ACCEPT",
     "INPUT_JUMP,INPUT_VEH_HANDBRAKE,INPUT_PARACHUTE_DEPLOY,INPUT_MELEE_BLOCK,INPUT_VEH_PUSHBIKE_SPRINT", false},  // [S,E][E,A]; all [S]
    {"b", "b_circle", "INPUT_SCRIPT_RRIGHT,INPUT_FRONTEND_CANCEL", "INPUT_DUCK", false},                      // [S,E][S,E,A]; [S]
    {"x", "x_square", "INPUT_SCRIPT_RLEFT,INPUT_FRONTEND_X", "INPUT_MELEE_ATTACK,INPUT_MELEE_ATTACK_LIGHT", false},  // [G5][G5]; [S]
    {"y", "y_triangle", "INPUT_SCRIPT_RUP,INPUT_FRONTEND_Y", "INPUT_ENTER,INPUT_VEH_EXIT,INPUT_PARACHUTE_DETACH", false},  // [S][G5]; [S]
    {"lb", "lb_l1", "INPUT_SCRIPT_LB,INPUT_FRONTEND_LB", "", false},                                         // [S][G5]
    {"rb", "rb_r1", "INPUT_SCRIPT_RB,INPUT_FRONTEND_RB", "INPUT_VEH_ATTACK", false},                         // [S][G5]; [S]
    {"lt", "lt_l2", "INPUT_SCRIPT_LT", "", true},                                                           // [S,OT]
    {"rt", "rt_r2", "INPUT_SCRIPT_RT", "", true},                                                           // [S,OT]
    {"l3", "l3", "INPUT_SCRIPT_LS", "INPUT_SPRINT,INPUT_VEH_HORN", false},                                   // [G5]; [S,OT]
    {"r3", "r3", "INPUT_SCRIPT_RS", "INPUT_LOOK_BEHIND", false},                                              // [S]; [S]
    {"pause", "pause", "INPUT_FRONTEND_PAUSE,INPUT_FRONTEND_PAUSE_ALTERNATE", "", false},                     // [S,E][S]
    {"map", "map", "INPUT_MAP", "", false},                                                                  // [S]
};
// Sticks/triggers the game drives with (blocked only during NoClip or with ui.walk_open=0, design.md §2.4/§2.6).
const char* const kAnalogBlock =
    "INPUT_MOVE_LR,INPUT_MOVE_UD,INPUT_VEH_MOVE_LR,INPUT_VEH_MOVE_UD,INPUT_SCRIPT_LT,INPUT_SCRIPT_RT,INPUT_AIM,INPUT_ATTACK,"
    "INPUT_VEH_ACCELERATE,INPUT_VEH_BRAKE,INPUT_VEH_CAR_ACCELERATE,INPUT_VEH_CAR_BRAKE";  // all [S]
const std::uint32_t kMoveLR = Joaat("INPUT_MOVE_LR"), kMoveUD = Joaat("INPUT_MOVE_UD");  // [S,OT]
// Sprint für NoClip x2. Hash wie im alten Trainer (Quelle: r17-mod trainer.hpp:2699 kSprint = 0x8FFC75D6).
const std::uint32_t kSprint = 0x8FFC75D6u;  // [OT]
// veh.boost.blocklight: [G5] GTA V name of the headlight action, not seen in VI scripts -> [Vermutung].
const std::uint32_t kHeadlight = Joaat("INPUT_VEH_HEADLIGHT");

// Probe list (bauplan §4.3): every candidate we know of, logged per press with debug.inputprobe=1.
const char* const kProbeNames[] = {
    // d-pad
    "INPUT_SCRIPT_PAD_UP", "INPUT_SCRIPT_PAD_DOWN", "INPUT_SCRIPT_PAD_LEFT", "INPUT_SCRIPT_PAD_RIGHT", "INPUT_FRONTEND_UP",
    "INPUT_FRONTEND_DOWN", "INPUT_FRONTEND_LEFT", "INPUT_FRONTEND_RIGHT", "INPUT_FRONTEND_NAV_UP", "INPUT_FRONTEND_NAV_DOWN",
    "INPUT_GAME_MENU_UP", "INPUT_GAME_MENU_DOWN", "INPUT_GAME_MENU_LEFT", "INPUT_GAME_MENU_RIGHT", "INPUT_PHONE",
    "INPUT_CELLPHONE_UP", "INPUT_CELLPHONE_DOWN", "INPUT_REVEAL_HUD", "INPUT_SELECT_RADAR_MODE", "INPUT_DETONATE",
    "INPUT_VEH_RADIO_WHEEL", "INPUT_RADIO_WHEEL", "INPUT_CHARACTER_WHEEL",
    // face buttons
    "INPUT_SCRIPT_RDOWN", "INPUT_SCRIPT_RRIGHT", "INPUT_SCRIPT_RLEFT", "INPUT_SCRIPT_RUP", "INPUT_FRONTEND_ACCEPT",
    "INPUT_FRONTEND_CANCEL", "INPUT_FRONTEND_RDOWN", "INPUT_FRONTEND_RRIGHT", "INPUT_FRONTEND_RLEFT", "INPUT_FRONTEND_RUP",
    "INPUT_FRONTEND_X", "INPUT_FRONTEND_Y", "INPUT_GAME_MENU_ACCEPT", "INPUT_GAME_MENU_CANCEL", "INPUT_GAME_MENU_OPTION",
    "INPUT_GAME_MENU_EXTRA_OPTION", "INPUT_CONTEXT_A", "INPUT_CONTEXT_B", "INPUT_CONTEXT_X", "INPUT_CONTEXT_Y", "INPUT_JUMP",
    "INPUT_DUCK", "INPUT_ENTER", "INPUT_VEH_EXIT", "INPUT_VEH_HANDBRAKE", "INPUT_VEH_HEADLIGHT", "INPUT_MELEE_ATTACK",
    // shoulders / triggers / sticks
    "INPUT_SCRIPT_LB", "INPUT_SCRIPT_RB", "INPUT_FRONTEND_LB", "INPUT_FRONTEND_RB", "INPUT_GAME_MENU_TAB_LEFT",
    "INPUT_GAME_MENU_TAB_RIGHT", "INPUT_COVER", "INPUT_SELECT_WEAPON", "INPUT_VEH_ATTACK", "INPUT_SCRIPT_LT", "INPUT_SCRIPT_RT",
    "INPUT_FRONTEND_LT", "INPUT_FRONTEND_RT", "INPUT_AIM", "INPUT_ATTACK", "INPUT_VEH_ACCELERATE", "INPUT_VEH_BRAKE",
    "INPUT_CONTEXT_LT", "INPUT_CONTEXT_RT", "INPUT_SCRIPT_LS", "INPUT_SCRIPT_RS", "INPUT_SPRINT", "INPUT_VEH_HORN",
    "INPUT_LOOK_BEHIND", "INPUT_GAME_MENU_LS", "INPUT_GAME_MENU_RS",
    // pause / map
    "INPUT_FRONTEND_PAUSE", "INPUT_FRONTEND_PAUSE_ALTERNATE", "INPUT_MAP", "INPUT_FRONTEND_SELECT",
};
constexpr std::size_t kProbeCount = sizeof(kProbeNames) / sizeof(kProbeNames[0]);

// ------------------------------------------------------------------ keyboard (window thread -> queue)
// Quelle (Idee): MOD sdk/include/shvi/ui.hpp:589-614 InputQueue (mutex, bounded queue, drained by the script).
struct KeyEvent {
    std::uint32_t vk;
    bool down;
};
std::mutex g_kMu;
std::deque<KeyEvent> g_kQueue;
std::array<std::atomic<bool>, 256> g_kDown{};  // held now (window thread writes)
std::atomic<int> g_numLock{-1};                // -1 unknown, 0 off, 1 on

// ------------------------------------------------------------------ fiber state
struct BtnState {
    std::vector<std::uint32_t> read;   // parsed candidate hashes
    std::vector<std::string> readNames;
    std::vector<std::uint32_t> block;  // extra disables
    std::string lastSpec;              // settings text the lists came from
    bool down = false, prev = false, pressed = false, released = false;
    float value = 0.0f;
    // Trigger getrennt nach Quelle, für den NoClip-Aufzug: erst die Spielsteuerung, ist sie 0, der direkte Pad-Leser
    // (Quelle: r17-mod trainer.hpp:2705, :2709). value oben bleibt das Maximum beider (Menü, Geste, Boost-Sperre).
    float gameValue = 0.0f, directValue = 0.0f;
    std::uint32_t downAt = 0;
    bool rawPressed = false;  // pressed before the lock check (for the boost counters)
    bool locked = false;  // held through a close / gap / unhide: blocked for the game, no actions until released + 2 ticks
    int relTicks = 0;
    int via = -1;  // index in readNames of the candidate that saw the press
};
std::array<BtnState, kBtnCount> g_b;

std::vector<std::uint32_t> g_analogBlock;
std::array<bool, kProbeCount> g_probePrev{};
std::array<std::uint32_t, kProbeCount> g_probeHash{};

std::array<bool, 256> g_kPrevDown{};
std::array<bool, 256> g_kPressed{};  // went down this tick (queue, so short taps between ticks count)
std::string g_typed;
bool g_capture = false;

bool g_menuOpen = false;
bool g_closedThisTick = false;
std::uint32_t g_closeAt = 0;
bool g_closeWait = false;
const char* g_hidden = "";
bool g_wasHidden = true;

// 4x tap (design.md §2.5)
int g_taps = 0;
std::uint32_t g_tapWindowStart = 0;
std::uint32_t g_comboStart = 0;  // d-pad-down press time

// boost guard (entscheidungen.md 08.12. Kevin PFLICHT) [eigene Lösung]
bool g_boostArmed = false;
int g_boostUpTicks = 0;
bool g_pauseFlag = false;        // pause/map key seen [Vermutung]
bool g_pauseFlagBDown = false;   // B went down while the flag was set
bool g_timerFrozen = false;      // GET_GAME_TIMER stood still [Vermutung]
int g_timerSame = 0;
std::int32_t g_lastGameTimer = 0;
bool g_frozenSinceFlag = false;

// repeat (design.md §2.3)
struct Rep {
    bool was = false;
    std::uint32_t downAt = 0, lastFire = 0;
};
std::array<Rep, 4> g_rep;  // up, down, left, right

std::uint32_t g_now = 0;  // c.nowMs of the running tick (steady clock, MOD trainer_main.cpp:25-28)
bool g_padSeen = false;
InputSrc g_lastSrc = InputSrc::None;
input::Glyphs g_devGlyph = input::Glyphs::Xbox;  // from HID list
std::uint32_t g_lastRefresh = 0, g_lastDevScan = 0;
bool g_hasControls = false, g_hasDisable = false, g_hasFaded = false, g_hasSwitch = false, g_hasLoading = false,
     g_hasDead = false, g_hasCam = false, g_hasTimer = false;

log::Counters g_c("input");
log::Counters g_boostLog("input_boost");

// ------------------------------------------------------------------ helpers
std::deque<std::string>& KeyPool() {  // stable strings for Counters keys (they keep the pointer)
    static std::deque<std::string> p;
    return p;
}
const char* PoolKey(const std::string& s) {
    for (auto& k : KeyPool())
        if (k == s) return k.c_str();
    KeyPool().push_back(s);
    return KeyPool().back().c_str();
}

void ParseList(const std::string& spec, std::vector<std::uint32_t>& out, std::vector<std::string>* names) {
    out.clear();
    if (names) names->clear();
    std::size_t i = 0;
    while (i < spec.size()) {
        std::size_t j = spec.find(',', i);
        if (j == std::string::npos) j = spec.size();
        std::string t = spec.substr(i, j - i);
        while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.pop_back();
        while (!t.empty() && (t.front() == ' ' || t.front() == '\t')) t.erase(0, 1);
        if (!t.empty()) {
            std::uint32_t h = 0;
            if (t.size() > 2 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) h = static_cast<std::uint32_t>(std::strtoul(t.c_str(), nullptr, 16));
            else h = Joaat(t);
            out.push_back(h);
            if (names) names->push_back(t);
        }
        i = j + 1;
    }
}

const Feature* Feat(const char* id) { return FindFeature(id); }
int FeatInt(const char* id, int def) {
    const Feature* f = Feat(id);
    if (!f) return def;
    return f->kind == Kind::Toggle ? (f->on ? 1 : 0) : f->i;
}
bool FeatOn(const char* id, bool def) {
    const Feature* f = Feat(id);
    return f ? f->on : def;
}

bool Have(const char* name) { return !Caps().nativeExists || shvi::native_exists(name); }

void RefreshLists() {
    for (int b = 0; b < kBtnCount; ++b) {
        std::string key = std::string("input.pad.") + kBtn[b].key;
        std::string spec = settings::GetStr(key.c_str(), kBtn[b].read);
        if (spec == g_b[static_cast<std::size_t>(b)].lastSpec && !g_b[static_cast<std::size_t>(b)].read.empty()) continue;
        auto& s = g_b[static_cast<std::size_t>(b)];
        s.lastSpec = spec;
        ParseList(spec, s.read, &s.readNames);
        ParseList(kBtn[b].block, s.block, nullptr);
        std::string hx;
        char tmp[16];
        for (auto h : s.read) {
            std::snprintf(tmp, sizeof(tmp), "%s0x%08X", hx.empty() ? "" : ",", h);
            hx += tmp;
        }
        log::Line("input map %s = %s (%s)", kBtn[b].label, spec.c_str(), hx.c_str());
    }
}

// HID devices are only LISTED, never opened (design.md §2.8): Sony 0x054C -> PS, Microsoft 0x045E -> Xbox.
// IDs: Linux drivers/hid/hid-ids.h USB_VENDOR_ID_SONY / USB_VENDOR_ID_MICROSOFT (design.md §2.8).
// Win32: GetRawInputDeviceList + GetRawInputDeviceInfoW(RIDI_DEVICEINFO) (learn.microsoft.com, winuser.h). [eigene Lösung]
void ScanDevices() {
    UINT n = 0;
    if (GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || n == 0) return;
    std::vector<RAWINPUTDEVICELIST> list(n);
    UINT got = GetRawInputDeviceList(list.data(), &n, sizeof(RAWINPUTDEVICELIST));
    if (got == static_cast<UINT>(-1)) return;
    int sony = 0, ms = 0;
    for (UINT i = 0; i < got; ++i) {
        if (list[i].dwType != RIM_TYPEHID) continue;
        RID_DEVICE_INFO info{};
        info.cbSize = sizeof(info);
        UINT sz = sizeof(info);
        if (GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICEINFO, &info, &sz) == static_cast<UINT>(-1)) continue;
        if (info.hid.dwVendorId == 0x054C) ++sony;
        else if (info.hid.dwVendorId == 0x045E) ++ms;
    }
    input::Glyphs g = sony ? input::Glyphs::Ps : input::Glyphs::Xbox;  // design.md §2.8: both -> PS wins
    if (g != g_devGlyph || g_lastDevScan == 0)
        log::Line("input devices sony=%d microsoft=%d -> glyphs=%s", sony, ms, g == input::Glyphs::Ps ? "ps" : "xbox");
    g_devGlyph = g;
}

bool ForegroundIsGame() {
    HWND w = GetForegroundWindow();
    if (!w) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

void LockHeld(const char* why) {
    int n = 0;
    for (int b = 0; b <= kDigitalLast; ++b) {
        auto& s = g_b[static_cast<std::size_t>(b)];
        if (s.down) {
            s.locked = true;
            s.relTicks = 0;
            ++n;
        }
    }
    if (n) g_c.Add(PoolKey(std::string("lock_") + why), n);
}

unsigned HeldMask() {
    unsigned m = 0;
    for (int b = 0; b < kBtnCount; ++b)
        if (g_b[static_cast<std::size_t>(b)].down) m |= 1u << b;
    return m;
}

void SetAct(TickCtx& c, Action a, bool down, bool pressed, InputSrc src, float x = -2.0f) {
    ActionState& s = c.actions[a];
    s.down = s.down || down;
    s.pressed = s.pressed || pressed;
    if (down || pressed) s.src = src;
    if (x > -2.0f) s.x = x;
    else if (s.down) s.x = 1.0f;
}

bool KDown(std::uint32_t vk) { return vk < 256 && (g_kPrevDown[vk] || g_kPressed[vk]); }
bool KPressed(std::uint32_t vk) { return vk < 256 && g_kPressed[vk]; }

}  // namespace

// ================================================================== window thread
// shvi.h:120-124: called on the game window's thread; no natives, no settings, no Counters here.
void InputOnKey(std::uint32_t vk, bool down) {
    if (vk < 256) g_kDown[vk].store(down, std::memory_order_relaxed);
    g_numLock.store((GetKeyState(VK_NUMLOCK) & 1) ? 1 : 0, std::memory_order_relaxed);  // design.md §1.2 (GetKeyState)
    std::lock_guard<std::mutex> lock(g_kMu);
    if (g_kQueue.size() < 128) g_kQueue.push_back({vk, down});  // bounded like ui.hpp:603
}

// ================================================================== public helpers (input.h)
namespace input {
bool MenuOpen() { return g_menuOpen; }
void OpenMenu(const char* by) {
    if (g_menuOpen) return;
    g_menuOpen = true;
    LockHeld("open");  // the combo keys stay swallowed until released (Idee CH ui.hpp:1462-1467 held_, bauplan §4.5 R3)
    g_taps = 0;
    log::Line("menu open by=%s held_mask=0x%X", by, HeldMask());
}
void CloseMenu(const char* by) {
    if (!g_menuOpen) return;
    g_menuOpen = false;
    g_closedThisTick = true;
    LockHeld("close");  // design.md §2.4 Freigabe: held keys stay blocked until released + 2 ticks (Idee KE ui.cpp:1517)
    g_closeAt = g_now;
    g_closeWait = true;
    log::Line("menu close by=%s held_mask=0x%X", by, HeldMask());
}
Glyphs CurrentGlyphs() {
    if (g_lastSrc == InputSrc::Kbd) return Glyphs::Kbd;
    int g = FeatInt("ui.glyphs", 0);  // 0 auto, 1 ps, 2 xbox (design.md §2.8)
    if (g == 1) return Glyphs::Ps;
    if (g == 2) return Glyphs::Xbox;
    return g_devGlyph;
}
bool PsGlyphsAllowed() { return FeatOn("ui.psglyphs", true); }
bool NumLockOff() { return g_numLock.load(std::memory_order_relaxed) == 0; }
int TapCount() { return g_taps; }
const char* HiddenReason() { return g_hidden; }
bool NoclipOn() {
    if (const Feature* f = FindFeature("tp.noclip")) return f->on;
    return settings::GetBool("tp.noclip", false);
}
std::uint32_t HeldMs(Action a) {
    int i = a == Action::MenuUp ? 0 : a == Action::MenuDown ? 1 : a == Action::MenuLeft ? 2 : a == Action::MenuRight ? 3 : -1;
    if (i < 0 || !g_rep[static_cast<std::size_t>(i)].was) return 0;
    return g_now - g_rep[static_cast<std::size_t>(i)].downAt;
}
void SetTextCapture(bool on) { g_capture = on; }
std::string TakeTyped() {
    std::string s;
    s.swap(g_typed);
    return s;
}
}  // namespace input

// ================================================================== init
void InputInit() {
    // Our keys (settings.h Define). Values that the menu shows are registered as Features (cat Settings).
    for (int b = 0; b < kBtnCount; ++b) {
        std::string key = std::string("input.pad.") + kBtn[b].key;
        std::string note = std::string("Tasten-Hashes fuer ") + kBtn[b].label +
                           " (INPUT_-Namen oder 0xHEX, Komma). Tasten-Spion belegt sie (bauplan 4.3)";
        settings::Define(key.c_str(), kBtn[b].read, note.c_str());
    }
    settings::Define("ui.combo_second", "A", "Menue-Kombi 2. Taste: A oder X (design.md 2.1 Ersatz)");

    auto add = [](const char* id, const char* label, Kind k, int def, int mn, int mx, int step, const char* beleg,
                  std::vector<std::string> opts = {}) {
        Feature f;
        f.id = id;
        f.label = label;
        f.cat = Category::Settings;
        f.status = Status::B;
        f.beleg = beleg;
        f.kind = k;
        f.settingKey = id;
        f.on = def != 0;
        f.i = def;
        f.imin = mn;
        f.imax = mx;
        f.istep = step;
        f.options = std::move(opts);
        f.run = [](TickCtx&, Feature&) { return true; };
        RegisterFeature(std::move(f));
    };
    add("ui.walk_open", "Bewegen bei offenem Menü", Kind::Toggle, 1, 0, 1, 1, "design.md 2.4 (Kevin 08.12.: Sticks+Trigger frei)");
    add("ui.combo_ms", "Kombi-Zeit ↓+A (ms)", Kind::Int, 400, 200, 800, 50, "design.md 2.1 Schritt 3, T2");
    add("ui.glyphs", "Tastensymbole", Kind::Choice, 0, 0, 2, 1, "design.md 2.8", {"auto", "PlayStation", "Xbox"});
    add("ui.psglyphs", "PS-Symbole als Zeichen", Kind::Toggle, 1, 0, 1, 1, "design.md 2.8 Zeichen-Risiko, T4");
    add("ui.hide_scriptcam", "Verstecken ohne Spielkamera", Kind::Toggle, 0, 0, 1, 1,
        "design.md 5.3 Zwischensequenz [Vermutung] IS_GAMEPLAY_CAM_RENDERING, T5");
    add("veh.boost.blocklight", "Boost: Licht auf B sperren", Kind::Toggle, 0, 0, 1, 1,
        "entscheidungen.md 08.12. (Kevin: Licht NICHT blockieren, Standard 0)");
    add("debug.inputprobe", "Tasten-Spion (Log)", Kind::Toggle, 0, 0, 1, 1, "bauplan 4.3, Testplan 8-1");

    for (std::size_t i = 0; i < kProbeCount; ++i) g_probeHash[i] = Joaat(kProbeNames[i]);
    ParseList(kAnalogBlock, g_analogBlock, nullptr);
    RefreshLists();
    log::Line("input init buttons=%d probe=%zu combo_second=%s boostkey=%s", kBtnCount, kProbeCount,
              settings::GetStr("ui.combo_second", "A").c_str(), settings::GetStr("veh.boostkey", "B").c_str());
}

// ================================================================== tick
void InputTick(TickCtx& c) {
    const std::uint32_t now = c.nowMs;
    g_now = now;
    c.actions = Actions{};
    g_closedThisTick = false;

    // ---- every 2 s: natives bound? lists changed? (host binds late, MOD trainer_main.cpp:277-279)
    if (g_lastRefresh == 0 || now - g_lastRefresh >= 2000) {
        g_lastRefresh = now;
        g_hasControls = Have("IS_CONTROL_PRESSED") && Have("GET_CONTROL_NORMAL");
        g_hasDisable = Have("DISABLE_CONTROL_ACTION");
        g_hasFaded = Have("IS_SCREEN_FADED_OUT");
        g_hasSwitch = Have("IS_PLAYER_SWITCH_IN_PROGRESS");
        g_hasLoading = Have("GET_IS_LOADING_SCREEN_ACTIVE");
        g_hasDead = Have("IS_PLAYER_DEAD") && Have("GET_PLAYER_INDEX");
        g_hasCam = Have("IS_GAMEPLAY_CAM_RENDERING");
        g_hasTimer = Have("GET_GAME_TIMER");
        g_c.Set("controls", g_hasControls ? 1 : 0);
        RefreshLists();
    }
    if (g_lastDevScan == 0 || now - g_lastDevScan >= 5000) {
        ScanDevices();
        g_lastDevScan = now;
    }
    const bool gap = c.dt > 0.25f;  // [eigene Lösung] no tick for >250 ms (pause/load stops scripts?) -> no edges
    if (gap) g_c.Add("gap");

    // ---- 1a. keyboard: drain the queue (window thread) -> pressed this tick; held from the atomics
    g_kPressed.fill(false);
    {
        std::deque<KeyEvent> q;
        {
            std::lock_guard<std::mutex> lock(g_kMu);
            q.swap(g_kQueue);
        }
        std::array<bool, 256> wasDown = g_kPrevDown;
        for (const auto& e : q) {
            if (e.vk >= 256) continue;
            if (e.down && !wasDown[e.vk]) {  // OS key repeat arrives as more downs (shvi.h:122) -> ignored
                g_kPressed[e.vk] = true;
                g_lastSrc = InputSrc::Kbd;
                if (g_capture) {
                    std::uint32_t v = e.vk;
                    if ((v >= 'A' && v <= 'Z') || (v >= '0' && v <= '9') || v == VK_SPACE) g_typed += static_cast<char>(v == VK_SPACE ? ' ' : v);
                    else if (v == VK_BACK) g_typed += '\b';
                    else if (v == VK_ESCAPE) g_typed += '\x1b';
                }
            }
            wasDown[e.vk] = e.down;
        }
        for (std::size_t k = 0; k < 256; ++k) g_kPrevDown[k] = g_kDown[k].load(std::memory_order_relaxed);
        if (FeatOn("debug.inputprobe", false))
            for (std::size_t k = 0; k < 256; ++k)
                if (g_kPressed[k]) log::Line("input-probe: key vk=0x%02zX", k);
    }

    // ---- 1b0. direkter Pad-Leser (pad_direct.h), ZUSÄTZLICHE Quelle: das Steuerkreuz kam über die Spielsteuerungen
    // nicht an (shvi.log 08.12.). Nur solange das Spielfenster vorn ist (Quelle: r17-mod samples/trainer/
    // trainer_main.cpp:455-459). Er liest nur; gesperrt wird weiter allein über DISABLE_CONTROL_ACTION (Schritt 3).
    paddirect::Direct pd;
    if (ForegroundIsGame()) {
        pd = paddirect::ReadPad(now);
        g_c.Set("xinput_pads", pd.xinputPads);
    }
    // Welche Taste des direkten Lesers zu welcher logischen Taste gehört (Belegung wie r17-mod trainer_main.cpp:
    // 152-178: B/Kreis, A/Kreuz, X/Quadrat, Steuerkreuz, LT/L2, RT/R2). Y, LB, RB, L3, R3, Pause, Karte liest er nicht.
    auto direct = [](const paddirect::PadNow& p, int b, float& v) -> bool {
        switch (b) {
        case kDUp: return p.up;
        case kDDown: return p.down;
        case kDLeft: return p.left;
        case kDRight: return p.right;
        case kA: return p.a;
        case kB: return p.b;
        case kX: return p.x;
        case kLT: v = p.ltv; return p.lt;
        case kRT: v = p.rtv; return p.rt;
        default: return false;
        }
    };

    // ---- 1b. pad: read every control BEFORE any disable (design.md §2.4)
    for (int b = 0; b < kBtnCount; ++b) {
        auto& s = g_b[static_cast<std::size_t>(b)];
        s.prev = s.down;
        bool d = false;
        float v = 0.0f;
        int via = -1;
        float vXi = 0.0f, vHid = 0.0f, vAll = 0.0f;
        const bool dXi = direct(pd.xinput, b, vXi), dHid = direct(pd.hid, b, vHid);
        direct(pd.all, b, vAll);
        if (g_hasControls) {
            for (std::size_t i = 0; i < s.read.size(); ++i) {
                const std::uint32_t h = s.read[i];
                if (kBtn[b].analog) {
                    float n = N::GET_CONTROL_NORMAL(0, h);  // [OT] old trainer read SCRIPT_RT/LT this way
                    if (n > v) { v = n; via = static_cast<int>(i); }
                } else if (N::IS_CONTROL_PRESSED(0, h) || N::IS_CONTROL_PRESSED(2, h)) {  // groups 0 and 2: enVI trainer.hpp:1411-1414
                    d = true;
                    via = static_cast<int>(i);
                    break;
                }
            }
        }
        // Direkter Zustand mit ODER (Tasten) bzw. Maximum (Trigger) in den Rohzustand, VOR Flanken und Sperren:
        // damit gelten Menü-Kombi, 4x-Geste, Boost-Sperre und NoClip-Flug für beide Quellen gleich.
        if (kBtn[b].analog) {
            s.gameValue = v;
            s.directValue = vAll;
            v = std::max(v, vAll);
            d = v > 0.5f;  // Schwelle unverändert
        } else {
            d = d || dXi || dHid;
        }
        s.down = d;
        s.value = kBtn[b].analog ? v : (d ? 1.0f : 0.0f);
        s.pressed = s.down && !s.prev && !gap;
        s.released = !s.down && s.prev;
        s.rawPressed = s.pressed;
        if (s.pressed) {
            s.downAt = now;
            s.via = via;
            g_padSeen = true;
            g_lastSrc = InputSrc::Pad;
            if (via >= 0 && static_cast<std::size_t>(via) < s.readNames.size())
                g_c.Add(PoolKey(std::string(kBtn[b].label) + "_via_" + s.readNames[static_cast<std::size_t>(via)]));
            // Beweis je Quelle (z. B. dpad_down_via_xinput, b_circle_via_hid): welche Quelle hielt die Taste beim Druck.
            if (dXi) g_c.Add(PoolKey(std::string(kBtn[b].label) + "_via_xinput"));
            if (dHid) g_c.Add(PoolKey(std::string(kBtn[b].label) + "_via_hid"));
        }
    }
    float moveX = 0.0f, moveY = 0.0f;
    bool sprintPad = false;
    if (g_hasControls) {
        moveX = N::GET_CONTROL_NORMAL(0, kMoveLR);   // -1 left .. +1 right
        moveY = -N::GET_CONTROL_NORMAL(0, kMoveUD);  // MOVE_UD: -1 = forward (viper controls.rs:59) -> + = forward
        // NoClip-Tempo x2 wie im alten Trainer: IS_CONTROL_PRESSED(0, INPUT_SPRINT). Quelle: r17-mod trainer.hpp:2707.
        // Vor dem Sperren gelesen (Schritt 3 sperrt INPUT_SPRINT mit L3).
        sprintPad = N::IS_CONTROL_PRESSED(0, kSprint);
    }

    // ---- 1c. input probe (bauplan §4.3): one line per press of any candidate, groups 0 and 2
    if (g_hasControls && FeatOn("debug.inputprobe", false)) {
        for (std::size_t i = 0; i < kProbeCount; ++i) {
            const std::uint32_t h = g_probeHash[i];
            const bool p0 = N::IS_CONTROL_PRESSED(0, h), p2 = N::IS_CONTROL_PRESSED(2, h);
            const float n0 = N::GET_CONTROL_NORMAL(0, h);
            const bool d = p0 || p2 || n0 > 0.5f || n0 < -0.5f;
            if (d && !g_probePrev[i])
                log::Line("input-probe: %s 0x%08X grp0=%d grp2=%d normal=%.2f veh=%d menu=%d", kProbeNames[i], h, p0 ? 1 : 0, p2 ? 1 : 0,
                          static_cast<double>(n0), c.inVehicle ? 1 : 0, g_menuOpen ? 1 : 0);
            g_probePrev[i] = d;
        }
    }

    // ---- 2a. hidden? (design.md §5.3) - natives corroborated in NDB, reasons logged for T5
    const char* hidden = "";
    if (!Valid(c.ped)) hidden = "no_ped";
    else if (g_hasLoading && N::GET_IS_LOADING_SCREEN_ACTIVE()) hidden = "loading";       // NDB 0x6F9A64F38E2B40A7
    else if (g_hasFaded && N::IS_SCREEN_FADED_OUT()) hidden = "faded";                  // NDB 0x20D007B80AB8D37F
    else if (g_hasSwitch && N::IS_PLAYER_SWITCH_IN_PROGRESS()) hidden = "switch";        // NDB 0xAD6886E212DF34E0
    else if (g_hasDead && N::IS_PLAYER_DEAD(N::GET_PLAYER_INDEX())) hidden = "dead";     // NDB 0x98670C68D163C034
    else if (!ForegroundIsGame()) hidden = "background";                                // Idee KE ui.cpp:576-608
    else if (FeatOn("ui.hide_scriptcam", false) && g_hasCam && !N::IS_GAMEPLAY_CAM_RENDERING()) hidden = "scriptcam";  // [Vermutung]
    if (g_hasCam && !N::IS_GAMEPLAY_CAM_RENDERING()) g_c.Add("scriptcam_ticks");  // T5 evidence, also when not used

    // ---- 2b. pause menu / map [Vermutung]: VI has no proven IS_PAUSE_MENU_ACTIVE (natives.json: no such name;
    // Kerosene research/visuals/NOTES.md:54 "needs a proven IS_PAUSE_MENU_ACTIVE"). Three signals, all logged:
    //  P1 pause/map control edge ([S] INPUT_FRONTEND_PAUSE / _ALTERNATE / INPUT_MAP) or Esc/Tab without a pad (larp
    //     gameinput.rs:71-88 Esc=Pause, Tab=Map only while no pad was used, design.md §1.2)
    //  P2 GET_GAME_TIMER (verified-high) stands still while real time runs -> game paused
    //  P3 no tick for >250 ms (scripts not run during pause/load) -> 'gap' above
    const bool pauseKey = g_b[kPause].pressed || (!g_padSeen && KPressed(VK_ESCAPE));
    const bool mapKey = g_b[kMap].pressed || (!g_padSeen && KPressed(VK_TAB));
    if (pauseKey || mapKey) {
        g_c.Add(pauseKey ? "pause_key" : "map_key");
        if (g_pauseFlag) {
            g_pauseFlag = false;  // second press closes the pause menu/map
            g_c.Add("pause_flag_off_key");
        } else {
            g_pauseFlag = true;
            g_frozenSinceFlag = false;
            g_pauseFlagBDown = false;
        }
    }
    if (g_hasTimer && Valid(c.ped)) {
        const std::int32_t gt = N::GET_GAME_TIMER();
        if (gt == g_lastGameTimer && c.dt > 0.0f) ++g_timerSame;
        else g_timerSame = 0;
        g_lastGameTimer = gt;
        const bool frozen = g_timerSame >= 2;
        if (frozen != g_timerFrozen) {
            g_c.Add(frozen ? "timer_frozen_on" : "timer_frozen_off");
            if (!frozen && g_pauseFlag && g_frozenSinceFlag) {
                g_pauseFlag = false;  // game runs again -> pause/map closed
                g_c.Add("pause_flag_off_timer");
            }
        }
        g_timerFrozen = frozen;
        if (frozen && g_pauseFlag) g_frozenSinceFlag = true;
    }
    if (g_pauseFlag && !g_frozenSinceFlag) {
        // P1 alone (timer did not stop): the B that leaves the menu clears the flag on release.
        if (g_b[kB].down) g_pauseFlagBDown = true;
        else if (g_pauseFlagBDown) {
            g_pauseFlag = false;
            g_c.Add("pause_flag_off_b");
        }
    }
    g_c.Set("pause_flag", g_pauseFlag ? 1 : 0);
    if (g_pauseFlag && hidden[0] == '\0') hidden = "pause";

    // Pause/map close our menu at once; the keys go to the game normally (design.md §2.4).
    if (g_menuOpen && (pauseKey || mapKey)) input::CloseMenu(pauseKey ? "pause" : "map");
    if (g_menuOpen && (KPressed(VK_ESCAPE) || KPressed(VK_TAB)) && !g_capture) input::CloseMenu(KPressed(VK_ESCAPE) ? "esc" : "tab");

    if (std::strcmp(hidden, g_hidden) != 0) log::Line("ui hidden reason=%s", hidden[0] ? hidden : "none");
    g_hidden = hidden;
    const bool isHidden = hidden[0] != '\0';
    // Visible again or after a gap: whatever is held now is not a fresh press (no one-frame leak, design.md §5.3).
    if ((g_wasHidden && !isHidden) || gap) LockHeld(gap ? "gap" : "unhide");
    g_wasHidden = isHidden;

    // ---- locks: released + 2 ticks (design.md §2.4 Freigabe 1)
    bool anyLocked = false;
    for (int b = 0; b < kBtnCount; ++b) {
        auto& s = g_b[static_cast<std::size_t>(b)];
        if (!s.locked) continue;
        if (s.down) s.relTicks = 0;
        else if (++s.relTicks > 2) s.locked = false;
        if (s.locked) {
            anyLocked = true;
            s.pressed = false;
        }
    }
    if (g_closeWait && !anyLocked) {
        g_closeWait = false;
        log::Line("menu close released_after_ms=%u", static_cast<unsigned>(g_now - g_closeAt));
    }
    auto St = [](int b) -> const BtnState& { return g_b[static_cast<std::size_t>(b)]; };
    auto P = [&](int b) { return St(b).pressed && !St(b).locked; };
    auto D = [&](int b) { return St(b).down && !St(b).locked; };

    // ---- 2c. decisions
    const bool noclip = input::NoclipOn();
    const int comboMs = FeatInt("ui.combo_ms", 400);
    const int second = settings::GetStr("ui.combo_second", "A") == "X" ? kX : kA;
    const std::uint32_t tapWindow = static_cast<std::uint32_t>(settings::GetInt("noclip.tapwindow", 1200));
    if (P(kDDown)) g_comboStart = now;

    if (!isHidden) {
        // menu.toggle: d-pad-down held + A within ui.combo_ms (design.md §2.1) or F4 (design.md §1.2)
        bool combo = D(kDDown) && P(second) && now - g_comboStart <= static_cast<std::uint32_t>(comboMs);
        if (D(kDDown) && P(second) && !combo) g_c.Add("combo_late");
        bool kToggle = KPressed(VK_F4);
        if (combo || kToggle) {
            SetAct(c, Action::MenuToggle, true, true, combo ? InputSrc::Pad : InputSrc::Kbd);
            g_c.Add(combo ? "combo" : "f4");
            log::Line("input src=%s action=menu.toggle", combo ? "pad" : "kbd");
            if (g_menuOpen) input::CloseMenu(combo ? "combo" : "f4");
            else input::OpenMenu(combo ? "combo" : "f4");
            g_taps = 0;
        }

        if (g_menuOpen) {
            // navigation, pad + keyboard (design.md §2.2); repeat design.md §2.3
            // arrows/Enter/Back only while open (design.md §1.2 table)
            struct Nav {
                Action a;
                int btn;
                std::uint32_t k1, k2;
            };
            const Nav nav[4] = {{Action::MenuUp, kDUp, VK_NUMPAD8, static_cast<std::uint32_t>(VK_UP)},
                                {Action::MenuDown, kDDown, VK_NUMPAD2, static_cast<std::uint32_t>(VK_DOWN)},
                                {Action::MenuLeft, kDLeft, VK_NUMPAD4, static_cast<std::uint32_t>(VK_LEFT)},
                                {Action::MenuRight, kDRight, VK_NUMPAD6, static_cast<std::uint32_t>(VK_RIGHT)}};
            for (std::size_t i = 0; i < 4; ++i) {
                const bool padDown = D(nav[i].btn), kDown = KDown(nav[i].k1) || KDown(nav[i].k2);
                const bool edge = (P(nav[i].btn) && !(nav[i].btn == kDDown && combo)) || KPressed(nav[i].k1) || KPressed(nav[i].k2);
                const bool held = padDown || kDown;
                Rep& r = g_rep[i];
                bool fire = false;
                if (edge) {
                    fire = true;
                    r.downAt = now;
                    r.lastFire = now;
                } else if (held && r.was) {
                    const std::uint32_t h = now - r.downAt;
                    // Beleg KE ui.cpp:424,702-711 (320/75/30 ms), CH ui.hpp:1456; 35 ms = design.md §2.3
                    const std::uint32_t every = h >= 1200 ? 35u : 75u;
                    if (h >= 320 && now - r.lastFire >= every) {
                        fire = true;
                        r.lastFire = now;
                    }
                }
                r.was = held;
                if (held || fire) SetAct(c, nav[i].a, held, fire, padDown || P(nav[i].btn) ? InputSrc::Pad : InputSrc::Kbd);
                if (edge) log::Line("input src=%s action=%s", P(nav[i].btn) ? "pad" : "kbd", ActionName(nav[i].a));
            }
            struct Btn1 {
                Action a;
                int btn;
                std::uint32_t k1, k2;
            };
            const Btn1 one[] = {{Action::MenuSelect, kA, VK_NUMPAD5, VK_RETURN},
                                {Action::MenuBack, kB, VK_NUMPAD0, g_capture ? 0u : static_cast<std::uint32_t>(VK_BACK)},
                                {Action::MenuTabPrev, kLB, VK_NUMPAD7, 0},
                                {Action::MenuTabNext, kRB, VK_NUMPAD9, 0},
                                {Action::MenuFavToggle, kX, VK_ADD, 0},
                                {Action::MenuFavJump, kY, VK_MULTIPLY, 0},
                                {Action::MenuSearch, -1, VK_DIVIDE, 0}};
            for (const auto& o : one) {
                if (combo && o.btn == second) continue;  // the combo's second key is not also "select"
                const bool pp = o.btn >= 0 && P(o.btn), kp = (o.k1 && KPressed(o.k1)) || (o.k2 && KPressed(o.k2));
                const bool dd = (o.btn >= 0 && D(o.btn)) || (o.k1 && KDown(o.k1)) || (o.k2 && KDown(o.k2));
                if (pp || kp || dd) SetAct(c, o.a, dd, pp || kp, pp ? InputSrc::Pad : InputSrc::Kbd);
                if (pp || kp) log::Line("input src=%s action=%s", pp ? "pad" : "kbd", ActionName(o.a));
            }
        } else {
            for (auto& r : g_rep) r.was = false;
            // ---- NoClip gesture: 4x d-pad-down taps (design.md §2.5) [eigene Lösung]; edge idea Woovie vhmm.cpp:1124-1131
            if (g_taps > 0 && now - g_tapWindowStart > tapWindow) {
                g_c.Add("tap_timeout");
                g_taps = 0;
            }
            const BtnState& dd = St(kDDown);
            // Tipp-Regel des alten Trainers (Quelle: r17-mod samples/trainer/trainer.hpp:2624-2627, Kevin 06.12.):
            // zu Fuß wird das Steuerkreuz viel gedrückt (Menüs, Handy); Tipps zählen nur im Fahrzeug oder wenn NoClip
            // schon an ist (zum Ausschalten). Fenster und Haltezeiten unten bleiben wie sie sind.
            // Kevin 09.12.: in Szene/Werkstatt (Skript-Kamera, f_noclip.cpp SceneNow) zählen Tipps nicht – dort wird das
            // Steuerkreuz für die Menüs des Spiels gebraucht. Ausschalten per Tipp bleibt möglich.
            const bool scene = ut::NoclipSceneBlocked() && !noclip;
            const bool tapAllowed = (c.inVehicle || noclip) && !scene;
            // Kevin 10.12.: zusätzlich muss der untere Knopf (Xbox A / PlayStation Kreuz) während ALLER 4 Tipps gehalten
            // werden, damit NoClip nie versehentlich angeht. Wird er losgelassen, beginnt das Zählen von vorn.
            // Rückweg: noclip.tap_hold=0 in den Trainer-Einstellungen.
            const bool needHold = settings::GetInt("noclip.tap_hold", 1) != 0;
            const bool holdOk = !needHold || D(kA);
            if (g_taps > 0 && !holdOk) {
                g_taps = 0;
                g_c.Add("tap_hold_released");
            }
            if (dd.released && !dd.locked && tapAllowed && !holdOk) {
                g_taps = 0;
                g_c.Add("tap_no_hold");  // Beweis: Tipp ohne gehaltenes A/Kreuz verworfen
            }
            if (dd.released && !dd.locked && !tapAllowed) {
                g_taps = 0;
                g_c.Add(scene ? "tap_scene" : "tap_foot");  // Beweis: Tipp zu Fuß bzw. in einer Szene verworfen
            }
            if (dd.released && !dd.locked && tapAllowed && holdOk) {
                const std::uint32_t held = now - dd.downAt;
                if (held < 250) {
                    if (g_taps == 0) g_tapWindowStart = dd.downAt;
                    ++g_taps;
                    log::Line("noclip tap n=%d window_ms=%u hold_ms=%u", g_taps, static_cast<unsigned>(now - g_tapWindowStart),
                              static_cast<unsigned>(held));
                    if (g_taps >= 4) {
                        SetAct(c, Action::NoclipToggle, true, true, InputSrc::Pad);
                        log::Line("input src=pad action=noclip.toggle");
                        g_c.Add("noclip_toggle_pad");
                        g_taps = 0;
                    }
                } else {
                    g_c.Max("ddown_hold_ms", held);  // T2: when does quick navigation open?
                    g_taps = 0;
                }
            }
            if (KPressed(VK_F11)) {  // design.md §2.6 F11 (free in larp kevin-fg, KE uses F11 too)
                SetAct(c, Action::NoclipToggle, true, true, InputSrc::Kbd);
                log::Line("input src=kbd action=noclip.toggle");
                g_c.Add("noclip_toggle_kbd");
            }
            // ---- NoClip flight actions, Belegung wie im alten Trainer (Kevin 08.12.), only with the combo key not held
            // (bauplan §4.5 R1). Hier werden nur Rohwerte weitergegeben; Totzone, Tastatur-oder-Pad und Richtung macht
            // f_noclip.cpp wie das Vorbild (Quelle: r17-mod trainer.hpp:2698-2711).
            if (!D(kDDown)) {
                // Linker Stick über die Spielsteuerung MOVE_LR / MOVE_UD. Quelle: r17-mod trainer.hpp:2699, :2703-2704.
                ActionState& st = c.actions[Action::NoclipStick];
                st.x = moveX;
                st.y = moveY;
                st.down = std::fabs(moveX) > 0.0f || std::fabs(moveY) > 0.0f;
                st.src = st.down ? InputSrc::Pad : InputSrc::None;
                // Tastatur W/S, A/D. Quelle: r17-mod trainer_main.cpp:438-439.
                const float kx = (KDown('D') ? 1.0f : 0.0f) - (KDown('A') ? 1.0f : 0.0f);
                const float ky = (KDown('W') ? 1.0f : 0.0f) - (KDown('S') ? 1.0f : 0.0f);
                ActionState& ks = c.actions[Action::NoclipKeys];
                ks.x = kx;
                ks.y = ky;
                ks.down = kx != 0.0f || ky != 0.0f;
                ks.src = ks.down ? InputSrc::Kbd : InputSrc::None;
                // RT = senkrecht hoch, LT = senkrecht runter: x = Spielsteuerung (SCRIPT_RT - SCRIPT_LT), y = direkter
                // Pad-Leser (rtv - ltv). Quelle: r17-mod trainer.hpp:2705 (Spiel), :2709 + trainer_main.cpp:466-467 (direkt).
                // Gesperrte Trigger (nach Menü-Schließen gehalten) zählen nicht, wie bisher.
                const BtnState& rtS = St(kRT);
                const BtnState& ltS = St(kLT);
                ActionState& lf = c.actions[Action::NoclipLift];
                lf.x = (rtS.locked ? 0.0f : rtS.gameValue) - (ltS.locked ? 0.0f : ltS.gameValue);
                lf.y = (rtS.locked ? 0.0f : rtS.directValue) - (ltS.locked ? 0.0f : ltS.directValue);
                lf.down = lf.x != 0.0f || lf.y != 0.0f;
                lf.src = lf.down ? InputSrc::Pad : InputSrc::None;
                // Leertaste oder E hoch, Strg oder Q runter. Quelle: r17-mod trainer_main.cpp:440-441.
                const bool ctrl = KDown(VK_CONTROL) || KDown(VK_LCONTROL) || KDown(VK_RCONTROL);
                const float upKey = (KDown(VK_SPACE) || KDown('E')) ? 1.0f : 0.0f, downKey = (ctrl || KDown('Q')) ? 1.0f : 0.0f;
                ActionState& lk = c.actions[Action::NoclipLiftKeys];
                lk.x = upKey - downKey;
                lk.down = lk.x != 0.0f;
                lk.src = lk.down ? InputSrc::Kbd : InputSrc::None;
                // Sprint (Spielsteuerung) oder Umschalt = Tempo x2. Quelle: r17-mod trainer.hpp:2707, trainer_main.cpp:442.
                const bool shift = KDown(VK_SHIFT) || KDown(VK_LSHIFT) || KDown(VK_RSHIFT);
                SetAct(c, Action::NoclipSprint, sprintPad || shift, false, sprintPad ? InputSrc::Pad : InputSrc::Kbd);
                // B/Kreis halten = Boost (bisherige Belegung, Kevin design.md §2.6). Kollidiert nicht mit Sprint: Sprint ist
                // INPUT_SPRINT bzw. Umschalt, Boost nur der B-Knopf. Umschalt ist jetzt Sprint (wie im alten Trainer).
                SetAct(c, Action::NoclipBoost, D(kB), P(kB), InputSrc::Pad);
                SetAct(c, Action::NoclipSpeedDown, D(kDLeft) || KDown(VK_NEXT), P(kDLeft) || KPressed(VK_NEXT),
                       D(kDLeft) ? InputSrc::Pad : InputSrc::Kbd);
                SetAct(c, Action::NoclipSpeedUp, D(kDRight) || KDown(VK_PRIOR), P(kDRight) || KPressed(VK_PRIOR),
                       D(kDRight) ? InputSrc::Pad : InputSrc::Kbd);
                SetAct(c, Action::NoclipSpeedReset, D(kDUp) || KDown(VK_HOME), P(kDUp) || KPressed(VK_HOME),
                       D(kDUp) ? InputSrc::Pad : InputSrc::Kbd);
            }
        }
    } else {
        g_taps = 0;  // design.md §2.5: not counted during fade/cutscene/loading
        for (auto& r : g_rep) r.was = false;
    }

    // ---- 2d. vehicle boost guard (entscheidungen.md 08.12. PFLICHT) [eigene Lösung aus belegten Teilen]
    // Fires only on a FRESH press: armed = the key was seen UP for 2 ticks while nothing blocked; a press while
    // our menu, the pause menu/map, hidden, NoClip, a gap or a lock is active disarms it until released.
    {
        const std::string key = settings::GetStr("veh.boostkey", "B");
        int kb = -1;
        bool needDown = false;
        if (key == "B") kb = kB;
        else if (key == "L3") kb = kL3;
        else if (key == "DOWN+RB") {
            kb = kRB;
            needDown = true;
        }
        const char* why = nullptr;
        if (g_menuOpen || g_closedThisTick) why = "menu";
        else if (g_pauseFlag) why = "pause";
        else if (g_timerFrozen) why = "frozen";
        else if (isHidden) why = "hidden";
        else if (noclip) why = "noclip";
        else if (gap) why = "gap";
        bool firePad = false;
        if (kb >= 0) {
            const BtnState& s = St(kb);
            const bool comboOk = !needDown || D(kDDown);
            if (s.rawPressed && comboOk) {
                if (why) g_boostLog.Add(PoolKey(std::string("blocked_") + why));
                else if (s.locked) g_boostLog.Add("blocked_locked");
                else if (!g_boostArmed) g_boostLog.Add("blocked_held");
                else firePad = true;
            }
            // arm/disarm AFTER the decision (the press of this tick used the state of the ticks before)
            if (s.down && (why || s.locked)) g_boostArmed = false;
            if (!s.down) {
                if (why) g_boostUpTicks = 0;
                else if (++g_boostUpTicks >= 2) g_boostArmed = true;
            } else {
                g_boostUpTicks = 0;
            }
        }
        const bool fireKbd = KPressed(VK_NUMPAD1) && !why;  // design.md §2.7 Num 1
        if (KPressed(VK_NUMPAD1) && why) g_boostLog.Add(PoolKey(std::string("blocked_kbd_") + why));
        if (firePad || fireKbd) {
            SetAct(c, Action::VehBoost, true, true, firePad ? InputSrc::Pad : InputSrc::Kbd);
            g_boostLog.Add("fired");
            log::Line("input src=%s action=veh.boost veh=%d", firePad ? "pad" : "kbd", c.inVehicle ? 1 : 0);
        }
        g_boostLog.Set("armed", g_boostArmed ? 1 : 0);
    }

    // ---- 3. disable for the game (after reading). DISABLE_CONTROL_ACTION NDB:14029 verified-high.
    if (g_hasDisable && !isHidden) {
        std::vector<std::pair<std::uint32_t, bool>> dis;  // hash, disableRelated
        auto addBtn = [&](int b) {
            const auto& s = g_b[static_cast<std::size_t>(b)];
            for (auto h : s.read) dis.push_back({h, !kBtn[b].analog});  // related=true for buttons (design.md §2.1, EV controls.rs:144)
            for (auto h : s.block) dis.push_back({h, false});
        };
        const bool walk = FeatOn("ui.walk_open", true);
        if (g_menuOpen || noclip) {
            for (int b = 0; b <= kDigitalLast; ++b)
                if (b != kLT && b != kRT) addBtn(b);
            if (noclip || !walk) {
                addBtn(kLT);
                addBtn(kRT);
                // Kevin 08.12. 14:07: linker Stick ohne Wirkung im NoClip. Log "noclip steer pad=0.00/-0.00" bei jedem
                // Lenken: MOVE_LR/UD wurden hier gesperrt und lieferten im nächsten Tick 0 (lift_game=0 genauso).
                // Der alte Trainer sperrte sie nicht und las den Stick so (205 von 248 Zeilen != 0, shvi-logs 04.-07.12.;
                // Quelle: r17-mod trainer.hpp:2699-2704). Im Fahrzeug lenkt das Spiel über VEH_MOVE_*, die bleiben gesperrt.
                for (auto h : g_analogBlock) {
                    if (noclip && (h == kMoveLR || h == kMoveUD)) continue;
                    dis.push_back({h, false});
                }
            }
        } else {
            if (g_b[kDDown].down) {
                addBtn(second);  // A (or X) blocked BEFORE it is pressed while d-pad-down is held (design.md §2.1 step 2)
                if (settings::GetStr("veh.boostkey", "B") == "DOWN+RB") addBtn(kRB);
            }
            if (g_taps > 0) addBtn(kDDown);  // taps 2-4 never reach the game (design.md §2.5)
            for (int b = 0; b <= kDigitalLast; ++b)
                if (g_b[static_cast<std::size_t>(b)].locked) addBtn(b);
        }
        // veh.boost.blocklight (Kevin 08.12.: stays 0 = light switches with boost). [Vermutung] hash, see kHeadlight.
        if (FeatOn("veh.boost.blocklight", false) && c.inVehicle && settings::GetBool("veh.boost", true) && !noclip) {
            dis.push_back({kHeadlight, false});
            g_c.Add("blocklight_ticks");
        }
        std::size_t n = 0;
        for (std::size_t i = 0; i < dis.size(); ++i) {
            bool dup = false;
            for (std::size_t j = 0; j < i; ++j)
                if (dis[j].first == dis[i].first) { dup = true; break; }
            if (dup) continue;
            N::DISABLE_CONTROL_ACTION(0, dis[i].first, dis[i].second);
            N::DISABLE_CONTROL_ACTION(2, dis[i].first, dis[i].second);  // both groups like enVI trainer.hpp:1404-1405
            ++n;
        }
        if (n) g_c.Max("disabled_max", static_cast<long long>(n));
    }

    // ---- context for everyone
    c.menuOpen = g_menuOpen;
    c.uiHidden = isHidden;
    g_c.Set("menu_open", g_menuOpen ? 1 : 0);
    g_c.Set("taps", g_taps);
    g_c.Text("hidden", isHidden ? hidden : "none");
    g_c.Text("src", InputSrcName(g_lastSrc));
}

}  // namespace ut
