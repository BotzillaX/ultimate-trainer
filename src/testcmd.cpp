// Ultimate Trainer - test command file shvi\ultimate_cmd.txt (owner: Paket A). GPL-3.0-or-later, see LICENSE.
//
// Quelle: MOD samples/trainer/trainer_main.cpp:189-218 (CommandFile, GPL-3; same idea in Chiev
// samples/trainer/trainer_main.cpp:263, 415 per bauplan §3). Written in our own structure.
//
// File format (bauplan §3 testcmd.cpp): one command per line, '#' = comment. Read every 500 ms while the
// player ped exists, then deleted. Nothing happens while the file does not exist.
//   <feature id> [on|off|number]   run a registered feature (features.h), logs "ut: feat …"
//   <settings key> <value>         when no feature has that id but the key exists: set + save it
//   wait <ms>                      pause before the next line
// Not taken over from MOD: "call NAME …" (raw native_init/push) - bauplan §3: natives only through natives_full.hpp.
// Log per command: "ut: cmd <id> <arg> -> ok|refused|set|unknown".
#include "features.h"
#include "log.h"
#include "modules.h"
#include "settings.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace ut::testcmd {
namespace {

std::string g_path;
std::vector<std::pair<std::string, std::string>> g_queue;
std::uint32_t g_lastPoll = 0, g_resumeAt = 0;

// Quelle: MOD samples/trainer/trainer_main.cpp:42-61 (ReadLines with fgets, stdio)
bool ReadLines(const std::string& path, std::vector<std::string>& out) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::string line;
    char buf[512];
    while (std::fgets(buf, sizeof(buf), f)) {
        line += buf;
        if (!line.empty() && line.back() == '\n') {
            line.pop_back();
            out.push_back(std::move(line));
            line.clear();
        }
    }
    if (!line.empty()) out.push_back(std::move(line));
    std::fclose(f);
    return true;
}

void Run(TickCtx& c, const std::string& id, const std::string& arg) {
    if (Feature* f = FindFeature(id)) {
        bool ok = ActivateFeature(*f, c, arg, "cmd");
        log::Line("cmd %s %s -> %s", id.c_str(), arg.c_str(), ok ? "ok" : "refused");
        return;
    }
    if (settings::Has(id.c_str())) {
        bool ok = settings::SetStr(id.c_str(), arg);
        log::Line("cmd %s %s -> %s", id.c_str(), arg.c_str(), ok ? "set" : "refused");
        return;
    }
    log::Line("cmd %s %s -> unknown", id.c_str(), arg.c_str());
}

}  // namespace

void Init(const std::string& path) {
    g_path = path;
    g_queue.clear();
}

// Quelle: MOD samples/trainer/trainer_main.cpp:192-217 (CommandFile::Step: poll 500 ms, queue, remove, "wait")
void Step(TickCtx& c) {
    const std::uint32_t now = c.nowMs;
    if (g_queue.empty() && now - g_lastPoll > 500) {
        g_lastPoll = now;
        std::vector<std::string> lines;
        if (!ReadLines(g_path, lines)) return;
        for (std::string& line : lines) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            char id[96] = {}, arg[96] = {};
            if (std::sscanf(line.c_str(), "%95s %95s", id, arg) >= 1) g_queue.emplace_back(id, arg);
        }
        std::remove(g_path.c_str());
        log::Line("cmd file read: %zu command(s)", g_queue.size());
    }
    while (!g_queue.empty() && now >= g_resumeAt) {
        auto [id, arg] = g_queue.front();
        g_queue.erase(g_queue.begin());
        if (id == "wait") {
            g_resumeAt = now + static_cast<std::uint32_t>(std::atoi(arg.c_str()));
            return;
        }
        Run(c, id, arg);
    }
}

}  // namespace ut::testcmd
