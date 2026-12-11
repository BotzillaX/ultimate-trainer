// Ultimate Trainer - settings file shvi\ultimate_settings.txt (owner: Paket A). GPL-3.0-or-later.
//
// Format "key value" per line, '#' comment - idea from Chiev samples/trainer/trainer.hpp:4581-4608 (load with
// fgets/sscanf) and :4714-4727 (save: fopen "w", rewrite the whole file on each change), GPL-3. Our own
// structure: a key/value table, so unknown keys survive and each package can Define its own keys.
// stdio instead of <fstream>, as MOD samples/trainer/trainer_main.cpp:38-40 explains.
// Floats are written with "%g": this DLL has its own static CRT (ShviMod.cmake MSVC_RUNTIME_LIBRARY
// MultiThreaded) whose locale stays "C" (we never call setlocale), so '.' is the decimal point.
#include "settings.h"

#include "log.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ut::settings {
namespace {

struct Entry {
    std::string key, value, note;
};
std::vector<Entry> g_entries;
std::string g_path;
bool g_loaded = false;

// Built-in keys. Values = defaults; the note is written as a comment above the key.
struct Default {
    const char* key;
    const char* value;
    const char* note;
};
const Default kDefaults[] = {
    // Old trainer names (kevin-wuensche.md "Alte Einstellungsnamen"); ids as in MOD samples/trainer/trainer.hpp.
    {"tp.noclip", "0", "NoClip an/aus (MOD trainer.hpp:2034 Toggle tp.noclip). Startwert aus."},
    {"tp.noclipspeed", "10", "NoClip-Tempo m/s, Start 10 (bauplan 5.2 Z.10: Stufen 2/5/10/25/50/100)"},
    {"veh.boost", "1", "Fahrzeug-Boost an (kevin-wuensche.md Pflicht: Boost bleibt)"},
    {"veh.boostkey", "B", "Boost-Taste: B/Kreis (entscheidungen.md 08.12. 'Fahrzeug-Boost bleibt auf B/Kreis'); Format legt Paket B fest"},
    {"veh.boostkmh", "144", "Boost-Tempo km/h, 20-540 (MOD trainer.hpp:1724 nimmt m/s; Kevin 11.12.: Anzeige in km/h, intern /3.6)"},
    {"settings.noclipfoot", "0", "NoClip zu Fuss erlaubt; gesperrt bis Testplan 8-4 (bauplan 5.2 Z.0, K2)"},
    // bauplan keys
    {"noclip.maxstep", "2.0", "Sprungdeckel m pro Tick (bauplan 5.2 Z.6, Kevin K4)"},
    {"noclip.tapwindow", "1200", "4x-Tippen Zeitfenster ms (bauplan 4.5 Regel 5, design 2.5)"},
    {"noclip.tap_hold", "1", "NoClip-Geste nur mit gehaltenem A/Kreuz (Kevin 10.12.); 0 = alte 4x-Tipp-Geste"},
    {"noclip.speeds", "2,5,10,25,50,100", "NoClip-Tempostufen m/s (bauplan 5.2 Z.10)"},
    {"debug.inputprobe", "0", "Tasten-Spion: 1 = input-probe-Zeilen ins Log (bauplan 4.3, Testplan 8-1)"},
};

Entry* FindEntry(const char* key) {
    for (auto& e : g_entries)
        if (e.key == key) return &e;
    return nullptr;
}

void Trim(std::string& s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    s.erase(0, i);
}

// 10.12.: changes only mark the file dirty; Flush() (called every tick by ScriptMain) writes it at most every
// kFlushMs. Quelle: r17-mod (our fork of modpapi/scripthook-vi) commit 57e6fab, samples/trainer/trainer.hpp:4946-4951
// StepAutosave (writes changed settings at most once per 1000 ms from the script tick); here 500 ms.
constexpr std::uint32_t kFlushMs = 500;
bool g_dirty = false;
int g_pending = 0;          // changes since the last write (log only)
std::uint32_t g_lastWrite = 0;

std::string Serialize() {
    std::string out = "# Ultimate Trainer - Einstellungen. Wird bei jeder Aenderung sofort neu geschrieben.\n"
                      "# Format: schluessel wert. Datei loeschen = Standardwerte.\n";
    for (const auto& e : g_entries) {
        if (!e.note.empty()) out += "# " + e.note + "\n";
        out += e.key + " " + e.value + "\n";
    }
    return out;
}

// Quelle: r17-mod commit 57e6fab, samples/trainer/trainer.hpp:2437-2452 SaveSettingsNow - write "<file>.tmp" first,
// then remove the old file and rename, so a crash mid-write leaves one of the two whole (Load falls back to .tmp).
// Format idea unchanged: Chiev trainer.hpp:4714-4727 (whole file rewritten).
bool Save() {
    if (g_path.empty()) return false;
    const std::string text = Serialize(), tmp = g_path + ".tmp";
    std::FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) {
        log::Line("settings save FAILED (open) path=%s", tmp.c_str());
        return false;
    }
    bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    ok = std::fclose(f) == 0 && ok;
    if (!ok) {
        log::Line("settings save FAILED (write) path=%s", tmp.c_str());
        return false;
    }
    std::remove(g_path.c_str());
    if (std::rename(tmp.c_str(), g_path.c_str()) != 0) {
        log::Line("settings save FAILED (rename) path=%s", g_path.c_str());
        return false;
    }
    return true;
}

bool SetRaw(const char* key, const std::string& v) {
    Entry* e = FindEntry(key);
    if (!e) {
        log::Line("settings set %s refused: unknown key", key);
        return false;
    }
    if (e->value == v) return true;
    e->value = v;
    g_dirty = true;
    ++g_pending;
    log::Line("settings %s = %s queued", key, v.c_str());
    return true;
}

}  // namespace

void Load(const std::string& path) {
    g_path = path;
    g_entries.clear();
    int read = 0;
    // Quelle (Idee): Chiev trainer.hpp:4586-4607 - fopen "r", fgets per line, parse "name value".
    // Missing file -> "<file>.tmp" left by an interrupted save (r17-mod 57e6fab trainer.hpp:2379-2386).
    std::FILE* f = std::fopen(path.c_str(), "r");
    const bool fromTmp = !f && (f = std::fopen((path + ".tmp").c_str(), "r")) != nullptr;
    if (fromTmp) log::Line("settings file missing, reading %s.tmp (interrupted save)", path.c_str());
    if (f) {
        char buf[512];
        while (std::fgets(buf, sizeof(buf), f)) {
            std::string line = buf;
            Trim(line);
            if (line.empty() || line[0] == '#') continue;
            std::size_t sp = line.find_first_of(" \t");
            std::string key = line.substr(0, sp), value;
            if (sp != std::string::npos) {
                value = line.substr(sp + 1);
                Trim(value);
            }
            if (Entry* e = FindEntry(key.c_str())) e->value = value;
            else g_entries.push_back({key, value, ""});
            ++read;
        }
        std::fclose(f);
    }
    bool added = false;
    for (const auto& d : kDefaults) {
        if (Entry* e = FindEntry(d.key)) e->note = d.note;
        else {
            g_entries.push_back({d.key, d.value, d.note});
            added = true;
        }
    }
    g_loaded = true;
    if (added || fromTmp) {
        bool ok = Save();
        g_lastWrite = 0;
        if (!ok) g_dirty = true;
    }
    log::Line("settings loaded n=%zu from_file=%d added_defaults=%d path=%s", g_entries.size(), read, added ? 1 : 0, path.c_str());
}

const std::string& Path() { return g_path; }
std::size_t Count() { return g_entries.size(); }

void Define(const char* key, const char* defaultValue, const char* note) {
    if (Entry* e = FindEntry(key)) {
        if (note && e->note.empty()) e->note = note;
        return;
    }
    g_entries.push_back({key, defaultValue ? defaultValue : "", note ? note : ""});
    if (g_loaded) g_dirty = true;  // written by the next Flush (startup: many Defines -> one write)
}

void Flush(std::uint32_t nowMs, bool force) {
    if (!g_dirty) return;
    if (!force && g_lastWrite != 0 && nowMs - g_lastWrite < kFlushMs) return;
    g_lastWrite = nowMs ? nowMs : 1;
    if (Save()) {
        log::Line("settings saved changes=%d path=%s", g_pending, g_path.c_str());
        g_dirty = false;
        g_pending = 0;
    }
}

bool Has(const char* key) { return FindEntry(key) != nullptr; }

std::string GetStr(const char* key, const char* def) {
    const Entry* e = FindEntry(key);
    return e ? e->value : std::string(def ? def : "");
}

bool GetBool(const char* key, bool def) {
    const Entry* e = FindEntry(key);
    if (!e) return def;
    const std::string& v = e->value;
    if (v == "1" || v == "on" || v == "true" || v == "yes") return true;
    if (v == "0" || v == "off" || v == "false" || v == "no") return false;
    return def;
}

int GetInt(const char* key, int def) {
    const Entry* e = FindEntry(key);
    if (!e || e->value.empty()) return def;
    char* end = nullptr;
    long v = std::strtol(e->value.c_str(), &end, 0);
    return (end && *end == 0) ? static_cast<int>(v) : def;
}

float GetFloat(const char* key, float def) {
    const Entry* e = FindEntry(key);
    if (!e || e->value.empty()) return def;
    char* end = nullptr;
    float v = std::strtof(e->value.c_str(), &end);
    return (end && *end == 0) ? v : def;
}

bool SetBool(const char* key, bool v) { return SetRaw(key, v ? "1" : "0"); }
bool SetInt(const char* key, int v) { return SetRaw(key, std::to_string(v)); }
bool SetFloat(const char* key, float v) {
    char b[32];
    std::snprintf(b, sizeof(b), "%g", static_cast<double>(v));
    return SetRaw(key, b);
}
bool SetStr(const char* key, const std::string& v) { return SetRaw(key, v); }

}  // namespace ut::settings
