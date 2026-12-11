// Ultimate Trainer - input action names (owner: Paket A; filled by Paket B input.cpp). GPL-3.0-or-later.
//
// The names are exactly those of board\design.md §2.2 (menu.*) and §2.6 (noclip.*); veh.boost is the action
// behind the setting veh.boostkey (design.md §2.7, entscheidungen.md "Fahrzeug-Boost bleibt auf B/Kreis").
// WHICH key/pad button triggers an action is Paket B's job (design.md); consumers only read ActionState.
#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace ut {

enum class Action : std::uint8_t {
    // design.md §2.2
    MenuToggle,     // menu.toggle
    MenuUp,         // menu.up
    MenuDown,       // menu.down
    MenuLeft,       // menu.left
    MenuRight,      // menu.right
    MenuSelect,     // menu.select
    MenuBack,       // menu.back
    MenuTabPrev,    // menu.tab_prev
    MenuTabNext,    // menu.tab_next
    MenuFavToggle,  // menu.fav_toggle
    MenuFavJump,    // menu.fav_jump
    MenuSearch,     // menu.search
    // design.md §2.6
    NoclipToggle,      // noclip.toggle
    // Flugsteuerung wie im alten Trainer (Kevin 08.12., Quelle: r17-mod trainer.hpp:2698-2711). Rohwerte, die
    // Totzone 0.15 und die Wahl Tastatur/Pad macht f_noclip.cpp genau wie das Vorbild.
    NoclipStick,       // noclip.stick     linker Stick (Spielsteuerung): x = MOVE_LR (+ rechts), y = -MOVE_UD (+ vor)
    NoclipKeys,        // noclip.keys      Tastatur: x = D - A, y = W - S  (-1/0/1)
    NoclipLift,        // noclip.lift      x = RT - LT der Spielsteuerung, y = RT - LT des direkten Pad-Lesers
    NoclipLiftKeys,    // noclip.liftkeys  Tastatur: x = (Leertaste|E) - (Strg|Q)
    NoclipSprint,      // noclip.sprint    halten: INPUT_SPRINT oder Umschalt = Tempo x2
    NoclipBoost,       // noclip.boost     (hold, x noclip.boost) - B/Kreis, nur Pad
    NoclipSpeedDown,   // noclip.speed_down
    NoclipSpeedUp,     // noclip.speed_up
    NoclipSpeedReset,  // noclip.speed_reset
    // design.md §2.7
    VehBoost,  // veh.boost (key = setting veh.boostkey)
    Count
};
constexpr std::size_t kActionCount = static_cast<std::size_t>(Action::Count);

inline constexpr std::array<const char*, kActionCount> kActionNames = {
    "menu.toggle", "menu.up", "menu.down", "menu.left", "menu.right", "menu.select", "menu.back", "menu.tab_prev",
    "menu.tab_next", "menu.fav_toggle", "menu.fav_jump", "menu.search",
    "noclip.toggle", "noclip.stick", "noclip.keys", "noclip.lift", "noclip.liftkeys", "noclip.sprint", "noclip.boost",
    "noclip.speed_down", "noclip.speed_up", "noclip.speed_reset",
    "veh.boost"};

inline const char* ActionName(Action a) {
    auto i = static_cast<std::size_t>(a);
    return i < kActionCount ? kActionNames[i] : "?";
}
inline bool ActionFromName(std::string_view n, Action& out) {
    for (std::size_t i = 0; i < kActionCount; ++i)
        if (n == kActionNames[i]) { out = static_cast<Action>(i); return true; }
    return false;
}

enum class InputSrc : std::uint8_t { None, Pad, Kbd };
inline const char* InputSrcName(InputSrc s) { return s == InputSrc::Pad ? "pad" : s == InputSrc::Kbd ? "kbd" : "none"; }

// State of one action in the current tick. Paket B writes it once per tick (before any feature ticks);
// everyone else only reads. Edges are per tick (bauplan §4.1: build edges from IS_CONTROL_PRESSED yourself).
struct ActionState {
    bool down = false;      // held now
    bool pressed = false;   // went down this tick
    bool released = false;  // went up this tick
    float x = 0.0f;         // analog value (digital actions: 1 while down)
    float y = 0.0f;         // second axis (noclip.stick / noclip.keys / noclip.lift only)
    InputSrc src = InputSrc::None;
};

struct Actions {
    std::array<ActionState, kActionCount> s{};
    const ActionState& operator[](Action a) const { return s[static_cast<std::size_t>(a)]; }
    ActionState& operator[](Action a) { return s[static_cast<std::size_t>(a)]; }
};

}  // namespace ut
