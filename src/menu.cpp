// Ultimate Trainer - menu (owner: Paket B). GPL-3.0-or-later, see LICENSE.
//
// Look and operation = board\design.md (§2.2 navigation, §3 "Leonida Nacht", §4 categories, §5 safety).
// Drawing: SDK shvi/ui.hpp types (DrawCmd, TextWidth, FitText, Submit) + shvi/vi_ui.hpp EngineBackend, i.e. only
// UI_DRAW_RECT / UI_DRAW_TEXT (MOD sdk/include/shvi/vi_ui.hpp:11-15, bauplan §6). ui::Menu::Layout is NOT used:
// design.md wants tabs, word switches (AN/AUS), badges and a description area -> own layout [Design].
// Text size: a line of `scale` is scale x 0.06 x screen height (MOD src/core/overlay_d3d12.h:24,38 kTextScale).
// Content: the feature register (features.h), categories in design.md §4 order.
#include "menu.h"

#include "f_noclip.h"  // NoclipState() for the pill (design.md §3.7, fragen.md [11:08] PAKET C -> PAKET B (2))
#include "features.h"
#include "input.h"
#include "log.h"
#include "modules.h"
#include "settings.h"

#include <shvi/natives_full.hpp>
#include <shvi/shvi.hpp>
#include <shvi/ui.hpp>
#include <shvi/vi_ui.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;
namespace ui = shvi::ui;
using ui::Color;

// ------------------------------------------------------------------ colours (design.md §3.3)
constexpr Color kPanel{12, 14, 20, 226}, kHead{18, 20, 28, 242}, kTabs{22, 25, 34, 236};
constexpr Color kAccent{255, 94, 122, 255}, kFocus{255, 94, 122, 44}, kFlash{255, 94, 122, 90};
constexpr Color kText{236, 238, 244, 255}, kDim{150, 156, 170, 255}, kLocked{98, 102, 116, 255};
constexpr Color kOn{64, 214, 160, 255}, kOff{74, 78, 92, 255}, kExp{255, 184, 77, 255}, kExpText{24, 20, 10, 255};
constexpr Color kBlk{120, 124, 138, 255}, kBlkText{18, 20, 26, 255}, kDanger{255, 82, 82, 255}, kInfo{110, 168, 255, 255};
constexpr Color kToastBg{16, 18, 26, 235}, kCapEdge{200, 204, 214, 255}, kCapFill{34, 37, 48, 255}, kPillBg{12, 14, 20, 200};

constexpr int kCatCount = static_cast<int>(Category::Test) + 1;
constexpr int kMaxRows = 11;  // design.md §3.2 "max. 11 sichtbar"

// ------------------------------------------------------------------ state
int g_level = 0;  // 0 = main menu, 1 = category (depth max 3, design.md §4; level 3 not needed by any feature yet)
Category g_cat = Category::TeleportNoclip;
int g_rootCursor = 2;
std::array<int, kCatCount> g_cursor{}, g_top{};
int g_rootTop = 0;
bool g_search = false;
std::string g_query;
int g_searchCursor = 0, g_searchTop = 0;
bool g_favRet = false;
int g_favRetLevel = 0;
Category g_favRetCat = Category::TeleportNoclip;
std::vector<std::string> g_favs, g_recent;
std::vector<std::string> g_expOk;  // EXP features confirmed this session (design.md §5.1)
std::string g_confirmId;           // waiting for the second press (EXP or "Alles aus")
std::uint32_t g_confirmUntil = 0;
std::string g_pendId;              // value change waiting to be applied (debounce)
std::uint32_t g_lastStep = 0, g_lastApply = 0;
std::string g_flashId;
std::uint32_t g_flashUntil = 0, g_wrapHold = 0, g_speedHintUntil = 0, g_now = 0;
bool g_started = false;
float g_aspect = 16.0f / 9.0f;
std::uint32_t g_lastAspect = 0;

struct ToastItem {
    menu::ToastKind kind;
    std::string text;
    int count;
    std::uint32_t start, dur;
};
std::vector<ToastItem> g_toasts;

log::Counters g_c("menu");
shvi::vi::EngineBackend g_backend;

// ------------------------------------------------------------------ helpers
const Feature* F(const char* id) { return FindFeature(id); }
int FInt(const char* id, int def) {
    const Feature* f = F(id);
    return f ? (f->kind == Kind::Toggle ? (f->on ? 1 : 0) : f->i) : def;
}
bool FOn(const char* id, bool def) {
    const Feature* f = F(id);
    return f ? f->on : def;
}

std::vector<std::string> SplitList(const std::string& s) {
    std::vector<std::string> v;
    std::size_t i = 0;
    while (i <= s.size()) {
        std::size_t j = s.find(',', i);
        if (j == std::string::npos) j = s.size();
        if (j > i) v.push_back(s.substr(i, j - i));
        i = j + 1;
    }
    return v;
}
std::string JoinList(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += (s.empty() ? "" : ",") + x;
    return s;
}
bool Contains(const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }

std::string Lower(std::string s) {
    for (auto& ch : s)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return s;
}

bool CatVisible(Category c) { return c != Category::Test || FOn("ui.exp", false); }
bool FeatVisible(const Feature& f) { return CatVisible(f.cat); }

// ------------------------------------------------------------------ glyphs (design.md §2.8)
enum class G { A, B, X, Y, LB, RB, LBRB, UD, LR, Down, Search };
struct Seg {
    std::string text;
    Color col;
    bool cap;  // keyboard key cap
};
Seg Glyph(G g) {
    const input::Glyphs dev = input::CurrentGlyphs();
    const bool sym = input::PsGlyphsAllowed();
    if (dev == input::Glyphs::Kbd) {
        switch (g) {
            case G::A: return {"Num 5", kText, true};
            case G::B: return {"Num 0", kText, true};
            case G::X: return {"Num +", kText, true};
            case G::Y: return {"Num *", kText, true};
            case G::LB: return {"Num 7", kText, true};
            case G::RB: return {"Num 9", kText, true};
            case G::LBRB: return {"Num 7/9", kText, true};
            case G::UD: return {"Num 8/2", kText, true};
            case G::LR: return {"Num 4/6", kText, true};
            case G::Down: return {"F4", kText, true};
            case G::Search: return {"Num /", kText, true};
        }
    }
    const bool ps = dev == input::Glyphs::Ps;
    switch (g) {
        // PS colours and Xbox colours: design.md §2.8 table. Never "X" for Kreuz (design.md §2.8).
        case G::A: return ps ? Seg{sym ? "✕" : "Kreuz", {124, 178, 232, 255}, false} : Seg{"A", {93, 194, 30, 255}, false};
        case G::B: return ps ? Seg{sym ? "○" : "Kreis", {255, 107, 107, 255}, false} : Seg{"B", {229, 56, 59, 255}, false};
        case G::X: return ps ? Seg{sym ? "□" : "Quadrat", {229, 143, 198, 255}, false} : Seg{"X", {46, 139, 255, 255}, false};
        case G::Y: return ps ? Seg{sym ? "△" : "Dreieck", {61, 219, 176, 255}, false} : Seg{"Y", {244, 196, 48, 255}, false};
        case G::LB: return {ps ? "L1" : "LB", kText, false};
        case G::RB: return {ps ? "R1" : "RB", kText, false};
        case G::LBRB: return {ps ? "L1/R1" : "LB/RB", kText, false};
        case G::UD: return {sym ? "▲▼" : "↑↓", kText, false};
        case G::LR: return {sym ? "◀▶" : "←→", kText, false};
        case G::Down: return {sym ? "▼" : "↓", kText, false};
        case G::Search: return {"Num /", kText, true};
    }
    return {"?", kText, false};
}

// ------------------------------------------------------------------ painter
struct Painter {
    ui::DrawList list;
    ui::Style st;
    float a = 16.0f / 9.0f;
    explicit Painter(float aspect) : a(aspect) {
        st.textHeight = 0.06f;  // overlay kTextScale (overlay_d3d12.h:38)
        st.aspect = aspect;
    }
    float W(float h) const { return h / a; }  // a length given in screen heights -> screen widths
    void Rect(float x, float y, float w, float h, Color c) {
        ui::DrawCmd d;
        d.kind = ui::DrawCmd::Rect;
        d.x = x;
        d.y = y;
        d.w = w;
        d.h = h;
        d.color = c;
        list.push_back(std::move(d));
    }
    void Text(const std::string& s, float x, float y, float scale, int font, Color c, ui::Align al = ui::Align::Left) {
        if (s.empty()) return;
        ui::DrawCmd d;
        d.kind = ui::DrawCmd::Text;
        d.text = s;
        d.x = x;
        d.y = y;
        d.scale = scale;
        d.font = font;
        d.color = c;
        d.align = al;
        list.push_back(std::move(d));
    }
    // top of a text line of `scale` centred in a band at y with height h (ui.hpp Layout `mid`)
    float Mid(float y, float h, float scale) const { return y + (h - scale * st.textHeight) * 0.5f; }
    float TW(const std::string& s, float scale, int font) const { return ui::TextWidth(s, scale, font, st); }
    std::string Fit(const std::string& s, float maxW, float scale, int font) const { return ui::FitText(s, maxW, scale, font, st); }
};
Color Alpha(Color c, float k) {
    c.a = static_cast<std::uint8_t>(static_cast<float>(c.a) * std::clamp(k, 0.0f, 1.0f));
    return c;
}

// ------------------------------------------------------------------ rows
struct Row {
    // FootInfo: the line "NoClip zu Fuß" (design.md §3.8/§4 Zeile 3). settings.noclipfoot is no feature (fragen.md
    // [11:08] PAKET C -> PAKET B (5)), so the menu draws it itself. Review E 08.12.
    enum K { Cat, Feat, AllOff, Section, Empty, FootInfo } k;
    Category cat;
    std::string id, label;
};
bool Selectable(const Row& r) { return r.k == Row::Cat || r.k == Row::Feat || r.k == Row::AllOff || r.k == Row::FootInfo; }
bool FootAllowed() { return settings::GetBool("settings.noclipfoot", false); }  // K2, read like f_noclip.cpp LoadConfig

int ActiveCount(Category c) {
    int n = 0;
    for (const auto& f : Features())
        if (f.kind == Kind::Toggle && f.on && (c == Category::Active || f.cat == c) && FeatVisible(f)) ++n;
    return n;
}

std::vector<Row> BuildRows() {
    std::vector<Row> rows;
    if (g_search) {
        rows.push_back({Row::Section, g_cat, "", "Suche: " + g_query + "_"});
        const std::string q = Lower(g_query);
        for (const auto& f : Features())
            if (FeatVisible(f) && (q.empty() || Lower(f.label).find(q) != std::string::npos || Lower(f.id).find(q) != std::string::npos))
                rows.push_back({Row::Feat, f.cat, f.id, f.label});
        if (rows.size() == 1) rows.push_back({Row::Empty, g_cat, "", "Kein Treffer"});
        return rows;
    }
    if (g_level == 0) {
        for (int i = 0; i < kCatCount; ++i) {
            const auto c = static_cast<Category>(i);
            if (CatVisible(c)) rows.push_back({Row::Cat, c, "", CategoryName(c)});
        }
        return rows;
    }
    if (g_cat == Category::Active) {
        for (const auto& f : Features())
            if (f.kind == Kind::Toggle && f.on && FeatVisible(f)) rows.push_back({Row::Feat, f.cat, f.id, f.label});
        if (!rows.empty()) rows.push_back({Row::AllOff, g_cat, "", "Alles aus"});
    } else if (g_cat == Category::Favorites) {
        for (const auto& id : g_favs)
            if (const Feature* f = F(id.c_str()); f && FeatVisible(*f)) rows.push_back({Row::Feat, f->cat, f->id, f->label});
        std::vector<Row> rec;
        for (const auto& id : g_recent)
            if (const Feature* f = F(id.c_str()); f && FeatVisible(*f)) rec.push_back({Row::Feat, f->cat, f->id, f->label});
        if (!rec.empty()) {
            rows.push_back({Row::Section, g_cat, "", "ZULETZT"});
            rows.insert(rows.end(), rec.begin(), rec.end());
        }
    } else {
        for (const auto& f : Features())
            if (f.cat == g_cat) rows.push_back({Row::Feat, f.cat, f.id, f.label});
        if (g_cat == Category::World) {
            // Review E 08.12.: Spieltempo (D1 player.timescale/holdtimescale) shown right before Pause. Only the menu
            // order changes; the registration (= tick) order stays, so world.pause still writes last (f_world.cpp).
            auto pause = std::find_if(rows.begin(), rows.end(), [](const Row& x) { return x.id == "world.pause"; });
            if (pause != rows.end()) {
                std::vector<Row> moved;
                for (auto it = rows.begin(); it != rows.end();)
                    if (it->id == "player.timescale" || it->id == "player.holdtimescale") {
                        moved.push_back(*it);
                        it = rows.erase(it);
                    } else {
                        ++it;
                    }
                pause = std::find_if(rows.begin(), rows.end(), [](const Row& x) { return x.id == "world.pause"; });
                rows.insert(pause, moved.begin(), moved.end());
            }
        }
        if (g_cat == Category::TeleportNoclip)
            rows.push_back({Row::FootInfo, g_cat, "", "NoClip zu Fuß (Einstellung settings.noclipfoot)"});
    }
    if (rows.empty()) rows.push_back({Row::Empty, g_cat, "", g_cat == Category::Favorites ? "Noch keine Favoriten" : "Noch keine Einträge"});
    return rows;
}

int& CursorRef() { return g_search ? g_searchCursor : g_level == 0 ? g_rootCursor : g_cursor[static_cast<std::size_t>(g_cat)]; }
int& TopRef() { return g_search ? g_searchTop : g_level == 0 ? g_rootTop : g_top[static_cast<std::size_t>(g_cat)]; }

int Settle(const std::vector<Row>& rows, int i, int dir) {
    const int n = static_cast<int>(rows.size());
    for (int k = 0; k < n; ++k) {
        int j = ((i + dir * k) % n + n) % n;
        if (Selectable(rows[static_cast<std::size_t>(j)])) return j;
    }
    return std::clamp(i, 0, n - 1);
}

Category NextCat(Category c, int dir) {
    int i = static_cast<int>(c);
    for (int k = 0; k < kCatCount; ++k) {
        i = ((i + dir) % kCatCount + kCatCount) % kCatCount;
        if (CatVisible(static_cast<Category>(i))) return static_cast<Category>(i);
    }
    return c;
}

// ------------------------------------------------------------------ feature handling
void SaveFavs() { settings::SetStr("ui.favorites", JoinList(g_favs)); }
void PushRecent(const std::string& id) {
    auto it = std::find(g_recent.begin(), g_recent.end(), id);
    if (it != g_recent.end()) g_recent.erase(it);
    g_recent.insert(g_recent.begin(), id);
    if (g_recent.size() > 5) g_recent.resize(5);
    settings::SetStr("ui.recent", JoinList(g_recent));
}

std::string ArgOf(const Feature& f) {
    char b[32];
    switch (f.kind) {
        case Kind::Toggle: return f.on ? "on" : "off";
        case Kind::Int:
        case Kind::Choice: return std::to_string(f.i);
        case Kind::Float: std::snprintf(b, sizeof(b), "%g", static_cast<double>(f.f)); return b;
        case Kind::Action: return "";
    }
    return "";
}

void Apply(Feature& f, TickCtx& c, const std::string& arg) {
    const bool ok = ActivateFeature(f, c, arg, "menu");  // logs "ut: feat <id> = <v> by=menu ok|blocked(..)"
    g_lastApply = g_now;
    g_flashId = f.id;
    g_flashUntil = g_now + 120;  // design.md §3.4 "Zeile blinkt 120 ms"
    PushRecent(f.id);
    if (!ok) {
        menu::Toast(menu::ToastKind::Err, f.label + ": " + (f.blocked.empty() ? "fehlgeschlagen" : f.blocked));
        return;
    }
    switch (f.kind) {
        case Kind::Toggle: menu::Toast(f.on ? menu::ToastKind::Ok : menu::ToastKind::Info, f.label + ": " + (f.on ? "AN" : "AUS")); break;
        case Kind::Action: menu::Toast(menu::ToastKind::Ok, f.label + ": erledigt"); break;
        default: break;  // value changes: the row shows the value, no toast flood
    }
}

void FlushPending(TickCtx& c, bool force) {
    if (g_pendId.empty() || (!force && g_now - g_lastStep < 250)) return;
    if (Feature* f = FindFeature(g_pendId)) Apply(*f, c, ArgOf(*f));
    g_pendId.clear();
}

bool BlockedToast(const Feature& f, TickCtx& c) {
    if (f.blocked.empty()) return false;
    Feature& m = const_cast<Feature&>(f);
    ActivateFeature(m, c, "", "menu");  // logs blocked(<reason>), runs nothing (features.h)
    menu::Toast(menu::ToastKind::Err, "Gesperrt: " + f.blocked);
    return true;
}

// EXP: first switch-on per session needs a second press (design.md §5.1).
bool NeedsConfirm(const Feature& f) {
    if (f.status != Status::E || Contains(g_expOk, f.id)) return false;
    if (f.kind == Kind::Toggle && f.on) return false;  // switching off never asks
    if (g_confirmId == f.id && g_now < g_confirmUntil) {
        g_expOk.push_back(f.id);
        g_confirmId.clear();
        return false;
    }
    g_confirmId = f.id;
    g_confirmUntil = g_now + 3000;
    menu::Toast(menu::ToastKind::Warn, "Experimentell – kann abstürzen. Nochmal " + Glyph(G::A).text);
    return true;
}

// Feature::confirm (features.h, design.md §5.1 "Zweimal drücken"): first press = row turns red "Nochmal ✕ zum
// Bestätigen" for 3 s, any other key cancels (Handle), the second press runs. Same mechanism as "Alles aus".
// Review E 08.12.: replaces D1's own readback way (veh.explode, veh.delete, misc.cleararea). Only for actions and for
// switching a toggle on.
bool NeedsSecondPress(const Feature& f) {
    if (!f.confirm) return false;
    if (f.kind != Kind::Action && !(f.kind == Kind::Toggle && !f.on)) return false;
    if (g_confirmId == f.id && g_now < g_confirmUntil) {
        g_confirmId.clear();
        return false;
    }
    g_confirmId = f.id;
    g_confirmUntil = g_now + 3000;
    g_c.Add("confirm_asked");
    menu::Toast(menu::ToastKind::Warn, f.label + ": nochmal " + Glyph(G::A).text + " zum Bestätigen");
    return true;
}

void Select(Feature& f, TickCtx& c) {
    if (BlockedToast(f, c)) return;
    if (NeedsConfirm(f)) return;
    if (NeedsSecondPress(f)) return;
    if (f.kind == Kind::Toggle) Apply(f, c, f.on ? "off" : "on");
    else if (f.kind == Kind::Action) Apply(f, c, "");
    else if (f.kind == Kind::Choice && !f.options.empty()) {
        f.i = (f.i + 1) % static_cast<int>(f.options.size());
        Apply(f, c, ArgOf(f));
    }
}

void Adjust(Feature& f, TickCtx& c, int dir, std::uint32_t heldMs) {
    if (f.kind == Kind::Action) return;
    if (BlockedToast(f, c)) return;
    const int mul = heldMs >= 1200 ? 5 : 1;  // design.md §2.3: after 1.2 s the step grows x5
    switch (f.kind) {
        case Kind::Toggle:
            if ((dir > 0) == f.on) return;
            if (dir > 0 && NeedsConfirm(f)) return;
            Apply(f, c, dir > 0 ? "on" : "off");
            return;
        case Kind::Int: {
            int v = f.i + dir * std::max(1, f.istep) * mul;
            if (f.imax > f.imin) v = std::clamp(v, f.imin, f.imax);
            if (v == f.i) return;
            f.i = v;
            break;
        }
        case Kind::Float: {
            float v = f.f + static_cast<float>(dir * mul) * (f.fstep > 0.0f ? f.fstep : 0.1f);
            if (f.fmax > f.fmin) v = std::clamp(v, f.fmin, f.fmax);
            if (v == f.f) return;
            f.f = v;
            break;
        }
        case Kind::Choice: {
            const int n = static_cast<int>(f.options.size());
            if (n <= 0) return;
            f.i = ((f.i + dir) % n + n) % n;
            break;
        }
        default: return;
    }
    // Values change at once on screen; the feature runs at most every 250 ms while held (no log flood).
    if (!g_pendId.empty() && g_pendId != f.id) FlushPending(c, true);
    g_lastStep = g_now;
    if (g_now - g_lastApply >= 250 && g_pendId.empty()) Apply(f, c, ArgOf(f));
    else g_pendId = f.id;
}

void AllOff(TickCtx& c) {
    int n = 0;
    for (auto& f : Features())
        if (f.kind == Kind::Toggle && f.on && f.blocked.empty()) {
            ActivateFeature(f, c, "off", "menu");
            ++n;
        }
    log::Line("menu all_off n=%d", n);
    menu::Toast(menu::ToastKind::Ok, "Alles aus (" + std::to_string(n) + ")");
}

// ------------------------------------------------------------------ input handling
void Handle(TickCtx& c) {
    const Actions& a = c.actions;
    std::vector<Row> rows = BuildRows();
    int& cur = CursorRef();
    cur = Settle(rows, std::clamp(cur, 0, static_cast<int>(rows.size()) - 1), +1);

    // search text (keyboard only, design.md §2.2)
    if (g_search) {
        for (char ch : input::TakeTyped()) {
            if (ch == '\b') {
                if (!g_query.empty()) g_query.pop_back();
            } else if (ch == '\x1b') {
                g_search = false;
            } else if (g_query.size() < 24) {
                g_query += static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
            }
            g_searchCursor = 0;
        }
        if (!g_search) input::SetTextCapture(false);
        rows = BuildRows();
    }

    auto anyOther = [&](Action except) {
        for (std::size_t i = 0; i <= static_cast<std::size_t>(Action::MenuSearch); ++i)
            if (static_cast<Action>(i) != except && a.s[i].pressed) return true;
        return false;
    };
    if (!g_confirmId.empty() && (g_now >= g_confirmUntil || anyOther(Action::MenuSelect))) g_confirmId.clear();  // design.md §5.1

    if (a[Action::MenuSearch].pressed) {
        g_search = !g_search;
        g_query.clear();
        g_searchCursor = 0;
        input::SetTextCapture(g_search);
        input::TakeTyped();
        g_c.Add("search");
        return;
    }
    const int n = static_cast<int>(rows.size());
    auto move = [&](int dir, Action act) {
        int next = cur;
        bool wrapped = false;
        for (int k = 1; k <= n; ++k) {
            int j = cur + dir * k;
            if (j < 0 || j >= n) wrapped = true;
            j = (j % n + n) % n;
            if (Selectable(rows[static_cast<std::size_t>(j)])) {
                next = j;
                break;
            }
        }
        // design.md §2.2: wrap with a short 120 ms brake while held, so holding does not race through
        if (wrapped && input::HeldMs(act) >= 320) {
            if (g_wrapHold == 0) {
                g_wrapHold = g_now + 120;
                return;
            }
            if (g_now < g_wrapHold) return;
        }
        g_wrapHold = 0;
        cur = next;
        g_c.Add("nav");
    };
    if (a[Action::MenuUp].pressed) move(-1, Action::MenuUp);
    if (a[Action::MenuDown].pressed) move(+1, Action::MenuDown);

    const Row& r = rows[static_cast<std::size_t>(std::clamp(cur, 0, n - 1))];
    Feature* f = r.k == Row::Feat ? FindFeature(r.id) : nullptr;

    if (a[Action::MenuLeft].pressed && f) Adjust(*f, c, -1, input::HeldMs(Action::MenuLeft));
    if (a[Action::MenuRight].pressed && f) Adjust(*f, c, +1, input::HeldMs(Action::MenuRight));

    if (a[Action::MenuSelect].pressed) {
        g_c.Add("select");
        if (r.k == Row::Cat) {
            g_level = 1;
            g_cat = r.cat;
        } else if (f) {
            Select(*f, c);
        } else if (r.k == Row::FootInfo) {  // design.md §3.4 "gesperrt: Wählen -> Toast mit Grund, sonst nichts"
            if (FootAllowed()) menu::Toast(menu::ToastKind::Info, "NoClip zu Fuß ist frei (settings.noclipfoot=1)");
            else menu::Toast(menu::ToastKind::Err, "Gesperrt: NoClip zu Fuß erst nach Test 8-4 (K2), settings.noclipfoot");
        } else if (r.k == Row::AllOff) {
            if (g_confirmId == "#alloff" && g_now < g_confirmUntil) {
                g_confirmId.clear();
                AllOff(c);
            } else {
                g_confirmId = "#alloff";
                g_confirmUntil = g_now + 3000;
            }
        }
    }
    if (a[Action::MenuBack].pressed) {
        g_c.Add("back");
        if (g_search) {
            g_search = false;
            input::SetTextCapture(false);
        } else if (g_level == 1) {
            g_level = 0;
            // main-menu cursor onto the category we came from
            const auto root = BuildRows();
            for (int i = 0; i < static_cast<int>(root.size()); ++i)
                if (root[static_cast<std::size_t>(i)].cat == g_cat) g_rootCursor = i;
        } else {
            input::CloseMenu("back");
        }
    }
    if (!g_search && g_level == 1 && (a[Action::MenuTabPrev].pressed || a[Action::MenuTabNext].pressed)) {
        g_cat = NextCat(g_cat, a[Action::MenuTabNext].pressed ? +1 : -1);  // design.md §4: L1/R1 = neighbour category
        g_c.Add("tab");
    }
    if (a[Action::MenuFavToggle].pressed && f) {
        auto it = std::find(g_favs.begin(), g_favs.end(), f->id);
        const bool add = it == g_favs.end();
        if (add) g_favs.push_back(f->id);
        else g_favs.erase(it);
        SaveFavs();
        menu::Toast(menu::ToastKind::Info, f->label + (add ? ": Favorit" : ": kein Favorit mehr"));
        g_c.Add("fav");
    }
    if (a[Action::MenuFavJump].pressed && !g_search) {
        if (g_level == 1 && g_cat == Category::Favorites && g_favRet) {
            g_level = g_favRetLevel;
            g_cat = g_favRetCat;
            g_favRet = false;
        } else {
            g_favRet = true;
            g_favRetLevel = g_level;
            g_favRetCat = g_cat;
            g_level = 1;
            g_cat = Category::Favorites;
        }
        g_c.Add("fav_jump");
    }
}

// ------------------------------------------------------------------ drawing
float Scale() { return static_cast<float>(std::clamp(FInt("ui.scale", 100), 80, 140)) / 100.0f; }

void DrawHelp(Painter& p, float x, float y, float w, float h, float s, const std::vector<std::pair<G, std::string>>& items) {
    const float sc = 0.25f * s;
    const float ty = p.Mid(y, h, sc);
    if (input::CurrentGlyphs() == input::Glyphs::Kbd && input::NumLockOff()) {  // design.md §3.5
        p.Text(p.Fit("NumLock ist aus – Numpad steuert sonst das Steuerkreuz im Spiel", w, sc, 0), x, ty, sc, 0, kExp);
        return;
    }
    float cx = x;
    const float right = x + w;
    int shown = 0;
    for (const auto& [g, label] : items) {
        if (shown >= 5) break;  // design.md §3.5 max 5
        const Seg sg = Glyph(g);
        const float gw = p.TW(sg.text, sc, 1);
        const float lw = p.TW(label, sc, 0);
        const float capPad = sg.cap ? p.W(0.006f * s) : 0.0f;
        const float need = gw + 2 * capPad + p.W(0.006f * s) + lw;
        if (cx + need > right) break;
        if (sg.cap) {
            const float ch = h * 0.66f, cy = y + (h - ch) * 0.5f;
            p.Rect(cx, cy, gw + 2 * capPad, ch, kCapEdge);
            p.Rect(cx + p.W(0.0015f), cy + 0.0015f, gw + 2 * capPad - 2 * p.W(0.0015f), ch - 0.003f, kCapFill);
        }
        p.Text(sg.text, cx + capPad, ty, sc, 1, sg.col);
        cx += gw + 2 * capPad + p.W(0.005f * s);
        p.Text(label, cx, ty, sc, 0, kDim);
        cx += lw + p.W(0.014f * s);
        ++shown;
    }
}

void DrawMenu(Painter& p, const std::vector<Row>& rows) {
    const float s = Scale();
    const float panelW = p.W(0.430f * s);
    const bool rightSide = FInt("ui.side", 0) == 1;
    const float x0 = rightSide ? 1.0f - 0.028f - panelW : 0.028f;  // design.md §3.2
    float y = 0.105f;
    const float padX = p.W(0.016f * s), xr = x0 + panelW - padX;

    // header: title + version, coral accent line (design.md §3.2/§3.8)
    const float hh = 0.058f * s;
    p.Rect(x0, y, panelW, hh, kHead);
    p.Text("ULTIMATE TRAINER", x0 + padX, p.Mid(y, hh, 0.48f * s), 0.48f * s, ui::font::Display, kText);
    p.Text("v1.0", xr, p.Mid(y, hh, 0.22f * s), 0.22f * s, ui::font::Bold, kDim, ui::Align::Right);
    y += hh;
    p.Rect(x0, y, panelW, 0.003f * s, kAccent);
    y += 0.003f * s;

    // tab bar
    const float th = 0.032f * s, tsc = 0.25f * s;
    p.Rect(x0, y, panelW, th, kTabs);
    int k = 0, total = 0;
    const int cur = std::clamp(CursorRef(), 0, static_cast<int>(rows.size()) - 1);
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        if (Selectable(rows[static_cast<std::size_t>(i)])) {
            ++total;
            if (i <= cur) k = total;
        }
    const std::string pos = total ? std::to_string(k) + " / " + std::to_string(total) : "";
    const float posW = p.TW(pos, tsc, 0);
    p.Text(pos, xr, p.Mid(y, th, tsc), tsc, 0, kDim, ui::Align::Right);
    if (g_search || g_level == 0) {
        p.Text(g_search ? "Suche" : "Hauptmenü", x0 + padX, p.Mid(y, th, tsc), tsc, ui::font::Bold, kText);
    } else {
        // previous · CURRENT · next (design.md §3.8 "Aktiv | Fav | TP&NoClip | Fz ›")
        const std::string curName = CategoryName(g_cat);
        const float cw = p.TW(curName, tsc, ui::font::Bold);
        const float avail = panelW - 2 * padX - posW - p.W(0.01f);
        const float side = std::max(0.0f, (avail - cw) * 0.5f - p.W(0.008f));
        const std::string prev = p.Fit(std::string("‹ ") + CategoryName(NextCat(g_cat, -1)), side, tsc, 0);
        const std::string next = p.Fit(std::string(CategoryName(NextCat(g_cat, +1))) + " ›", side, tsc, 0);
        float cx = x0 + padX;
        p.Text(prev, cx, p.Mid(y, th, tsc), tsc, 0, kDim);
        cx += side + p.W(0.008f);
        p.Text(curName, cx, p.Mid(y, th, tsc), tsc, ui::font::Bold, kText);
        p.Rect(cx, y + th - 0.003f * s, cw, 0.003f * s, kAccent);
        p.Text(next, cx + cw + p.W(0.008f), p.Mid(y, th, tsc), tsc, 0, kDim);
    }
    y += th;

    // rows
    const float rh = 0.036f * s, isc = 0.31f * s, vsc = 0.29f * s, bsc = 0.22f * s;
    const int n = static_cast<int>(rows.size());
    const int vis = std::min(kMaxRows, n);
    int& top = TopRef();
    top = std::clamp(top, 0, std::max(0, n - vis));
    int want = cur;
    if (want > 0 && rows[static_cast<std::size_t>(want - 1)].k == Row::Section) --want;  // keep the heading in view (ui.hpp ScrollTop)
    if (want < top) top = want;
    if (cur >= top + vis) top = cur - vis + 1;
    const bool scroll = n > vis;
    const float sbW = scroll ? p.W(0.003f * s) : 0.0f;
    const float rowW = panelW - sbW;
    p.Rect(x0, y, panelW, rh * static_cast<float>(vis), kPanel);
    const bool sym = input::PsGlyphsAllowed();
    for (int row = 0; row < vis; ++row) {
        const int idx = top + row;
        const Row& r = rows[static_cast<std::size_t>(idx)];
        const float ry = y + rh * static_cast<float>(row);
        const bool focus = idx == cur && Selectable(r);
        if (r.k == Row::Section) {
            p.Text(r.label, x0 + padX, p.Mid(ry, rh, bsc) + rh * 0.1f, bsc, ui::font::Bold, kAccent);
            continue;
        }
        if (r.k == Row::Empty) {
            p.Text(r.label, x0 + padX, p.Mid(ry, rh, isc), isc, 0, kDim);
            continue;
        }
        const Feature* f = r.k == Row::Feat ? F(r.id.c_str()) : nullptr;
        if (focus) {
            p.Rect(x0, ry, rowW, rh, (f && g_flashId == f->id && g_now < g_flashUntil) ? kFlash : kFocus);
            p.Rect(x0, ry, p.W(0.005f * s), rh, kAccent);  // focus bar (design.md §3.4)
        }
        const bool blocked = f && !f->blocked.empty();
        Color tc = blocked ? kLocked : kText;
        float right = xr - sbW;
        const float ty = p.Mid(ry, rh, isc);
        if (r.k == Row::Cat) {
            p.Text("›", right, p.Mid(ry, rh, vsc), vsc, 0, kDim, ui::Align::Right);
            right -= p.TW("›", vsc, 0) + p.W(0.008f);
            int cnt = r.cat == Category::Favorites ? static_cast<int>(g_favs.size()) : ActiveCount(r.cat);
            if (cnt > 0) {
                const std::string t = r.cat == Category::Favorites ? std::to_string(cnt) : std::to_string(cnt) + " an";
                p.Text(t, right, p.Mid(ry, rh, vsc), vsc, 0, kDim, ui::Align::Right);
            }
        } else if (r.k == Row::AllOff) {
            if (g_confirmId == "#alloff" && g_now < g_confirmUntil) tc = kDanger;
        } else if (r.k == Row::FootInfo) {
            if (FootAllowed()) {
                p.Text("frei", right, p.Mid(ry, rh, vsc), vsc, 0, focus ? kText : kDim, ui::Align::Right);
                right -= p.TW("frei", vsc, 0) + p.W(0.008f);
            } else {  // badge like a blocked feature (design.md §3.4 "gesperrt")
                tc = kLocked;
                const char* badge = "GESPERRT";
                const float bw = p.TW(badge, bsc, ui::font::Bold) + p.W(0.008f * s), bh = rh * 0.56f, by = ry + (rh - bh) * 0.5f;
                p.Rect(right - bw, by, bw, bh, kBlk);
                p.Text(badge, right - bw * 0.5f, p.Mid(by, bh, bsc), bsc, ui::font::Bold, kBlkText, ui::Align::Center);
                right -= bw + p.W(0.008f);
            }
        } else if (f) {
            // value / switch on the right (design.md §3.4)
            if (f->kind == Kind::Toggle) {
                const float bh = 0.020f * s, bw = p.W(0.040f * s), by = ry + (rh - bh) * 0.5f, bx = right - bw;
                if (f->on) {
                    p.Rect(bx, by, bw, bh, kOn);
                    p.Text("AN", bx + bw * 0.5f, p.Mid(by, bh, bsc), bsc, ui::font::Bold, kBlkText, ui::Align::Center);
                } else {
                    const float t = 0.0015f;
                    p.Rect(bx, by, bw, t, kOff);
                    p.Rect(bx, by + bh - t, bw, t, kOff);
                    p.Rect(bx, by, p.W(t), bh, kOff);
                    p.Rect(bx + bw - p.W(t), by, p.W(t), bh, kOff);
                    p.Text("AUS", bx + bw * 0.5f, p.Mid(by, bh, bsc), bsc, ui::font::Bold, kDim, ui::Align::Center);
                }
                right = bx - p.W(0.008f);
            } else if (f->kind != Kind::Action) {
                std::string v = FeatureValueText(*f);
                if (focus && !blocked) v = "‹ " + v + " ›";
                v = p.Fit(v, rowW * 0.40f, vsc, 0);
                p.Text(v, right, p.Mid(ry, rh, vsc), vsc, 0, focus ? kText : kDim, ui::Align::Right);
                right -= p.TW(v, vsc, 0) + p.W(0.008f);
            }
            if (Contains(g_favs, f->id) && g_cat != Category::Favorites) {
                const std::string star = sym ? "★" : "Fav";
                p.Text(star, right, p.Mid(ry, rh, bsc), bsc, 0, kDim, ui::Align::Right);
                right -= p.TW(star, bsc, 0) + p.W(0.006f);
            }
            // badge EXP / GESPERRT as a word (design.md §3.3 "Zustände nie nur über Farbe")
            const char* badge = blocked ? "GESPERRT" : (f->status == Status::E ? "EXP" : nullptr);
            if (badge) {
                const float bw = p.TW(badge, bsc, ui::font::Bold) + p.W(0.008f * s), bh = rh * 0.56f, by = ry + (rh - bh) * 0.5f;
                p.Rect(right - bw, by, bw, bh, blocked ? kBlk : kExp);
                p.Text(badge, right - bw * 0.5f, p.Mid(by, bh, bsc), bsc, ui::font::Bold, blocked ? kBlkText : kExpText, ui::Align::Center);
                right -= bw + p.W(0.008f);
            }
        }
        float lx = x0 + padX + (focus ? p.W(0.004f * s) : 0.0f);
        if (f && f->kind == Kind::Toggle && f->on && (g_search || g_cat == Category::Favorites || g_cat == Category::Active) &&
            g_level == 1) {
            const float d = 0.008f * s;  // active dot (design.md §3.4)
            p.Rect(lx, ry + (rh - d) * 0.5f, p.W(d), d, kOn);
            lx += p.W(d) + p.W(0.006f);
        }
        std::string label = r.label;
        if (r.k == Row::AllOff && g_confirmId == "#alloff" && g_now < g_confirmUntil) label = "Nochmal " + Glyph(G::A).text + " zum Bestätigen";
        if (f && f->confirm && g_confirmId == f->id && g_now < g_confirmUntil) {  // design.md §5.1 red row (Review E 08.12.)
            label = "Nochmal " + Glyph(G::A).text + " zum Bestätigen";
            tc = kDanger;
        }
        const int face = focus ? ui::font::Bold : ui::font::Regular;
        p.Text(p.Fit(label, right - lx - p.W(0.004f), isc, face), lx, ty, isc, face, tc);
    }
    if (scroll) {
        const float trackH = rh * static_cast<float>(vis);
        p.Rect(x0 + rowW, y, sbW, trackH, {255, 255, 255, 28});
        const float thumbH = std::max(trackH * static_cast<float>(vis) / static_cast<float>(n), rh * 0.5f);
        const float thumbY = y + (trackH - thumbH) * static_cast<float>(top) / static_cast<float>(std::max(1, n - vis));
        p.Rect(x0 + rowW, thumbY, sbW, thumbH, kAccent);
    }
    y += rh * static_cast<float>(vis);

    // description, 2 lines (design.md §3.2/§5.2: blocked entries name the reason)
    const float dh = 0.048f * s, dsc = 0.25f * s;
    p.Rect(x0, y, panelW, dh, kTabs);
    const Row& fr = rows[static_cast<std::size_t>(cur)];
    const Feature* ff = fr.k == Row::Feat ? F(fr.id.c_str()) : nullptr;
    std::string l1, l2;
    if (ff && !ff->blocked.empty()) {
        l1 = "Gesperrt: " + ff->blocked;
        l2 = ff->desc.empty() ? "Quelle: " + ff->beleg : ff->desc;
    } else if (ff && !ff->desc.empty()) {
        // Feature::desc = the 2-line description (design.md §3.2, features.h). Review E 08.12.: break at a space that
        // still fits the panel; the rest goes to line 2 (FitText cuts it there if it is still too long).
        const float maxW = panelW - 2 * padX;
        std::size_t cut = ff->desc.size();
        if (p.TW(ff->desc, dsc, 0) > maxW) {
            cut = 0;
            for (std::size_t i = ff->desc.find(' '); i != std::string::npos; i = ff->desc.find(' ', i + 1)) {
                if (p.TW(ff->desc.substr(0, i), dsc, 0) > maxW) break;
                cut = i;
            }
            if (cut == 0) cut = ff->desc.size();  // no space that fits: FitText shortens line 1
        }
        l1 = ff->desc.substr(0, cut);
        l2 = cut < ff->desc.size() ? ff->desc.substr(cut + 1) : "Quelle: " + ff->beleg;
    } else if (ff) {
        if (ff->status == Status::E) l1 = "Experimentell – beim ersten Einschalten Bestätigung.";
        else l1 = ff->kind == Kind::Toggle ? "Schalter" : ff->kind == Kind::Action ? "Aktion" : "Wert ändern mit " + Glyph(G::LR).text;
        if (ff->confirm) l1 += "  ·  zweimal drücken";
        if (g_search || g_cat == Category::Favorites || g_cat == Category::Active) l1 += "  ·  " + std::string(CategoryName(ff->cat));
        l2 = "Quelle: " + ff->beleg;
    } else if (fr.k == Row::FootInfo) {
        l1 = FootAllowed() ? "NoClip zu Fuß ist freigegeben." : "Gesperrt bis Test 8-4 im Fahrzeug bestanden ist (Kevin K2).";
        l2 = "Schalter: settings.noclipfoot in shvi\\ultimate_settings.txt (0 = gesperrt, 1 = frei)";
    } else if (fr.k == Row::Cat) {
        l1 = std::string(CategoryName(fr.cat));
        int cnt = 0;
        for (const auto& f : Features())
            if (f.cat == fr.cat) ++cnt;
        if (fr.cat != Category::Active && fr.cat != Category::Favorites) l2 = std::to_string(cnt) + " Einträge";
    } else if (fr.k == Row::AllOff) {
        l1 = "Schaltet alle eingeschalteten Optionen aus.";
        l2 = "Zweimal drücken zum Bestätigen.";
    }
    p.Text(p.Fit(l1, panelW - 2 * padX, dsc, 0), x0 + padX, y + dh * 0.08f, dsc, 0, (ff && !ff->blocked.empty()) ? kExp : kText);
    p.Text(p.Fit(l2, panelW - 2 * padX, dsc, 0), x0 + padX, y + dh * 0.52f, dsc, 0, kDim);
    y += dh;

    // help line (design.md §3.5): only what works now
    const float hl = 0.036f * s;
    p.Rect(x0, y, panelW, hl, kHead);
    std::vector<std::pair<G, std::string>> items;
    if (g_search) {
        items = {{G::Search, "Ende"}, {G::A, "Wählen"}, {G::B, "Zurück"}};
    } else if (g_level == 0) {
        items = {{G::A, "Öffnen"}, {G::B, "Schließen"}, {G::UD, "Blättern"}, {G::Y, "Favoriten"}};
    } else {
        if (ff && ff->kind == Kind::Toggle) items.push_back({G::A, "Schalten"});
        else if (ff && ff->kind == Kind::Action) items.push_back({G::A, "Ausführen"});
        else if (fr.k == Row::AllOff) items.push_back({G::A, "Alles aus"});
        else if (fr.k == Row::FootInfo) items.push_back({G::A, "Info"});
        items.push_back({G::B, "Zurück"});
        if (ff && ff->kind != Kind::Action && ff->kind != Kind::Toggle) items.push_back({G::LR, "Wert"});
        if (ff) items.push_back({G::X, "Favorit"});
        items.push_back({G::LBRB, "Reiter"});
    }
    DrawHelp(p, x0 + padX, y, panelW - 2 * padX, hl, s, items);
}


// toasts: top centre, newest on top, alpha fade 150 ms only - no movement, no blinking (design.md §3.6)
void DrawToasts(Painter& p) {
    const float w = p.W(0.36f), h = 0.040f, sc = 0.0165f / 0.06f;
    float y = 0.070f;
    int shown = 0;
    for (auto it = g_toasts.rbegin(); it != g_toasts.rend() && shown < 3; ++it, ++shown) {
        const std::uint32_t age = g_now - it->start;
        float k = 1.0f;
        if (age < 150) k = static_cast<float>(age) / 150.0f;
        else if (age + 150 > it->dur) k = static_cast<float>(it->dur - age) / 150.0f;
        const Color strip = it->kind == menu::ToastKind::Ok ? kOn : it->kind == menu::ToastKind::Warn ? kExp
                          : it->kind == menu::ToastKind::Err ? kDanger : kInfo;
        const float x = 0.5f - w * 0.5f;
        p.Rect(x, y, w, h, Alpha(kToastBg, k));
        p.Rect(x, y, p.W(0.005f), h, Alpha(strip, k));
        std::string t = it->text + (it->count > 1 ? "  ×" + std::to_string(it->count) : "");
        p.Text(p.Fit(t, w - p.W(0.024f), sc, 0), x + p.W(0.014f), p.Mid(y, h, sc), sc, 0, Alpha(kText, k));
        y += h + 0.006f;
    }
}

// NoClip pill: "NOCLIP [stage boxes] 10 m/s", coral + "BOOST ×4" while boost is held (design.md §3.7).
// Stage boxes are rectangles (no glyph risk). Review E 08.12.: speed, stage, boost and "Sprung gedeckelt" come from
// Paket C's ut::NoclipState() (f_noclip.h, fragen.md [11:08] PAKET C -> PAKET B (2)); the settings are only the
// fall-back while NoClip holds nothing yet (speedCount 0).
void DrawPill(Painter& p, const TickCtx& c) {
    const NoclipHud& hud = NoclipState();
    float speed = settings::GetFloat("tp.noclipspeed", 10.0f);
    std::vector<float> st;
    int stage = 0;
    if (hud.speedCount > 0) {
        speed = hud.speed;
        st.assign(static_cast<std::size_t>(hud.speedCount), 0.0f);
        stage = std::clamp(hud.speedIndex, 0, hud.speedCount - 1);
    } else {
        for (const auto& t : SplitList(settings::GetStr("noclip.speeds", "2,5,10,25,50,100"))) st.push_back(std::strtof(t.c_str(), nullptr));
        if (st.empty()) st = {2, 5, 10, 25, 50, 100};
        for (int i = 0; i < static_cast<int>(st.size()); ++i)
            if (std::abs(st[static_cast<std::size_t>(i)] - speed) < std::abs(st[static_cast<std::size_t>(stage)] - speed)) stage = i;
    }
    const bool boost = hud.on ? hud.boost : c.actions[Action::NoclipBoost].down;
    if (c.actions[Action::NoclipSpeedDown].pressed || c.actions[Action::NoclipSpeedUp].pressed) g_speedHintUntil = g_now + 1000;

    const float h = 0.034f, y = 0.022f, sc = 0.24f, pad = p.W(0.012f);
    char sp[48], bx[40];
    // Tempo hoechstens 60 m/s wie im alten Trainer (r17-mod trainer.hpp:2721-2722): die Pille zeigt, was wirklich fliegt.
    std::snprintf(sp, sizeof(sp), "%g m/s", static_cast<double>(std::min(speed, hud.maxSpeed)));
    // Sprint (×2) und B-Boost (×noclip.boost) im selben Feld; "lädt" wenn die Streaming-Bremse anhält. [eigene Lösung, Design]
    if (hud.on && hud.streamHold) std::snprintf(bx, sizeof(bx), "lädt");
    else if (hud.on && hud.sprint && hud.boost) std::snprintf(bx, sizeof(bx), "SPRINT ×2 · BOOST ×%g", static_cast<double>(hud.boostFactor));
    else if (hud.on && hud.sprint) std::snprintf(bx, sizeof(bx), "SPRINT ×2");
    else std::snprintf(bx, sizeof(bx), "BOOST ×%g", static_cast<double>(hud.boostFactor));
    // design.md §3.7: "Sprung gedeckelt" = small grey mark; the glyph "⏸" is unproven (T4) -> its named fall-back "max".
    const bool capped = hud.on && hud.capped;
    const bool extra = boost || (hud.on && (hud.sprint || hud.streamHold));
    const std::string t1 = "NOCLIP", t2 = sp, t3 = extra ? bx : "", t4 = capped ? "max" : "";
    const float bw = p.W(0.010f), bg = p.W(0.003f), boxes = static_cast<float>(st.size()) * (bw + bg);
    const float w = pad * 2 + p.TW(t1, sc, 1) + pad + boxes + pad + p.TW(t2, sc, 0) + (extra ? pad + p.TW(t3, sc, 1) : 0.0f) +
                    (capped ? pad + p.TW(t4, sc, 0) : 0.0f);
    const float x = 0.5f - w * 0.5f;
    const Color edge = boost ? kAccent : kOn;
    p.Rect(x, y, w, h, kPillBg);
    p.Rect(x, y, p.W(0.005f), h, edge);
    float cx = x + pad;
    p.Text(t1, cx, p.Mid(y, h, sc), sc, 1, boost ? kAccent : kText);
    cx += p.TW(t1, sc, 1) + pad;
    for (int i = 0; i < static_cast<int>(st.size()); ++i) {
        p.Rect(cx, y + h * 0.3f, bw, h * 0.4f, i <= stage ? kOn : kOff);
        cx += bw + bg;
    }
    cx += pad;
    p.Text(t2, cx, p.Mid(y, h, sc), sc, 0, boost ? kAccent : kText);
    cx += p.TW(t2, sc, 0) + pad;
    if (extra) {
        p.Text(t3, cx, p.Mid(y, h, sc), sc, 1, kAccent);
        cx += p.TW(t3, sc, 1) + pad;
    }
    if (capped) p.Text(t4, cx, p.Mid(y, h, sc), sc, 0, kDim);
    if (g_now < g_speedHintUntil) {
        const std::string hint = Glyph(G::LR).text + " Tempo";
        p.Text(hint, 0.5f, y + h + 0.004f, 0.20f, 0, kDim, ui::Align::Center);
    } else if (hud.on && c.nowMs < hud.hintUntilMs) {
        // Belegung wie im alten Trainer (r17-mod trainer.hpp:2698-2722), 6 s nach dem Einschalten unter der Pille.
        // Wörter statt Symbole (Glyphen-Risiko T4, design.md §2.8). [eigene Lösung, Design]
        const input::Glyphs dev = input::CurrentGlyphs();
        const char* hint = dev == input::Glyphs::Kbd ? "WASD fliegen · Leertaste/E hoch · Strg/Q runter · Umschalt ×2"
                           : dev == input::Glyphs::Ps ? "Linker Stick fliegen · R2 hoch · L2 runter · Sprint ×2 · Kreis Boost"
                                                      : "Linker Stick fliegen · RT hoch · LT runter · Sprint ×2 · B Boost";
        p.Text(hint, 0.5f, y + h + 0.004f, 0.20f, 0, kDim, ui::Align::Center);
    }
}

// 4x tap feedback: from tap 2 four small squares top centre (design.md §2.5) - rectangles, no glyph risk.
void DrawTapDots(Painter& p) {
    const int t = input::TapCount();
    if (t < 2) return;
    const float d = 0.010f, gap = p.W(0.008f), w = 4 * p.W(d) + 3 * gap, x = 0.5f - w * 0.5f, y = 0.030f;
    for (int i = 0; i < 4; ++i) p.Rect(x + static_cast<float>(i) * (p.W(d) + gap), y, p.W(d), d, i < t ? kOn : kOff);
}

void RegisterOwnFeatures() {
    auto add = [](const char* id, const char* label, Kind k, int def, int mn, int mx, int step, const char* beleg,
                  std::vector<std::string> opts = {}) -> Feature& {
        Feature f;
        f.id = id;
        f.label = label;
        f.cat = Category::Settings;
        f.status = Status::B;
        f.beleg = beleg;
        f.kind = k;
        if (k != Kind::Action) f.settingKey = id;
        f.on = def != 0;
        f.i = def;
        f.imin = mn;
        f.imax = mx;
        f.istep = step;
        f.options = std::move(opts);
        f.run = [](TickCtx&, Feature&) { return true; };
        return RegisterFeature(std::move(f));
    };
    add("ui.scale", "Menügröße %", Kind::Int, 100, 80, 140, 10, "design.md 3.2 (Idee CH trainer.hpp:3445-3446)");
    add("ui.side", "Menü-Seite", Kind::Choice, 0, 0, 1, 1, "design.md 3.2, Kevin 08.12.: links", {"links", "rechts"});
    add("ui.exp", "Experimentell-Schalter (Test/Beta)", Kind::Toggle, 0, 0, 1, 1, "design.md 4 Zeile 11");
    Feature& t = add("ui.symboltest", "Symbol-Test", Kind::Action, 0, 0, 0, 1, "design.md 2.8 / 6 T4");
    t.run = [](TickCtx&, Feature&) {
        menu::Toast(menu::ToastKind::Info, "Symbol-Test: ✕ ○ □ △ ★ ▲ ▼ ◀ ▶ ‹ › ↑ ↓ ← → ×", 8000);
        return true;
    };
}

}  // namespace

// ================================================================== public
void menu::Toast(ToastKind kind, const std::string& text, std::uint32_t ms) {
    for (auto& t : g_toasts)
        if (t.text == text && g_now - t.start < 2000) {  // design.md §3.6: same text within 2 s -> "x3"
            ++t.count;
            t.start = g_now;
            return;
        }
    const std::uint32_t dur = ms ? ms : (kind == ToastKind::Err ? 4000u : 2500u);
    g_toasts.push_back({kind, text, 1, g_now, dur});
    if (g_toasts.size() > 6) g_toasts.erase(g_toasts.begin());
    g_c.Add("toasts");
    if (kind == ToastKind::Err || kind == ToastKind::Warn) log::Line("menu toast %s %s", kind == ToastKind::Err ? "err" : "warn", text.c_str());
}

void MenuInit() {
    settings::Define("ui.favorites", "", "Favoriten (Feature-IDs, Komma) - design.md 2.2/4");
    settings::Define("ui.recent", "", "Zuletzt benutzt (max 5) - Menue");
    g_favs = SplitList(settings::GetStr("ui.favorites", ""));
    g_recent = SplitList(settings::GetStr("ui.recent", ""));
    RegisterOwnFeatures();
    log::Line("menu init favorites=%zu recent=%zu", g_favs.size(), g_recent.size());
}

void MenuTick(TickCtx& c) {
    g_now = c.nowMs;
    // aspect ratio for H-based widths (design.md §3.2): _GET_ASPECT_RATIO NDB 0xF9F0FE6C20641BA6 verified-medium
    if (g_lastAspect == 0 || g_now - g_lastAspect >= 2000) {
        g_lastAspect = g_now;
        float a = 16.0f / 9.0f;
        if (!Caps().nativeExists || shvi::native_exists("_GET_ASPECT_RATIO")) {
            const float v = N::_GET_ASPECT_RATIO();
            if (v > 1.0f && v < 4.0f) a = v;
        }
        g_aspect = a;
        g_c.Set("aspect_x100", static_cast<long long>(a * 100.0f + 0.5f));
    }
    FlushPending(c, false);
    // drop finished toasts
    g_toasts.erase(std::remove_if(g_toasts.begin(), g_toasts.end(), [](const ToastItem& t) { return g_now - t.start >= t.dur; }),
                   g_toasts.end());

    const bool open = input::MenuOpen();
    if (open && !c.uiHidden) Handle(c);
    if (!input::MenuOpen() && g_search) {
        g_search = false;
        input::SetTextCapture(false);
    }
    if (!g_started && !c.uiHidden) {
        g_started = true;
        // design.md §3.6 start message (6 s)
        menu::Toast(menu::ToastKind::Info, "Ultimate Trainer bereit · Menü: " + Glyph(G::Down).text + " halten + " + Glyph(G::A).text + " · F4", 6000);
    }

    g_c.Set("open", input::MenuOpen() ? 1 : 0);
    g_c.Set("level", g_level);
    g_c.Text("cat", CategoryName(g_cat));
    if (c.uiHidden) return;  // nothing drawn while hidden (design.md §5.3)

    Painter p(g_aspect);
    if (input::MenuOpen()) {
        const auto rows = BuildRows();
        g_c.Set("rows", static_cast<long long>(rows.size()));
        DrawMenu(p, rows);
    }
    if (input::NoclipOn()) DrawPill(p, c);
    else DrawTapDots(p);
    DrawToasts(p);
    if (!p.list.empty()) {
        ui::Submit(g_backend, p.list);  // UI_DRAW_RECT / UI_DRAW_TEXT (vi_ui.hpp:37-45)
        g_c.Max("draw_cmds", static_cast<long long>(p.list.size()));
    }
}

}  // namespace ut
