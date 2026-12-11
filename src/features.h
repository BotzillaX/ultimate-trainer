// Ultimate Trainer - feature registry (owner: Paket A; implementation in tick.cpp). GPL-3.0-or-later.
//
// Idea of a registry where each feature names the natives it needs and is shown OK / EXP / BLOCKED(reason):
// MOD samples/trainer/trainer.hpp:1-14, :180-205 (struct Feature), :272-300 (Refresh via native_exists);
// bauplan §6 (status B/E + Beleg, Chiev docs/TRAINER.md lines). Written in our own structure.
//
// Usage (in a module Init, e.g. f_vehicle.cpp VehicleInit):
//   ut::Feature f;
//   f.id = "veh.boostspeed"; f.label = "Boost-Tempo"; f.cat = ut::Category::Vehicle;
//   f.status = ut::Status::B; f.beleg = "CH docs/TRAINER.md:179; MOD trainer.hpp:1724";
//   f.kind = ut::Kind::Float; f.f = 40; f.fmin = 5; f.fmax = 150; f.fstep = 5;
//   f.settingKey = "veh.boostspeed";      // value is loaded from / saved to ultimate_settings.txt
//   f.run = [](ut::TickCtx& c, ut::Feature& self) { ...; return true; };
//   ut::RegisterFeature(std::move(f));
#pragma once
#include "context.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ut {

// Main menu order = design.md §4.
enum class Category : std::uint8_t { Active, Favorites, TeleportNoclip, Vehicle, VehicleSpawn, Player, Weapons, World, Misc, Settings, Test };
const char* CategoryName(Category c);

// bauplan §6: B = confirmed in game on larp+SHVI (Chiev TRAINER.md), E = experimental.
enum class Status : std::uint8_t { B, E };
enum class Kind : std::uint8_t { Action, Toggle, Int, Float, Choice };

struct Feature {
    std::string id;     // stable id, also the test command name (ultimate_cmd.txt) and the log name
    std::string label;  // menu text (German)
    Category cat = Category::Misc;
    Status status = Status::E;
    std::string beleg;  // source, "Datei:Zeile" (bauplan §6) - required
    Kind kind = Kind::Action;
    // Extension for the menu (fragen.md [11:10] BAU-B -> BAU-A; added by Paket D2, defaults keep old code unchanged):
    bool confirm = false;  // dangerous action: the menu asks for a second press (design.md 5.1 "Zweimal-Druecken")
    std::string desc;      // two-line description for the menu (design.md 3.2); empty = menu shows status + beleg

    // Requirements, checked every 2 s by RefreshFeatures (MOD trainer_main.cpp:277-279 looks again every 2 s).
    std::vector<const char*> needs;  // native names (natives_full.hpp) that must be bound (ABI 1.5 native_exists)
    bool needsCoreK1 = false;        // needs core ABI >= 1.10 (move guard / owner tick, bauplan §2)
    std::string staticBlock;         // known not to work: always blocked with this reason

    std::string settingKey;          // optional: value persisted under this key (Toggle/Int/Float/Choice)
    bool tickWhileOn = false;        // Toggle: call tick every frame while on

    // state
    bool on = false;
    int i = 0, imin = 0, imax = 0, istep = 1;
    float f = 0.0f, fmin = 0.0f, fmax = 0.0f, fstep = 0.1f;
    std::vector<std::string> options;  // Choice
    std::string blocked;               // empty = usable; else the reason (set by RefreshFeatures)

    // behaviour. run: Action = do it; Toggle/value = apply the current value. Return true = done.
    // It may fill `readback` (getter value after the action, bauplan §7) - logged with the feat line.
    std::function<bool(TickCtx&, Feature&)> run;
    std::function<void(TickCtx&, Feature&)> tick;  // every tick while on (tickWhileOn)
    std::string readback;
};

// Registry (all script fiber only).
Feature& RegisterFeature(Feature f);  // loads the persisted value when settingKey is set
std::vector<Feature>& Features();
Feature* FindFeature(const std::string& id);
void RefreshFeatures();               // re-checks needs -> blocked; logs "ut: features …" when it changed
std::string FeatureValueText(const Feature& f);
// Sets the value from text ("on"/"off"/number; empty = keep) and runs it; logs "ut: feat <id> = <v> ok|blocked(..)".
// `by` names the caller for the log (menu, cmd, key). Saves settingKey. Returns true when run returned true.
bool ActivateFeature(Feature& f, TickCtx& c, const std::string& arg, const char* by);

}  // namespace ut
