// Ultimate Trainer - settings (owner: Paket A). GPL-3.0-or-later.
//
// File shvi\ultimate_settings.txt, one "key value" per line, '#' = comment (bauplan §3; format idea Chiev
// samples/trainer/trainer.hpp:4581-4608, 4714-4727, GPL-3). Every change is written to disk within 0.5 s
// (design.md §5.1 "Einstellungen werden sofort gespeichert"; see Flush). Unknown keys in the file are kept.
//
// Built-in keys (defaults in settings.cpp, each with its source): the old trainer names tp.noclip,
// tp.noclipspeed, veh.boost, veh.boostkey, veh.boostspeed, settings.noclipfoot (kevin-wuensche.md), plus
// noclip.maxstep, noclip.tapwindow, noclip.speeds, debug.inputprobe (bauplan §4.3, §4.5, §5.2).
// Other packages add their keys with Define() in their Init (e.g. Paket B: ui.combo_ms, ui.walk_open).
//
// Threads: script fiber only (ScriptMain and module Init/Tick). The keyboard callback must not call this;
// copy what it needs into an atomic during the tick.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace ut::settings {

// Reads the file (creates it with all defaults when missing). Called once by ScriptMain (tick.cpp).
void Load(const std::string& path);
const std::string& Path();
std::size_t Count();

// Adds a key with its default if it is not known yet (and writes the file if that added a line).
// `note` becomes a comment line above the key when the file is written ("source / meaning").
void Define(const char* key, const char* defaultValue, const char* note = nullptr);
bool Has(const char* key);

// Readers. Bool accepts 1/0, on/off, true/false, yes/no. Missing or unparsable -> def.
bool GetBool(const char* key, bool def = false);
int GetInt(const char* key, int def = 0);
float GetFloat(const char* key, float def = 0.0f);  // '.' as decimal point (C locale of our static CRT)
std::string GetStr(const char* key, const char* def = "");

// Writers: save at once when the value changed. Return false for an unknown key (Define it first).
bool SetBool(const char* key, bool v);
bool SetInt(const char* key, int v);
bool SetFloat(const char* key, float v);
bool SetStr(const char* key, const std::string& v);

// 10.12.: Set*/Define only mark the file dirty; Flush writes it (tmp file + rename) at most every 500 ms.
// ScriptMain calls it every tick (r17-mod 57e6fab trainer.hpp:4946-4951 StepAutosave). force = write now.
void Flush(std::uint32_t nowMs, bool force = false);

}  // namespace ut::settings
