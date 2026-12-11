// Ultimate Trainer - direkter Pad-Leser (owner: Paket B). GPL-3.0-or-later, see LICENSE.
// Siehe pad_direct.h. Alles hier ist aus dem alten Trainer übernommen (r17-mod, unser Fork von ScriptHook VI,
// GPL-3), jede Stelle mit "Quelle: r17-mod samples/trainer/<Datei>:<Zeile>". Die englischen Kommentare sind
// unverändert mitkopiert.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "pad_direct.h"
#include "log.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cwctype>  // towlower (ps_pad.hpp:157 bekam es über windows.h; hier ausdrücklich)

// ====================================================================== PlayStation-HID
// Quelle: r17-mod samples/trainer/ps_pad.hpp:1-193 (1:1, nur in ut::paddirect eingebettet).
// Abhängigkeiten von ps_pad.hpp (ps_pad.hpp:14-15, 59-70): Windows-SDK hidsdi.h/setupapi.h, hid.lib und
// setupapi.lib per #pragma comment, sonst nur die C++-Standardbibliothek. Mehr braucht es nicht.

// Quelle: ps_pad.hpp:1-12 (Herkunft der Bericht-Formate, unverändert):
// PlayStation pads (DualSense, DualSense Edge, DualShock 4) read straight from HID, for the trainer's own buttons
// (Boost on circle, D-pad, L2/R2). They are not XInput devices: without a remapper (Steam Input, DS4Windows) XInput
// never lists them (Kevin 05.12.: switched to a PS5 pad, Boost and the D-pad no-clip stopped working).
//
// Ported from VIctory's own reader, crates/victory-hle/src/modules/gameinput/playstation.rs (upstream-src): which pads
// (vendor 0x054C; products), the report layouts in parse() (offsets of sticks/triggers/buttons per pad, report id and
// transport), the D-pad hat, circle = B, and how a Bluetooth link is told (path holds "{00001124-" or input reports
// longer than 64 bytes). That reader itself is ported from FrancescoGelosoEterea/VIscosity d8db7a0 (gameinput/hid.rs),
// whose layouts are the ones Linux's hid-playstation driver reads.
// [eigene Lösung] only the glue: we open the pad read-only and shared next to the emulator (Windows hands every open
// handle of a HID device its own copy of each input report) and never send it anything: switching a Bluetooth pad to
// its full reports is left to the emulator, both report forms are read.
#include <hidsdi.h>
#include <setupapi.h>

#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "hid.lib")       // Quelle: ps_pad.hpp:69
#pragma comment(lib, "setupapi.lib")  // Quelle: ps_pad.hpp:70

namespace ut::paddirect {
namespace pspad {

// Quelle: ps_pad.hpp:19-26
enum class Kind { None, DualShock4, DualSense };

inline Kind Of(std::uint16_t vendor, std::uint16_t product) {
    if (vendor != 0x054C) return Kind::None;
    if (product == 0x05C4 || product == 0x09CC || product == 0x0BA0) return Kind::DualShock4;
    if (product == 0x0CE6 || product == 0x0DF2) return Kind::DualSense;
    return Kind::None;
}

// Quelle: ps_pad.hpp:28
struct State { bool circle = false, cross = false, square = false, up = false, down = false, left = false, right = false; float l2 = 0, r2 = 0; };

// Quelle: ps_pad.hpp:30-54
// One input report; false for a report of another kind (playstation.rs parse()).
inline bool Parse(Kind pad, const std::uint8_t* r, std::size_t len, bool bluetooth, State& out) {
    if (!len) return false;
    std::size_t sticks, triggers, buttons;
    if (pad == Kind::DualSense && r[0] == 0x01 && !bluetooth) { sticks = 1; triggers = 5; buttons = 8; }
    else if (pad == Kind::DualSense && r[0] == 0x31 && bluetooth) { sticks = 2; triggers = 6; buttons = 9; }
    else if (pad == Kind::DualSense && r[0] == 0x01 && bluetooth) { sticks = 1; triggers = 8; buttons = 5; }
    else if (pad == Kind::DualShock4 && r[0] == 0x01) { sticks = 1; triggers = 8; buttons = 5; }
    else if (pad == Kind::DualShock4 && r[0] == 0x11) { sticks = 3; triggers = 10; buttons = 7; }
    else return false;
    if (len < sticks + 4 || len < triggers + 2 || len < buttons + 3) return false;
    const std::uint8_t b0 = r[buttons], hat = b0 & 0x0F;  // 0 up, clockwise in eighths, 8 and above centred
    State s;
    s.up = hat == 0 || hat == 1 || hat == 7;
    s.right = hat == 1 || hat == 2 || hat == 3;
    s.down = hat == 3 || hat == 4 || hat == 5;
    s.left = hat == 5 || hat == 6 || hat == 7;
    s.circle = (b0 & 0x40) != 0;  // playstation.rs BUTTONS: square 0x10, cross 0x20, circle 0x40 in the first button byte
    s.cross = (b0 & 0x20) != 0;
    s.square = (b0 & 0x10) != 0;
    s.l2 = r[triggers] / 255.0f;
    s.r2 = r[triggers + 1] / 255.0f;
    out = s;
    return true;
}

// Quelle: ps_pad.hpp:74-190
// Scans for PlayStation pads every 2 s on its own thread; one reader thread per pad keeps its latest state.
class Reader {
public:
    static Reader& Get() {
        static Reader* r = new Reader();  // never destroyed: its threads live as long as the game
        return *r;
    }
    // All connected pads merged. false when none sent a report yet.
    bool Now(State& out) {
        std::lock_guard<std::mutex> l(m_);
        bool any = false;
        State all;
        for (auto& [path, p] : pads_) {
            if (!p.have) continue;
            any = true;
            all.circle |= p.s.circle; all.cross |= p.s.cross; all.square |= p.s.square; all.up |= p.s.up; all.down |= p.s.down; all.left |= p.s.left; all.right |= p.s.right;
            all.l2 = all.l2 > p.s.l2 ? all.l2 : p.s.l2;
            all.r2 = all.r2 > p.s.r2 ? all.r2 : p.s.r2;
        }
        out = all;
        return any;
    }
    // For shvi.log: the first time a pad is opened or lost.
    std::vector<std::string> TakeNotes() {
        std::lock_guard<std::mutex> l(m_);
        std::vector<std::string> n;
        n.swap(notes_);
        return n;
    }

private:
    struct Pad { bool have = false; State s; };
    std::mutex m_;
    std::map<std::wstring, Pad> pads_;
    std::vector<std::string> notes_;

    Reader() { std::thread([this] { Scan(); }).detach(); }

    void Note(std::string s) { std::lock_guard<std::mutex> l(m_); notes_.push_back(std::move(s)); }

    static std::vector<std::wstring> HidPaths() {
        std::vector<std::wstring> paths;
        GUID guid;
        HidD_GetHidGuid(&guid);
        HDEVINFO set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (set == INVALID_HANDLE_VALUE) return paths;
        for (DWORD i = 0;; ++i) {
            SP_DEVICE_INTERFACE_DATA itf{};
            itf.cbSize = sizeof(itf);
            if (!SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &itf)) break;
            DWORD size = 0;
            SetupDiGetDeviceInterfaceDetailW(set, &itf, nullptr, 0, &size, nullptr);
            if (!size) continue;
            std::vector<std::uint64_t> buf((size + 7) / 8);
            auto* d = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
            d->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
            if (SetupDiGetDeviceInterfaceDetailW(set, &itf, d, size, nullptr, nullptr)) paths.emplace_back(d->DevicePath);
        }
        SetupDiDestroyDeviceInfoList(set);
        return paths;
    }

    void Scan() {
        for (;;) {
            for (const std::wstring& path : HidPaths()) {
                {
                    std::lock_guard<std::mutex> l(m_);
                    if (pads_.count(path)) continue;
                }
                HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
                if (h == INVALID_HANDLE_VALUE) continue;
                HIDD_ATTRIBUTES a{};
                a.Size = sizeof(a);
                const Kind kind = HidD_GetAttributes(h, &a) ? Of(a.VendorID, a.ProductID) : Kind::None;
                PHIDP_PREPARSED_DATA pre = nullptr;
                HIDP_CAPS caps{};
                bool ok = kind != Kind::None && HidD_GetPreparsedData(h, &pre);
                if (ok) {
                    ok = HidP_GetCaps(pre, &caps) == HIDP_STATUS_SUCCESS && caps.InputReportByteLength > 0;
                    HidD_FreePreparsedData(pre);
                }
                if (!ok) { CloseHandle(h); continue; }
                std::wstring lower = path;
                for (auto& c : lower) c = static_cast<wchar_t>(towlower(c));
                const bool bt = lower.find(L"{00001124-") != std::wstring::npos || caps.InputReportByteLength > 64;
                {
                    std::lock_guard<std::mutex> l(m_);
                    pads_[path] = Pad{};
                }
                Note(std::string("pspad: ") + (kind == Kind::DualSense ? "DualSense" : "DualShock 4") + (bt ? " (Bluetooth)" : " (USB)") + " opened");
                std::thread([this, h, path, kind, bt, n = caps.InputReportByteLength] { ReadLoop(h, path, kind, bt, n); }).detach();
            }
            Sleep(2000);
        }
    }

    void ReadLoop(HANDLE h, std::wstring path, Kind kind, bool bt, USHORT n) {
        std::vector<std::uint8_t> buf(n);
        for (;;) {
            DWORD got = 0;
            if (!ReadFile(h, buf.data(), n, &got, nullptr)) break;  // unplugged or gone
            State s;
            if (Parse(kind, buf.data(), got, bt, s)) {
                std::lock_guard<std::mutex> l(m_);
                Pad& p = pads_[path];
                p.have = true;
                p.s = s;
            }
        }
        CloseHandle(h);
        {
            std::lock_guard<std::mutex> l(m_);
            pads_.erase(path);
        }
        Note("pspad: pad gone");
    }
};

}  // namespace pspad

// ====================================================================== ReadPad
// Quelle: r17-mod samples/trainer/trainer_main.cpp:131-182. Lesen, Schwellen und Zusammenführen unverändert;
// [eigene Lösung] nur: XInput und HID zusätzlich getrennt abgelegt (Direct.xinput / Direct.hid) und die
// XInput-Plätze gezählt, für die Zähler in input.cpp.
// The Xbox controller through XInput (Microsoft docs: XInputGetState; XINPUT_GAMEPAD_B = 0x2000, DPAD_LEFT = 0x0004,
// DPAD_RIGHT = 0x0008, XINPUT_GAMEPAD_TRIGGER_THRESHOLD = 30), loaded at run time so the plugin links nothing new. Docs
// advise against polling empty slots every frame: an empty slot is tried again only every 2 s. All connected pads are merged.
Direct ReadPad(std::uint32_t now) {
    // Quelle: trainer_main.cpp:137-147
    struct Pad { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
    struct State { DWORD packet; Pad pad; };
    using GetState = DWORD(WINAPI*)(DWORD, State*);
    static GetState get = [] {
        HMODULE m = LoadLibraryA("xinput1_4.dll");
        if (!m) m = LoadLibraryA("xinput9_1_0.dll");
        return m ? reinterpret_cast<GetState>(GetProcAddress(m, "XInputGetState")) : nullptr;
    }();
    static std::uint32_t retryAt[4] = {};
    Direct d;
    if (get) {
        PadNow& p = d.xinput;
        // Quelle: trainer_main.cpp:148-163
        for (DWORD i = 0; i < 4; ++i) {
            if (now < retryAt[i]) continue;
            State s{};
            if (get(i, &s) != ERROR_SUCCESS) { retryAt[i] = now + 2000; continue; }
            ++d.xinputPads;  // [eigene Lösung] Zähler xinput_pads
            p.b = p.b || (s.pad.buttons & 0x2000) != 0;
            p.left = p.left || (s.pad.buttons & 0x0004) != 0;
            p.right = p.right || (s.pad.buttons & 0x0008) != 0;
            p.down = p.down || (s.pad.buttons & 0x0002) != 0;  // XINPUT_GAMEPAD_DPAD_DOWN
            p.up = p.up || (s.pad.buttons & 0x0001) != 0;    // XINPUT_GAMEPAD_DPAD_UP
            p.a = p.a || (s.pad.buttons & 0x1000) != 0;      // XINPUT_GAMEPAD_A
            p.x = p.x || (s.pad.buttons & 0x4000) != 0;      // XINPUT_GAMEPAD_X
            p.ltv = std::max(p.ltv, s.pad.lt > 30 ? s.pad.lt / 255.0f : 0.0f);
            p.rtv = std::max(p.rtv, s.pad.rt > 30 ? s.pad.rt / 255.0f : 0.0f);
            p.lt = p.lt || s.pad.lt > 30;
            p.rt = p.rt || s.pad.rt > 30;
        }
    }
    // Quelle: trainer_main.cpp:164-179
    // PlayStation pads (not XInput): circle = B, the D-pad hat, L2/R2, read from HID (ps_pad.hpp).
    pspad::State ps;
    if (pspad::Reader::Get().Now(ps)) {
        PadNow& p = d.hid;
        const float kOn = 30 / 255.0f;  // the same threshold as XINPUT_GAMEPAD_TRIGGER_THRESHOLD
        p.b = p.b || ps.circle;
        p.left = p.left || ps.left;
        p.right = p.right || ps.right;
        p.down = p.down || ps.down;
        p.up = p.up || ps.up;
        p.a = p.a || ps.cross;   // Cross sits where Xbox A does
        p.x = p.x || ps.square;  // Square sits where Xbox X does
        p.ltv = std::max(p.ltv, ps.l2 > kOn ? ps.l2 : 0.0f);
        p.rtv = std::max(p.rtv, ps.r2 > kOn ? ps.r2 : 0.0f);
        p.lt = p.lt || ps.l2 > kOn;
        p.rt = p.rt || ps.r2 > kOn;
    }
    // Quelle: trainer_main.cpp:180 (dort shvi::api()->log, hier log::Line mit "ut: " davor)
    for (const auto& n : pspad::Reader::Get().TakeNotes()) log::Line("%s", n.c_str());

    // Zusammenführen wie im alten ReadPad (dort schrieben XInput und HID in dasselbe PadNow, ODER/Maximum).
    const PadNow& x = d.xinput;
    const PadNow& h = d.hid;
    PadNow& a = d.all;
    a.b = x.b || h.b;
    a.lt = x.lt || h.lt;
    a.rt = x.rt || h.rt;
    a.left = x.left || h.left;
    a.right = x.right || h.right;
    a.down = x.down || h.down;
    a.up = x.up || h.up;
    a.a = x.a || h.a;
    a.x = x.x || h.x;
    a.ltv = std::max(x.ltv, h.ltv);
    a.rtv = std::max(x.rtv, h.rtv);
    return d;
}

}  // namespace ut::paddirect
