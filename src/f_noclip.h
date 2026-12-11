// Ultimate Trainer - NoClip state for other modules (owner: Paket C). GPL-3.0-or-later, see LICENSE.
// Read only. Meant for the status pill of design.md §3.7 (Paket B) and for the teleport module.
#pragma once
#include <cstdint>

namespace ut {

struct NoclipHud {
    bool on = false;         // NoClip holds an entity right now
    bool vehicle = false;    // target is the vehicle
    bool boost = false;      // boost held this tick
    bool capped = false;     // the jump cap cut a step within the last 500 ms ("max")
    int speedIndex = 0;      // 0 .. speedCount-1
    int speedCount = 0;      // number of steps in noclip.speeds
    float speed = 0.0f;      // m/s of the current step
    float boostFactor = 4.0f;
    // Steuerung wie im alten Trainer (Kevin 08.12., Quelle: r17-mod trainer.hpp:2707, :2721-2736)
    bool sprint = false;          // Sprint / Umschalt gehalten: Tempo x2
    bool streamHold = false;      // Streaming-Bremse hält an (über 600 offene Anfragen)
    float brake = 1.0f;           // Streaming-Bremse 0.25..1 (0 = hält an)
    float maxSpeed = 60.0f;       // Obergrenze m/s (r17-mod trainer.hpp:2721-2722)
    std::uint32_t hintUntilMs = 0;  // bis dahin zeigt die Pille die Belegung (nach dem Einschalten) [eigene Lösung, Design]
};
const NoclipHud& NoclipState();  // script fiber only
inline bool NoclipActive() { return NoclipState().on; }
// Kevin 09.12.: kein NoClip in Zwischensequenzen, Gespraechsszenen, Werkstatt. true = die Spielkamera ist seit dem
// letzten NoclipTick nicht aktiv (Skript-Kamera). input.cpp zaehlt dann keine 4x-Tipps. Script fiber only.
bool NoclipSceneBlocked();

}  // namespace ut
