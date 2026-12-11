// Ultimate Trainer - log API (owner: Paket A). GPL-3.0-or-later, see LICENSE.
//
// Every line goes through the host's ABI 1.0 log (shvi.h: shvi_api::log) into shvi\shvi.log as
// "[time] [plugin] ut: ...". Prefix "ut:" = bauplan.md §7.
//
//   ut::log::Line("noclip ON target=%s", "veh");          -> "ut: noclip ON target=veh"   (one-off events)
//   ut::log::Feat("veh.boost", "on", true);                -> "ut: feat veh.boost = on ok"  (bauplan §7)
//   static ut::log::Counters g_c("noclip");                -> at most ONE line per second per group:
//   g_c.Add("moves"); g_c.Max("max_step_m_x100", 180);        "ut: noclip moves=31 max_step_m_x100=180 ..."
//
// Threads: Line()/Feat() may be called from any thread - the host log is mutex protected
// (MOD src/core/log.cpp:11,34; MOD src/core/core_main.cpp:192 ApiLog). Counters are NOT thread safe:
// use them only from the script fiber (ScriptMain and the module ticks it calls).
// Never log per tick with Line(); per-tick facts go into Counters (bauplan §7 "Je Sekunde").
#pragma once
#include <shvi/shvi.hpp>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace ut::log {

// printf-style; "ut: " is prepended. Lines are cut at 1000 bytes (host buffer is 2048, MOD src/core/log.cpp:21).
inline void Line(const char* fmt, ...) {
    const shvi_api* a = shvi::api();
    if (!a || !a->log) return;
    char body[1000];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);
    char line[1008];
    std::snprintf(line, sizeof(line), "ut: %s", body);
    a->log(line);
}

// One feature action (bauplan §7): "ut: feat <id> = <value> ok|blocked(<reason>)[ readback=<x>]".
// readback: the getter value read after the action, where Chiev TRAINER.md names a getter (the Ja/Nein proof).
inline void Feat(const char* id, const char* value, bool ok, const char* reason = nullptr, const char* readback = nullptr) {
    if (ok)
        Line("feat %s = %s ok%s%s", id, value ? value : "", readback ? " readback=" : "", readback ? readback : "");
    else
        Line("feat %s = %s blocked(%s)%s%s", id, value ? value : "", reason ? reason : "?", readback ? " readback=" : "",
             readback ? readback : "");
}

// A named group of counters that is written as one "ut: <group> k=v ..." line per second, and only when
// something happened in that second or a gauge changed. [eigene Lösung] built from the host log only.
//   Add(k, d)   sum over the second, reset after the line (e.g. moves, skipped, capped)
//   Max(k, v)   maximum over the second, reset after the line (e.g. dt_max_ms)
//   Set(k, v)   gauge, keeps its value; the line is written when it changed (e.g. menu_open, speed)
//   Text(k, s)  text gauge, like Set (e.g. target=veh, cam=deg)
// The object must live for the whole session (a static or a global): it registers itself.
class Counters {
public:
    explicit Counters(const char* group) : group_(group) { Registry().push_back(this); }
    Counters(const Counters&) = delete;
    Counters& operator=(const Counters&) = delete;

    void Add(const char* key, long long d = 1) { auto& e = Get(key, Kind::Sum); e.v += d; e.touched = true; }
    void Max(const char* key, long long v) {
        auto& e = Get(key, Kind::Max);
        if (!e.touched || v > e.v) e.v = v;
        e.touched = true;
    }
    void Set(const char* key, long long v) { auto& e = Get(key, Kind::Gauge); e.v = v; }
    void Text(const char* key, const char* s) { auto& e = Get(key, Kind::TextGauge); e.s = s ? s : ""; }

    // Writes the line if due; called once per second by tick.cpp for every registered group.
    void Flush() {
        bool due = false;
        for (auto& e : entries_) {
            if ((e.kind == Kind::Sum || e.kind == Kind::Max) && e.touched) due = true;
            if (e.kind == Kind::Gauge && (!e.sent || e.v != e.lastV)) due = true;
            if (e.kind == Kind::TextGauge && (!e.sent || e.s != e.lastS)) due = true;
        }
        if (!due) return;
        std::string out = group_;
        char b[96];
        for (auto& e : entries_) {
            if (e.kind == Kind::TextGauge) {
                out += ' ';
                out += e.key;
                out += '=';
                out += e.s;
            } else {
                std::snprintf(b, sizeof(b), " %s=%lld", e.key, (e.kind == Kind::Max && !e.touched) ? 0LL : e.v);
                out += b;
            }
            e.lastV = e.v;
            e.lastS = e.s;
            e.sent = true;
            if (e.kind == Kind::Sum || e.kind == Kind::Max) { e.v = 0; e.touched = false; }
        }
        Line("%s", out.c_str());
    }

    static std::vector<Counters*>& Registry() { static std::vector<Counters*> r; return r; }
    static void FlushAll() { for (Counters* c : Registry()) c->Flush(); }

private:
    enum class Kind { Sum, Max, Gauge, TextGauge };
    struct Entry {
        const char* key;
        Kind kind;
        long long v = 0, lastV = 0;
        std::string s, lastS;
        bool touched = false, sent = false;
    };
    Entry& Get(const char* key, Kind k) {
        for (auto& e : entries_)
            if (e.key == key || std::strcmp(e.key, key) == 0) return e;
        entries_.push_back(Entry{key, k});
        return entries_.back();
    }
    const char* group_;
    std::vector<Entry> entries_;
};

}  // namespace ut::log
