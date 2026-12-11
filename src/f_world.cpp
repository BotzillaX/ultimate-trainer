// Ultimate Trainer - world: time, clock, pause (time scale 0), weather. Owner: Paket D2. GPL-3.0-or-later, see LICENSE.
//
// Template: MOD = modpapi/scripthook-vi bfb9a3e samples/trainer/trainer.hpp (GPL-3.0) :2079-2161 (time, weather),
// :2235-2240 (pause). Confirmed in game: CH = Lechefdev/chiev-vi docs/TRAINER.md:121, :148, :155, :171, :178.
//
// Clock freeze ("Uhr anhalten") - Kevin had crashes with the old trainer (kevin-wuensche.md):
//   * PAUSE_CLOCK sets a global flag and then a flag on the CALLING script's instance (0x1429974E0). On a tick that
//     borrowed a script without such an instance the second write faults; the fault left the native lock held and
//     the game stopped (MOD trainer.hpp:2093-2096; CH docs/TRAINER.md:148 "PAUSE_CLOCK faulted without an owning script").
//   * The old trainer's source (D:\VIctory-work\r17-mod\...\samples\trainer\trainer.hpp:4238-4245, 06.12.) notes
//     "PAUSE_CLOCK faulted here on 2026-12-01 15:31 and froze the game" and then held the clock with SET_CLOCK_TIME
//     every frame instead (El1xr idea). Which of the two Kevin's crash was is not proven.
//   * Here: exactly MOD's way - PAUSE_CLOCK once per switch, only on an owner tick (ABI 1.10 script_owner_tick,
//     shvi.h:256-267) -> needsCoreK1. Log lines "ut: clock pause …" before and after the call + a check 20 s later
//     whether the minute moved ("ut: clock pause_check on=… moved=…") = Kevin's test proves it.
// SpawnInit/SpawnTick (f_spawn.cpp) and the owner-tick queue run from here (modules.h has no Spawn entry).
#include "f_spawn.h"
#include "features.h"
#include "log.h"
#include "modules.h"

#include <shvi/natives_full.hpp>
#include <shvi/shvi.hpp>

#include <cstdio>
#include <string>
#include <utility>

namespace ut {
namespace {

namespace N = shvi::nativedb::all;

log::Counters g_clk("clock");
log::Counters g_wx("weather");

constexpr std::uint32_t kReapplyMs = 750;  // MOD trainer.hpp:210 (Hold::Interval period)

struct NamedHash {
    std::uint32_t hash;
    const char* name;
    const char* de;  // German label (presentation only)
};
// Weather types: MOD samples/trainer/trainer_models.inc:1474-1500 (names from ragetools/vi-data@83e3ab2 weather.json),
// same order (the ones scripts set first). German words = presentation.
constexpr NamedHash kWeather[] = {
    {0xCF3A0F21u, "AM_Clear", "Klar (AM)"},           {0x614A1F91u, "SUNNY", "Sonnig"},
    {0x57F53C65u, "AM_Sunny", "Sonnig (AM)"},         {0xD61BDE01u, "FOG", "Nebel"},
    {0x6563BA05u, "AM_VeryFoggy", "Dichter Nebel (AM)"}, {0xF1444588u, "AM_HighPressure_Su", "Hochdruck Sommer (AM)"},
    {0x9033FF87u, "AM_Fog", "Nebel (AM)"},            {0xBB898D2Du, "OVERCAST", "Bedeckt"},
    {0x320D0951u, "HURRICANE", "Hurrikan"},           {0xA0730CC0u, "AM_Clear_Au", "Klar Herbst (AM)"},
    {0xE606165Bu, "AM_Mixed", "Gemischt (AM)"},       {0x03653F47u, "AM_Hurricane", "Hurrikan (AM)"},
    {0x5EBC0DF0u, "AM_Overcast", "Bedeckt (AM)"},     {0x7C1C4A13u, "THUNDERSTORM", "Gewitter"},
    {0xF5A87B65u, "HIGHPRESSURE", "Hochdruck"},       {0x5974E8E5u, "MISTY", "Dunstig"},
    {0x30FDAF5Cu, "CLOUDS", "Wolkig"},                {0x19D4F1D9u, "OVERCASTDARK", "Dunkel bedeckt"},
    {0x995C7F44u, "DRIZZLE", "Nieselregen"},          {0x54A69840u, "RAIN", "Regen"},
    {0xB677829Fu, "THUNDER", "Donner"},               {0xE72679D5u, "SHOWER", "Schauer"},
    {0x75A9E268u, "HAIL", "Hagel"},                   {0xB17F6111u, "SandStorm", "Sandsturm"},
};
constexpr std::uint32_t kWeatherSunny = 0x614A1F91u, kWeatherThunderstorm = 0x7C1C4A13u, kWeatherHurricane = 0x320D0951u;  // MOD :866

// (hash, 1, 1, 0, 0.0, 0, 1) = the form scripts use most; the only one that worked in game (MOD :2122-2125, :867).
void SetWeatherNow(std::uint32_t h) { N::SET_WEATHER_TYPE(h, true, true, false, 0.0f, false, true); }
std::uint32_t WeatherAt(int i) {
    return i >= 0 && i < static_cast<int>(sizeof(kWeather) / sizeof(kWeather[0])) ? kWeather[i].hash : 0;
}

std::string ClockText() {
    char b[16];
    std::snprintf(b, sizeof(b), "%02d:%02d", N::GET_CLOCK_HOURS(), N::GET_CLOCK_MINUTES());
    return b;
}

Feature* F(const char* id) { return FindFeature(id); }

// ------------------------------------------------------------------ clock pause proof [eigene Lösung: Messung]
struct PauseCheck {
    bool pending = false;
    bool on = false;
    std::uint32_t atMs = 0;
    int h = 0, m = 0;
};
PauseCheck g_pauseCheck;

// ------------------------------------------------------------------ world pause proof (MOD :2240 "checked": GET_GAME_TIMER)
struct TimerCheck {
    bool pending = false;
    std::uint32_t atMs = 0;
    std::int32_t timer = 0;
};
TimerCheck g_timerCheck;
std::uint32_t g_lastWeatherHold = 0;

Feature Base(const char* id, const char* label, Kind kind, Status st, const char* beleg) {
    Feature f;
    f.id = id;
    f.label = label;
    f.cat = Category::World;
    f.status = st;
    f.kind = kind;
    f.beleg = beleg;
    return f;
}

void RegisterTime() {
    {
        Feature f = Base("time.hour", "Stunde", Kind::Int, Status::B, "MOD trainer.hpp:2080-2081; CH docs/TRAINER.md:121, :178");
        f.needs = {"SET_CLOCK_TIME", "GET_CLOCK_MINUTES", "GET_CLOCK_HOURS"};
        f.i = 12; f.imin = 0; f.imax = 23; f.istep = 1;
        f.run = [](TickCtx&, Feature& self) {
            N::SET_CLOCK_TIME(self.i, N::GET_CLOCK_MINUTES(), 0, false);
            self.readback = ClockText();
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("time.minute", "Minute", Kind::Int, Status::B, "MOD trainer.hpp:2082-2083; CH docs/TRAINER.md:178");
        f.needs = {"SET_CLOCK_TIME", "GET_CLOCK_HOURS", "GET_CLOCK_MINUTES"};
        f.i = 0; f.imin = 0; f.imax = 59; f.istep = 5;
        f.run = [](TickCtx&, Feature& self) {
            N::SET_CLOCK_TIME(N::GET_CLOCK_HOURS(), self.i, 0, false);
            self.readback = ClockText();
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("time.plus1", "+1 Stunde", Kind::Action, Status::B, "MOD trainer.hpp:2084; CH docs/TRAINER.md:178");
        f.needs = {"ADD_TO_CLOCK_TIME", "GET_CLOCK_HOURS", "GET_CLOCK_MINUTES"};
        f.run = [](TickCtx&, Feature& self) {
            N::ADD_TO_CLOCK_TIME(1, 0, 0);
            self.readback = ClockText();
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("time.minus1", "-1 Stunde", Kind::Action, Status::B, "MOD trainer.hpp:2085-2087; CH docs/TRAINER.md:178");
        f.needs = {"SET_CLOCK_TIME", "GET_CLOCK_HOURS", "GET_CLOCK_MINUTES"};
        f.run = [](TickCtx&, Feature& self) {
            N::SET_CLOCK_TIME((N::GET_CLOCK_HOURS() + 23) % 24, N::GET_CLOCK_MINUTES(), 0, false);
            self.readback = ClockText();
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("time.preset", "Tageszeit", Kind::Choice, Status::B, "MOD trainer.hpp:2088-2092; CH docs/TRAINER.md:178");
        f.needs = {"SET_CLOCK_TIME", "GET_CLOCK_HOURS", "GET_CLOCK_MINUTES"};
        f.options = {"Morgengrauen 06:00", "Morgen 09:00", "Mittag 12:00", "Nachmittag 16:00", "Abend 19:30", "Mitternacht 00:00"};
        f.imin = 0; f.imax = 5;
        f.run = [](TickCtx&, Feature& self) {
            static const int hm[][2] = {{6, 0}, {9, 0}, {12, 0}, {16, 0}, {19, 30}, {0, 0}};
            const int i = self.i < 0 ? 0 : self.i > 5 ? 5 : self.i;
            N::SET_CLOCK_TIME(hm[i][0], hm[i][1], 0, false);
            self.readback = ClockText();
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        // MOD trainer.hpp:2093-2100: once per switch (not held), only on an owner tick.
        Feature f = Base("time.pause", "Uhr anhalten", Kind::Toggle, Status::B,
                         "MOD trainer.hpp:2093-2100; CH docs/TRAINER.md:148 (Owner-Tick), :178");
        f.needs = {"PAUSE_CLOCK", "GET_CLOCK_HOURS", "GET_CLOCK_MINUTES"};
        f.needsCoreK1 = true;
        f.desc = "Haelt die Spieluhr an. Laeuft nur auf einem Owner-Tick (alter Absturz: PAUSE_CLOCK ohne Owner-Skript).";
        f.run = [](TickCtx& c, Feature& self) {
            const bool on = self.on;
            g_clk.Add("pause_requests");
            log::Line("clock pause %s queued at %s (waits for an owner tick)", on ? "on" : "off", ClockText().c_str());
            const std::uint32_t asked = c.nowMs;
            OnOwnerTick("time.pause", [on, asked](TickCtx& o) {
                log::Line("clock pause %s calling PAUSE_CLOCK after %u ms", on ? "on" : "off", o.nowMs - asked);
                N::PAUSE_CLOCK(on, false);
                g_clk.Add("pause_calls");
                g_pauseCheck = PauseCheck{true, on, o.nowMs, N::GET_CLOCK_HOURS(), N::GET_CLOCK_MINUTES()};
                log::Line("clock pause %s done at %02d:%02d", on ? "on" : "off", g_pauseCheck.h, g_pauseCheck.m);
            });
            return true;
        };
        RegisterFeature(std::move(f));
    }
    // Spieltempo / Spieltempo halten (MOD :2101-2105) are D1's player.timescale / player.holdtimescale (f_player.cpp,
    // fragen.md [11:40] BAU-D1): not registered twice here. world.pause restores D1's held speed when it ends.
    {
        // SET_GAME_PAUSED stops the scripts this runs on; speed 0 freezes the world and scripts keep running
        // (MOD trainer.hpp:2235-2240; CH docs/TRAINER.md:155, :228).
        Feature f = Base("world.pause", "Pause (Welt einfrieren)", Kind::Toggle, Status::B,
                         "MOD trainer.hpp:2235-2240; CH docs/TRAINER.md:155, :228");
        f.needs = {"SET_TIME_SCALE", "GET_GAME_TIMER"};
        f.tickWhileOn = true;
        f.run = [](TickCtx& c, Feature& self) {
            // MOD :2239: when pause ends, back to the held speed if "hold" is on, else 1.0 (D1 ids, f_player.cpp).
            const Feature* hold = F("player.holdtimescale");
            const Feature* scale = F("player.timescale");
            N::SET_TIME_SCALE(self.on ? 0.0f : hold && hold->on && scale ? scale->f : 1.0f);
            if (self.on) g_timerCheck = TimerCheck{true, c.nowMs, N::GET_GAME_TIMER()};
            return true;
        };
        // Registered after D1's player.holdtimescale (PlayerInit runs before WorldInit, tick.cpp), so this frame
        // write comes last in TickRegistry and the pause wins while both are on.
        f.tick = [](TickCtx&, Feature&) {
            N::SET_TIME_SCALE(0.0f);
            g_clk.Add("pause_ticks");
        };
        RegisterFeature(std::move(f));
    }
}

void RegisterWeather() {
    const char* kType = "MOD trainer.hpp:2118-2126, trainer_models.inc:1474-1500; CH docs/TRAINER.md:178";
    {
        Feature f = Base("weather.type", "Wetter", Kind::Choice, Status::B, kType);
        f.needs = {"SET_WEATHER_TYPE"};
        for (const auto& w : kWeather) f.options.push_back(std::string(w.de) + " (" + w.name + ")");
        f.imin = 0; f.imax = static_cast<int>(f.options.size()) - 1;
        f.i = 1;  // SUNNY
        f.run = [](TickCtx&, Feature& self) {
            const std::uint32_t h = WeatherAt(self.i);
            if (!h) return false;
            SetWeatherNow(h);
            g_wx.Add("set");
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weather.hold", "Wetter halten", Kind::Toggle, Status::B, "MOD trainer.hpp:2128-2131 (Hold::Interval 750 ms, :210)");
        f.needs = {"SET_WEATHER_TYPE"};
        f.tickWhileOn = true;
        f.run = [](TickCtx&, Feature&) { return true; };
        f.tick = [](TickCtx& c, Feature&) {
            if (c.nowMs - g_lastWeatherHold < kReapplyMs) return;
            g_lastWeatherHold = c.nowMs;
            const std::uint32_t h = WeatherAt(F("weather.type")->i);
            if (h) SetWeatherNow(h);
            g_wx.Add("hold");
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weather.random", "Zufallswetter", Kind::Action, Status::B, "MOD trainer.hpp:2141; CH docs/TRAINER.md:178");
        f.needs = {"SET_RANDOM_WEATHER_TYPE"};
        f.run = [](TickCtx&, Feature&) {
            N::SET_RANDOM_WEATHER_TYPE(false, false);
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weather.clear", "Wetter zuruecksetzen", Kind::Action, Status::B, "MOD trainer.hpp:2142-2145; CH docs/TRAINER.md:178");
        f.needs = {"CLEAR_OVERRIDE_WEATHER", "CLEAR_WEATHER_TYPE_PERSIST"};
        f.run = [](TickCtx&, Feature&) {
            if (Feature* h = F("weather.hold")) h->on = false;  // otherwise the hold puts it back within 750 ms
            N::CLEAR_OVERRIDE_WEATHER();
            N::CLEAR_WEATHER_TYPE_PERSIST();
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        // SET_RAIN alone has no readable effect; the level comes with the weather type (MOD :2146-2155; CH :171).
        Feature f = Base("weather.rain", "Regen (waehlt Wetter)", Kind::Float, Status::B, "MOD trainer.hpp:2146-2155; CH docs/TRAINER.md:171");
        f.needs = {"SET_RAIN", "SET_WEATHER_TYPE", "GET_RAIN_LEVEL"};
        f.f = 0.0f; f.fmin = 0.0f; f.fmax = 1.0f; f.fstep = 0.1f;
        f.desc = "0 = keiner, ab 0,2 Gewitter, ab 0,7 Hurrikan (das Spiel kennt Regen nur ueber das Wetter).";
        f.run = [](TickCtx&, Feature& self) {
            N::SET_RAIN(self.f);
            SetWeatherNow(self.f >= 0.7f ? kWeatherHurricane : self.f >= 0.2f ? kWeatherThunderstorm : kWeatherSunny);
            char b[32];
            std::snprintf(b, sizeof(b), "rain_level=%.2f", static_cast<double>(N::GET_RAIN_LEVEL()));
            self.readback = b;
            return true;
        };
        RegisterFeature(std::move(f));
    }
    {
        Feature f = Base("weather.wind", "Wind (waehlt Wetter)", Kind::Float, Status::B, "MOD trainer.hpp:2156-2161; CH docs/TRAINER.md:171");
        f.needs = {"SET_WIND_SPEED", "SET_WEATHER_TYPE", "GET_WIND_SPEED"};
        f.f = 0.0f; f.fmin = 0.0f; f.fmax = 30.0f; f.fstep = 1.0f;
        f.desc = "unter 6 ruhig, ab 6 Gewitter, ab 20 Hurrikan (Wind kommt ueber das Wetter).";
        f.run = [](TickCtx&, Feature& self) {
            N::SET_WIND_SPEED(self.f);
            SetWeatherNow(self.f >= 20.0f ? kWeatherHurricane : self.f >= 6.0f ? kWeatherThunderstorm : kWeatherSunny);
            char b[32];
            std::snprintf(b, sizeof(b), "wind=%.1f", static_cast<double>(N::GET_WIND_SPEED()));
            self.readback = b;
            return true;
        };
        RegisterFeature(std::move(f));
    }
}

// Proof lines for Kevin's test [eigene Lösung: Messung, kein Eingriff].
void StepChecks(TickCtx& c) {
    if (g_pauseCheck.pending && c.nowMs - g_pauseCheck.atMs >= 20000) {
        g_pauseCheck.pending = false;
        const int h = N::GET_CLOCK_HOURS(), m = N::GET_CLOCK_MINUTES();
        const bool moved = h != g_pauseCheck.h || m != g_pauseCheck.m;
        log::Line("clock pause_check on=%d moved=%d from=%02d:%02d to=%02d:%02d after 20 s", g_pauseCheck.on ? 1 : 0, moved ? 1 : 0,
                  g_pauseCheck.h, g_pauseCheck.m, h, m);
    }
    if (g_timerCheck.pending && c.nowMs - g_timerCheck.atMs >= 3000) {
        g_timerCheck.pending = false;
        log::Line("world pause_check game_timer_moved_ms=%d in 3 s (MOD: 19 ms = frozen)", N::GET_GAME_TIMER() - g_timerCheck.timer);
    }
}

}  // namespace

void WorldInit() {
    RegisterTime();
    RegisterWeather();
    SpawnInit();
}

void WorldTick(TickCtx& c) {
    OwnerWorkStep(c);
    if (Valid(c.ped)) StepChecks(c);
    SpawnTick(c);
}

}  // namespace ut
