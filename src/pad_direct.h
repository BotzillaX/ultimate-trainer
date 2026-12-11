// Ultimate Trainer - direkter Pad-Leser (owner: Paket B). GPL-3.0-or-later, see LICENSE.
//
// ZUSÄTZLICHE Quelle neben den Spielsteuerungen in input.cpp: Kevins Steuerkreuz kam über
// IS_CONTROL_PRESSED nie an (shvi.log 08.12.: 4x Steuerkreuz unten, keine "noclip tap n=", dpad_*_via_* = 0).
// Der alte Trainer (r17-mod, unser Fork von ScriptHook VI, GPL-3) las das Pad direkt, und dort gingen Boost auf B
// und NoClip per 4x unten. Dieser Leser ist von dort übernommen und LIEST NUR: er sperrt nichts, sendet nichts.
//   Xbox-Pad:        XInput (Quelle: r17-mod samples/trainer/trainer_main.cpp:131-163)
//   PlayStation-Pad: HID     (Quelle: r17-mod samples/trainer/ps_pad.hpp:1-193, trainer_main.cpp:164-180)
// Nur auf dem Skript-Fiber aufrufen (die HID-Lesefäden schreiben nur unter ihrem eigenen Mutex).
#pragma once
#include <cstdint>

namespace ut::paddirect {

// Quelle: r17-mod samples/trainer/trainer_main.cpp:135 (PadNow, unverändert).
struct PadNow {
    bool b = false, lt = false, rt = false, left = false, right = false, down = false, up = false, a = false, x = false;
    float ltv = 0, rtv = 0;
};

// [eigene Lösung] Nur die Aufteilung: der alte ReadPad gab nur die zusammengeführte Sicht zurück. Hier zusätzlich
// je Quelle, damit die Zähler in "ut: input" zeigen, welche Quelle trifft (dpad_down_via_xinput / _via_hid).
struct Direct {
    PadNow all;     // XInput ODER HID, wie der alte ReadPad
    PadNow xinput;  // nur XInput
    PadNow hid;     // nur PlayStation-HID
    int xinputPads = 0;  // XInput-Plätze, die in diesem Aufruf ERROR_SUCCESS gaben
};

// now = steigende Millisekunden (für die 2-s-Wartezeit leerer XInput-Plätze).
// Der Aufrufer liest nur, solange das Spielfenster vorn ist (Quelle: r17-mod trainer_main.cpp:455-459).
Direct ReadPad(std::uint32_t now);

}  // namespace ut::paddirect
