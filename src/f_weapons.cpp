// Ultimate Trainer - weapons: give (single / category / all), equip, ammo, clip. Owner: Paket D2. GPL-3.0-or-later.
//
// Kevin (kevin-wuensche.md): weapon spawning in the old trainer went badly and the choice was bad -> here a list by
// category with readable names, given the way that is confirmed in game:
//   * Give = VI_GIVE_ITEM_TO_PED_ASYNC through the host's native task call (ABI 1.9 script_native_task) with the
//     game's closed Task type 0x8DD851918FCDCCA4, 48-byte item block as scripts fill it, task pinned 5 s
//     (MOD = modpapi/scripthook-vi bfb9a3e samples/trainer/trainer.hpp:676-711, :741-747, :1654-1661, GPL-3.0;
//     CH = Lechefdev/chiev-vi docs/TRAINER.md:112, :162 "3 to 12 listed weapons", §5). -> needsCoreK1.
//   * Weapon names + categories: enVI (realKarasu/enVI; menu/viper = LGPL-2.1-or-later, Review E 08.12.) menu/viper/mods/examples/trainer/src/logic.rs:138-149
//     (categories) and :173-291 (117 item hashes with names, "read from viper.log", 1.0.2.1) -> weapon_list.inc.
//     37 of the 47 hashes shipped scripts pass (MOD trainer_data.inc:22-69) are in it. Unarmed 0x5595784F is left out
//     like enVI logic.rs:295-297.
//   * Refill = _REFILL_AMMO_IN_CURRENT_PED_WEAPON + SET_PED_AMMO_BY_TYPE(type, 9999, 0) for every listed ammo type
//     (MOD :664-668, :1603-1612; CH TRAINER.md:169-170). Fill clip = GET_BEST_PED_SHORTARM_GUID -> SET_AMMO_IN_CLIP with
//     the 16-byte inventory id (MOD :1613-1633; CH TRAINER.md:157). The SDK wrapper types that argument as a 32-bit
//     hash, so the call goes through shvi::invoke like MOD :1622-1627 does (raw cells, same order).
#include "features.h"
#include "log.h"
#include "modules.h"

#include <shvi/natives_full.hpp>
#include <shvi/shvi.hpp>

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

struct WeaponRow {
    std::uint32_t hash;
    int cat;           // enVI category index (logic.rs:138-149)
    const char* name;  // enVI name
    int line;          // source line in logic.rs
};
#include "weapon_list.inc"

struct AmmoRow {
    std::uint32_t hash;
    const char* name;
    int uses;
};
#include "ammo_types.inc"

log::Counters g_wp("weapons");

constexpr std::uint32_t kReapplyMs = 750;  // MOD trainer.hpp:210 (Hold::Interval)
constexpr int kFillClipRounds = 999;       // MOD trainer.hpp:2493 ("the engine keeps what the clip holds")
constexpr std::uint64_t kGiveItemTask = 0x8DD851918FCDCCA4ull;  // MOD trainer.hpp:685
constexpr std::size_t kGivePerTick = 47;   // MOD "give every listed weapon" gave all 47 kWeapons in one tick (:1658-1661)

// Menu order = Kevin's wish (Pistolen, MPs, Gewehre, Schrotflinten, Scharfschuetzen, Schwere, Wurfwaffen, Nahkampf),
// enVI's machine guns as their own group next to the heavy ones, enVI "Miscellaneous" last. Index = enVI category.
struct CatDef {
    int envi;
    const char* de;
};
constexpr CatDef kCats[] = {
    {1, "Pistolen"}, {2, "Maschinenpistolen"}, {3, "Sturmgewehre"}, {4, "Schrotflinten"}, {6, "Scharfschuetzengewehre"},
    {5, "Maschinengewehre"}, {7, "Schwere Waffen"}, {8, "Wurfwaffen"}, {0, "Nahkampf"}, {9, "Sonstiges (Ausruestung)"},
};
constexpr int kCatCount = static_cast<int>(sizeof(kCats) / sizeof(kCats[0]));

struct Entry {
    std::uint32_t hash;
    std::string label;
};
std::vector<std::vector<Entry>> g_byCat;  // index = kCats index

void BuildLists() {
    g_byCat.assign(kCatCount, {});
    for (int ci = 0; ci < kCatCount; ++ci) {
        auto& list = g_byCat[static_cast<std::size_t>(ci)];
        for (const auto& w : kWeaponRows) {
            if (w.cat != kCats[ci].envi) continue;
            int same = 0;  // enVI has duplicate names (e.g. five "Golf Club"): number them
            for (const auto& e : list)
                if (e.label.rfind(w.name, 0) == 0) ++same;
            std::string label = w.name;
            if (same) label += " (" + std::to_string(same + 1) + ")";
            list.push_back({w.hash, label});
        }
    }
}

const Entry* Selected() {
    const Feature* c = FindFeature("weapon.cat");
    const Feature* s = FindFeature("weapon.sel");
    if (!c || !s || c->i < 0 || c->i >= kCatCount) return nullptr;
    const auto& list = g_byCat[static_cast<std::size_t>(c->i)];
    if (s->i < 0 || static_cast<std::size_t>(s->i) >= list.size()) return nullptr;
    return &list[static_cast<std::size_t>(s->i)];
}

void FillSel(Feature& sel, int cat) {
    sel.options.clear();
    if (cat >= 0 && cat < kCatCount)
        for (const auto& e : g_byCat[static_cast<std::size_t>(cat)]) sel.options.push_back(e.label);
    if (sel.options.empty()) sel.options.emplace_back("(leer)");
    sel.imin = 0;
    sel.imax = static_cast<int>(sel.options.size()) - 1;
    if (sel.i < 0 || sel.i > sel.imax) sel.i = 0;
}

// ------------------------------------------------------------------ give (MOD trainer.hpp:676-711, :741-747)
struct GivePin {
    std::uint64_t pin;
    std::uint32_t until;
};
std::vector<GivePin> g_pins;
std::vector<std::uint32_t> g_queue;  // item hashes still to give
struct GiveCheck {
    bool pending = false;
    std::uint32_t atMs = 0;
    std::vector<std::uint32_t> asked;
    std::string what;
};
GiveCheck g_check;

int TaskState(std::uint64_t task) {  // MOD :700-703 (word 2 bits 16..23), read fault-guarded (SDK shvi.hpp ReadMemory)
    std::uint64_t q[4] = {};
    if (!task || !shvi::sdk::ReadMemory(q, task, sizeof(q))) return -1;
    return static_cast<int>((q[2] >> 16) & 0xFF);
}

void GiveItem(const TickCtx& c, std::uint32_t item) {
    std::uint64_t a[9] = {};
    a[0] = c.ped.lo;
    a[1] = c.ped.hi;
    a[4] = item;
    a[5] = 2ull | (0xFFFFFFFFull << 32);  // count mode 2 + count -1 = the engine's own amount, what scripts pass (MOD :694-695)
    a[6] = 0xE4DF46D5ull << 32;           // reason hash (MOD :696)
    a[7] = 1;                             // flag (MOD :697)
    std::uint64_t task = 0;
    const int rc = shvi::script_native_task(shvi::sdk::EngineHash("VI_GIVE_ITEM_TO_PED_ASYNC"), kGiveItemTask, a, 9, &task);
    g_wp.Add("give_calls");
    if (rc != SHVI_OK || !task) {
        g_wp.Add("give_failed");
        log::Line("weapons give 0x%08X -> status %d task 0x%llX", item, rc, static_cast<unsigned long long>(task));
        return;
    }
    const int st = TaskState(task);  // 3 = accepted, 5 at return = refused at once (MOD :700-706)
    g_wp.Add(st == 5 ? "refused_at_once" : st == 3 ? "accepted" : "state_unknown");
    std::uint64_t pin = 0;
    if (shvi::script_object_pin(task, &pin) == SHVI_OK && pin) g_pins.push_back({pin, c.nowMs + 5000});  // MOD :709-710
    else g_wp.Add("pin_failed");
}

void Enqueue(const TickCtx& c, std::vector<std::uint32_t> items, const std::string& what) {
    g_queue.insert(g_queue.end(), items.begin(), items.end());
    // Read-back 6 s later: how many of the asked items the ped has (idea MOD CountListedWeapons :950-954).
    g_check = GiveCheck{true, c.nowMs, std::move(items), what};
}

void StepGive(TickCtx& c) {
    for (std::size_t i = 0; i < g_pins.size();) {  // MOD :741-747
        if (c.nowMs < g_pins[i].until) { ++i; continue; }
        shvi::script_object_unpin(g_pins[i].pin);
        g_pins.erase(g_pins.begin() + static_cast<std::ptrdiff_t>(i));
    }
    if (!g_queue.empty() && Valid(c.ped)) {
        const std::size_t n = g_queue.size() < kGivePerTick ? g_queue.size() : kGivePerTick;
        for (std::size_t i = 0; i < n; ++i) GiveItem(c, g_queue[i]);
        g_queue.erase(g_queue.begin(), g_queue.begin() + static_cast<std::ptrdiff_t>(n));
    }
    g_wp.Set("pins", static_cast<long long>(g_pins.size()));
    if (g_check.pending && c.nowMs - g_check.atMs >= 6000 && Valid(c.ped)) {
        g_check.pending = false;
        int have = 0;
        for (std::uint32_t h : g_check.asked) have += N::HAS_PED_GOT_WEAPON(c.ped, h, 0, false) ? 1 : 0;
        log::Line("weapons give_check %s asked=%zu have=%d after 6 s", g_check.what.c_str(), g_check.asked.size(), have);
    }
}

// ------------------------------------------------------------------ ammo (MOD trainer.hpp:664-668)
void RefillAmmo(const Ref& ped) {
    N::_REFILL_AMMO_IN_CURRENT_PED_WEAPON(ped);
    for (const auto& a : kAmmoRows)
        if (a.hash) N::SET_PED_AMMO_BY_TYPE(ped, a.hash, 9999, 0u);
}

std::uint32_t g_lastRefill = 0, g_lastInfClip = 0;

// Kevin 11.12.2026: the pump shotgun swung up and down every ~0.79 s in first person; the period matched this
// toggle's 750 ms reapply (vodka log + video, agent ego4). [eigene Loesung] from the calls above and
// GET_PED_AMMO_BY_TYPE (as the read-back of weapon.refill uses it): while on, only top up an ammo type that has
// dropped below what the game kept the last time we filled it; nothing is called while everything is full, and the
// clip refill (_REFILL_AMMO_IN_CURRENT_PED_WEAPON) is no longer repeated - the game reloads from the full reserve.
int g_keptAmmo[sizeof(kAmmoRows) / sizeof(kAmmoRows[0])] = {};
bool g_keptValid = false;

void TopUpAmmo(const Ref& ped) {
    int filled = 0;
    for (std::size_t i = 0; i < sizeof(kAmmoRows) / sizeof(kAmmoRows[0]); ++i) {
        const auto& a = kAmmoRows[i];
        if (!a.hash) continue;
        const int now = N::GET_PED_AMMO_BY_TYPE(ped, a.hash);
        if (g_keptValid && now >= g_keptAmmo[i]) continue;
        N::SET_PED_AMMO_BY_TYPE(ped, a.hash, 9999, 0u);
        g_keptAmmo[i] = N::GET_PED_AMMO_BY_TYPE(ped, a.hash);
        ++filled;
    }
    g_keptValid = true;
    if (filled) g_wp.Add("autorefill_topup");
}

Feature Base(const char* id, const char* label, Kind kind, Status st, const char* beleg) {
    Feature f;
    f.id = id;
    f.label = label;
    f.cat = Category::Weapons;
    f.status = st;
    f.kind = kind;
    f.beleg = beleg;
    return f;
}

const char* kGiveBeleg = "MOD trainer.hpp:676-711, :1654-1661; CH docs/TRAINER.md:112, :162; Namen enVI logic.rs:173-291";

}  // namespace

void WeaponsInit() {
    BuildLists();
    {
        Feature f = Base("weapon.cat", "Waffenart", Kind::Choice, Status::B, "enVI logic.rs:138-149 (Kategorien)");
        for (const auto& c : kCats) f.options.emplace_back(c.de);
        f.imin = 0; f.imax = kCatCount - 1;
        f.run = [](TickCtx&, Feature& self) {
            if (Feature* s = FindFeature("weapon.sel")) {
                s->i = 0;
                FillSel(*s, self.i);
            }
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.sel", "Waffe", Kind::Choice, Status::B, "enVI logic.rs:173-291 (117 Waffen, Namen)");
        FillSel(f, 0);
        f.run = [](TickCtx&, Feature&) { return true; };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.give", "Waffe geben", Kind::Action, Status::B, kGiveBeleg);
        f.needs = {"VI_GIVE_ITEM_TO_PED_ASYNC", "HAS_PED_GOT_WEAPON"};
        f.needsCoreK1 = true;  // ABI 1.9 script_native_task + 1.7 pin (bauplan §2)
        f.run = [](TickCtx& c, Feature& self) {
            const Entry* e = Selected();
            if (!e) { self.readback = "keine Waffe gewaehlt"; return false; }
            Enqueue(c, {e->hash}, e->label);
            char b[32];
            std::snprintf(b, sizeof(b), "0x%08X", e->hash);
            self.readback = e->label + " " + b;
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.givecat", "Ganze Waffenart geben", Kind::Action, Status::B, kGiveBeleg);
        f.needs = {"VI_GIVE_ITEM_TO_PED_ASYNC", "HAS_PED_GOT_WEAPON"};
        f.needsCoreK1 = true;
        f.run = [](TickCtx& c, Feature& self) {
            const Feature* cat = FindFeature("weapon.cat");
            if (!cat || cat->i < 0 || cat->i >= kCatCount) return false;
            std::vector<std::uint32_t> items;
            for (const auto& e : g_byCat[static_cast<std::size_t>(cat->i)]) items.push_back(e.hash);
            self.readback = std::string(kCats[cat->i].de) + " n=" + std::to_string(items.size());
            Enqueue(c, std::move(items), kCats[cat->i].de);
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.giveall", "Alle Waffen geben", Kind::Action, Status::B, kGiveBeleg);
        f.needs = {"VI_GIVE_ITEM_TO_PED_ASYNC", "HAS_PED_GOT_WEAPON"};
        f.needsCoreK1 = true;
        f.desc = "Gibt alle 117 bekannten Waffen und Ausruestung (max. 47 pro Bild, wie MOD).";
        f.run = [](TickCtx& c, Feature& self) {
            std::vector<std::uint32_t> items;
            for (const auto& w : kWeaponRows) items.push_back(w.hash);
            self.readback = "n=" + std::to_string(items.size());
            Enqueue(c, std::move(items), "alle");
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.equip", "Gewaehlte Waffe in die Hand", Kind::Action, Status::B,
                         "MOD trainer.hpp:1649-1652; CH docs/TRAINER.md:185 (equip)");
        f.needs = {"SET_CURRENT_PED_WEAPON", "HAS_PED_GOT_WEAPON"};
        f.run = [](TickCtx& c, Feature& self) {
            const Entry* e = Selected();
            if (!e) return false;
            N::SET_CURRENT_PED_WEAPON(c.ped, e->hash, true, 0, false, false, 4);
            self.readback = std::string("has=") + (N::HAS_PED_GOT_WEAPON(c.ped, e->hash, 0, false) ? "1" : "0");
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.refill", "Munition auffuellen", Kind::Action, Status::B,
                         "MOD trainer.hpp:664-668, :1603-1608; CH docs/TRAINER.md:169-170");
        f.needs = {"_REFILL_AMMO_IN_CURRENT_PED_WEAPON", "SET_PED_AMMO_BY_TYPE", "GET_PED_AMMO_BY_TYPE"};
        f.run = [](TickCtx& c, Feature& self) {
            const std::uint32_t pistol = kAmmoRows[0].hash;  // AMMO_PISTOL as a sample for the read-back
            const int before = N::GET_PED_AMMO_BY_TYPE(c.ped, pistol);
            RefillAmmo(c.ped);
            char b[64];
            std::snprintf(b, sizeof(b), "AMMO_PISTOL %d->%d", before, N::GET_PED_AMMO_BY_TYPE(c.ped, pistol));
            self.readback = b;
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.autorefill", "Munition immer voll", Kind::Toggle, Status::B,
                         "MOD trainer.hpp:1609-1612 (Hold::Interval 750 ms, :210); CH docs/TRAINER.md:169-170");
        f.needs = {"_REFILL_AMMO_IN_CURRENT_PED_WEAPON", "SET_PED_AMMO_BY_TYPE", "GET_PED_AMMO_BY_TYPE"};
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            if (self.on) RefillAmmo(c.ped);
            g_keptValid = false;
            return true;
        };
        f.tick = [](TickCtx& c, Feature&) {
            if (c.nowMs - g_lastRefill < kReapplyMs) return;
            g_lastRefill = c.nowMs;
            TopUpAmmo(c.ped);
            g_wp.Add("autorefill");
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.fillclip", "Magazin fuellen (beste Pistole)", Kind::Action, Status::B,
                         "MOD trainer.hpp:1613-1633; CH docs/TRAINER.md:157");
        f.needs = {"GET_BEST_PED_SHORTARM_GUID", "SET_AMMO_IN_CLIP", "_GET_AMMO_IN_CLIP_BY_INVENTORY_UID"};
        f.run = [](TickCtx& c, Feature& self) {
            alignas(16) std::uint64_t id[2] = {0, 0};
            N::GET_BEST_PED_SHORTARM_GUID(c.ped, shvi_p2u(id), true, true);
            if (!id[0] && !id[1]) { self.readback = "keine Pistole im Inventar"; return false; }
            std::uint64_t before = 0, after = 0;
            N::_GET_AMMO_IN_CLIP_BY_INVENTORY_UID(c.ped, shvi_p2u(&before), shvi_p2u(id));
            // SET_AMMO_IN_CLIP(ped, &inventoryId, rounds): cells as MOD :1623-1627 pushes them.
            shvi::invoke<bool>(shvi::sdk::EngineHash("SET_AMMO_IN_CLIP"), c.ped.lo, c.ped.hi, shvi_p2u(id),
                               static_cast<std::uint64_t>(kFillClipRounds));
            N::_GET_AMMO_IN_CLIP_BY_INVENTORY_UID(c.ped, shvi_p2u(&after), shvi_p2u(id));
            char b[48];
            std::snprintf(b, sizeof(b), "clip %d->%d", static_cast<int>(before), static_cast<int>(after));
            self.readback = b;
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weapon.infclip", "Kein Nachladen (unendl. Magazin)", Kind::Toggle, Status::E,
                         "MOD trainer.hpp:1601-1602 (Hold::Interval); CH docs/TRAINER.md:249 (EXP)");
        f.needs = {"SET_PED_INFINITE_AMMO_CLIP"};
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            N::SET_PED_INFINITE_AMMO_CLIP(c.ped, self.on);
            return true;
        };
        f.tick = [](TickCtx& c, Feature&) {
            if (c.nowMs - g_lastInfClip < kReapplyMs) return;
            g_lastInfClip = c.nowMs;
            N::SET_PED_INFINITE_AMMO_CLIP(c.ped, true);
        };
        RegisterFeature(std::move(f));
    }
}

void WeaponsTick(TickCtx& c) { StepGive(c); }

}  // namespace ut
