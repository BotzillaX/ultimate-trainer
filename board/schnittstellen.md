# Schnittstellen – Besitzer: Bau-Agent A (Gerüst) – Status: fertig

Stand 08.12.2026 10:55. Code: `D:\fdg\ultimate-trainer\src\`. Alle Pakete binden nur diese Header ein.
Lizenz GPL-3.0-or-later (`LICENSE`, `THIRD_PARTY_NOTICES.md`). **MOD** = `D:\VIctory-build\shvi-core-bfb9a3e\src` (modpapi bfb9a3e).
Änderungswünsche an diesen Headern: Zeile in `fragen.md` an „BAU-A“. Andere Pakete ändern die Header nicht.

## 0. Bau
- `cmake -S src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` + `cmake --build build` in einer vcvars64-Shell (VS 2022 BuildTools, MSVC 19.44).
  `shvi_add_mod(ultimate …)` aus `MOD\sdk\cmake\ShviMod.cmake:102`. Ausgabe `build\shvi\plugins\ultimate.asi` (+ .pdb).
- `ctest` im Bauordner = MOD-Offline-Simulator (`shvi_sim`, 300 Bilder, kein Spiel). Prüft: lädt, `ut: load ABI`, `ut: settings loaded`, `ut: started`.
- Neue .cpp-Dateien eines Pakets: in `src\CMakeLists.txt` unter SOURCES nachtragen (Bitte über fragen.md an BAU-A, oder das Paket trägt nur seine Zeile ein).
- **Nie** nach `D:\VIctory-scripthook\shvi\plugins` kopieren (macht der Hauptagent nach Freigabe).

## 1. Dateien und Besitzer
| Datei | Besitzer | Inhalt |
|---|---|---|
| `plugin_main.cpp` | A | `shvi_plugin_load`: ABI, `keyboard_register`, `script_register(ScriptMain)` (MOD trainer_main.cpp:368-374) |
| `tick.cpp` | A | `ScriptMain`-Schleife, Kontext, Feature-Register, Sekunden-Log |
| `settings.cpp/.h` | A | `shvi\ultimate_settings.txt` |
| `testcmd.cpp` | A | `shvi\ultimate_cmd.txt` |
| `log.h`, `context.h`, `actions.h`, `features.h`, `move.h`, `modules.h` | A | gemeinsame Header (dieses Dokument) |
| `input.cpp`, `menu.cpp` | B | Platzhalter von A – B ersetzt sie |
| `move_core.cpp`, `f_noclip.cpp`, `f_teleport.cpp` | C | Platzhalter von A – C ersetzt sie |
| `f_player.cpp`, `f_vehicle.cpp`, `f_weapons.cpp`, `f_world.cpp`, `f_misc.cpp` | D | Platzhalter von A – D ersetzt sie |

## 2. Ablauf pro Tick (`tick.cpp`, `modules.h`)
Einmal beim Start (Script-Fiber): `settings::Load` → `InputInit, MenuInit, NoclipInit, TeleportInit, PlayerInit, VehicleInit, WeaponsInit, WorldInit, MiscInit` → `testcmd::Init` → `RefreshFeatures`.
Jeder Tick: alle 2 s `RefreshFeatures` (MOD trainer_main.cpp:277-279) → Kontext → **`InputTick` (B)** → `NoclipTick`, `TeleportTick` (C) →
`PlayerTick … MiscTick` (D) → Register-Toggles mit `tickWhileOn` → `testcmd::Step` (nur mit gültigem Ped) → **`MenuTick` (B, zeichnet zuletzt)** →
Sekunden-Log → `script_wait(0)`.
- Alle `*Init`/`*Tick` laufen im Script-Fiber: Natives erlaubt, **nur über `natives_full.hpp`** (`namespace N = shvi::nativedb::all;`), kein `script_wait`.
- `InputOnKey(vk, down)` (B) läuft im **Fensterthread** des Spiels: keine Natives, keine Settings, keine Counters – nur Atomics/Queue (shvi.h:120-124).

## 3. Kontext pro Tick (`context.h`)
```cpp
struct TickCtx {
  uint64_t tick; uint32_t nowMs;   // steady_clock ms (MOD trainer_main.cpp:25-28)
  float dt;                        // s seit letztem Tick, UNGEDECKELT -> Bewegung selbst min(dt,0.1) (bauplan §5.2)
  Ref ped, veh; bool inVehicle;    // PLAYER_PED_ID, GET_VEHICLE_PED_IS_USING(ped,false) (MOD trainer.hpp:304-318)
  Ref Target() const;              // Fahrzeug wenn drin, sonst Ped
  Actions actions;                 // von B gefüllt
  bool menuOpen, uiHidden;         // von B gesetzt
};
bool Valid(const Ref&);            // lo||hi != 0 (MOD trainer.hpp:111)
const HostCaps& Caps();            // abiMajor/abiMinor/apiSize, nativeExists (1.5), ownerTick (1.10), noclipAllowed (ABI>=1.10, K1)
```

## 4. Aktionsnamen (`actions.h`) – aus design.md §2.2, §2.6, §2.7
`menu.toggle, menu.up, menu.down, menu.left, menu.right, menu.select, menu.back, menu.tab_prev, menu.tab_next, menu.fav_toggle,
menu.fav_jump, menu.search, noclip.toggle, noclip.move, noclip.forward, noclip.backward, noclip.up, noclip.down, noclip.boost,
noclip.speed_down, noclip.speed_up, noclip.speed_reset, veh.boost`
- Enum `ut::Action::MenuToggle … VehBoost`, `ActionName()`, `ActionFromName()`.
- `ctx.actions[Action::X]` → `ActionState { down, pressed (Flanke), released, x, y, src=pad|kbd }`.
  `noclip.move`: x = links(−)/rechts(+), y = zurück(−)/vor(+). `noclip.forward`: x = 0..1 (RT analog). Digitale Aktionen: x = 1 solange gedrückt.
- **Nur B schreibt**, einmal pro Tick vor allen Features. Welche Taste welche Aktion ist, entscheidet B nach design.md.

## 5. MoveTo (`move.h`) – Paket C implementiert in `move_core.cpp`
```cpp
enum class MoveBy { Noclip, Teleport, Launch };
void MoveTo(const Ref& ent, const Vec3& foot, MoveBy by);   // Vec3 = shvi::nativedb::Vec3
```
Vertrag (bauplan §5.1): `SET_ENTITY_COORDS(ent, p, true, false, false, false, -1.0f)` über den Wrapper, erstes Flag **true**
(MOD trainer.hpp:654-660), `foot` = Fußpunkt. Nur aus einem Tick aufrufen. Zähler `ut: move calls=… by=…` macht C.
**Bis C liefert, ist MoveTo nur deklariert – nicht aufrufen** (sonst Linkfehler).

## 6. Feature-Registrierung (`features.h`, Implementierung `tick.cpp`)
```cpp
ut::Feature f;
f.id = "veh.boostspeed";  f.label = "Boost-Tempo";  f.cat = ut::Category::Vehicle;
f.status = ut::Status::B; f.beleg = "CH docs/TRAINER.md:179; MOD trainer.hpp:1724";   // Pflicht (bauplan §6)
f.kind = ut::Kind::Float; f.f = 40; f.fmin = 5; f.fmax = 150; f.fstep = 5;
f.needs = {"SET_VEHICLE_FORWARD_SPEED"};   // Native-Namen -> native_exists, sonst BLOCKED(Native fehlt: …)
f.needsCoreK1 = false;                     // true: BLOCKED(Kern ABI 1.10 fehlt (K1)) auf Kern 1.7
f.settingKey = "veh.boostspeed";           // Wert aus/in ultimate_settings.txt
f.run = [](ut::TickCtx& c, ut::Feature& self) { …; self.readback = "…"; return true; };
ut::RegisterFeature(std::move(f));         // im eigenen *Init()
```
- Kategorien (Reihenfolge design.md §4): `Active, Favorites, TeleportNoclip, Vehicle, VehicleSpawn, Player, Weapons, World, Misc, Settings, Test`.
- Status: `B` (bestätigt, CH TRAINER.md) / `E` (experimentell). Anzeige BLOCKED, wenn `f.blocked` nicht leer (Grund-Text steht drin).
- Arten: `Action, Toggle, Int, Float, Choice`; `tickWhileOn` + `tick` = jeden Tick, solange an.
- `ActivateFeature(f, ctx, arg, by)` – Menü (B) und Testbefehle nutzen dieselbe Funktion: setzt Wert, speichert `settingKey`, ruft `run`,
  loggt `ut: feat <id> = <wert> by=<menu|cmd|…> ok|blocked(<grund>)[ readback=…]`. Blockierte Features laufen nie.
- `Features()`, `FindFeature(id)`, `FeatureValueText(f)`, `CategoryName(cat)` (deutsche Namen design.md §4) für das Menü.
- **Erweiterung 08.12. 11:23 (Paket D2, Wunsch fragen.md [11:10] BAU-B -> BAU-A):** `bool confirm = false` (gefährliche Aktion → Menü fragt doppelt, design.md 5.1) und `std::string desc` (2-Zeilen-Beschreibung, design.md 3.2; leer = wie bisher). Abwärtskompatibel, Standardwerte ändern nichts. Gesetzt bisher in D2: `spawn.deleteall` confirm; desc bei `time.pause`, `spawn.seat`, `spawn.deleteall`, `weapon.giveall`, `weather.rain/wind`.

## 7. Log-API (`log.h`, Präfix `ut:`)
```cpp
ut::log::Line("noclip ON target=%s pos=%.1f,%.1f,%.1f", …);   // Einzelereignis, jeder Thread erlaubt (Host-Log hat Mutex)
ut::log::Feat(id, value, ok, reason, readback);                // bauplan §7 Feature-Zeile
static ut::log::Counters g_c("noclip");                        // höchstens 1 Zeile/s: "ut: noclip moves=… skipped=… speed=…"
g_c.Add("moves"); g_c.Max("max_step_cm", v); g_c.Set("speed", 10); g_c.Text("target", "veh");
```
- `Add`/`Max` gelten pro Sekunde (danach 0), `Set`/`Text` sind Pegel. Zeile nur, wenn in der Sekunde etwas gezählt wurde oder ein Pegel sich änderte.
- Counters nur im Script-Fiber. **Nie** pro Tick `Line()` – Tickwerte in Counters.
- Vorhanden: `ut: load ABI 1.x size=… noclip=allowed|blocked owner_tick=yes|no native_exists=yes|no`, `ut: settings loaded n=…`,
  `ut: features n=… ok=… exp=… blocked=…` (+ je blockiertem Feature eine Zeile, nur bei Änderung), `ut: started …`,
  `ut: tick n=<Ticks/s> dt_max_ms=… menu_open=0/1 ped=0/1 veh=0/1` (jede Sekunde, Lebenszeichen), `ut: settings <key> = <wert> saved`,
  `ut: cmd <id> <arg> -> ok|refused|set|unknown`.

## 8. Einstellungen (`settings.h`) – `shvi\ultimate_settings.txt`
- Zeilen `schlüssel wert`, `#` = Kommentar. Fehlt die Datei, wird sie mit allen Standardwerten angelegt. Unbekannte Schlüssel bleiben erhalten.
- Jede Änderung (`SetBool/SetInt/SetFloat/SetStr`) schreibt die Datei **sofort** neu (Idee CH trainer.hpp:4714-4727).
- Eigene Schlüssel eines Pakets: im `*Init` `ut::settings::Define("ui.combo_ms", "400", "Kombi-Zeit ms (design.md 2.1)");`
- Lesen: `GetBool/GetInt/GetFloat/GetStr(key, def)`. Bool: 1/0, on/off, true/false, yes/no. Dezimalpunkt `.`.
- Nur im Script-Fiber.

| Schlüssel | Standard | Quelle |
|---|---|---|
| `tp.noclip` | 0 | alter Name; MOD trainer.hpp:2034 (Toggle). [Vermutung] C sollte NoClip beim Start nie automatisch einschalten – Entscheidung C |
| `tp.noclipspeed` | 10 | bauplan §5.2 Z.10 |
| `veh.boost` | 1 | kevin-wuensche.md (Boost bleibt) |
| `veh.boostkey` | B | entscheidungen.md 08.12. „Boost bleibt auf B/Kreis“; Format legt B fest |
| `veh.boostspeed` | 40 | MOD trainer.hpp:1724 (5–150) |
| `settings.noclipfoot` | 0 | bauplan §5.2 Z.0, K2 |
| `noclip.maxstep` | 2.0 | bauplan §5.2 Z.6, K4 |
| `noclip.tapwindow` | 1200 | bauplan §4.5 Regel 5 |
| `noclip.speeds` | 2,5,10,25,50,100 | bauplan §5.2 Z.10 |
| `debug.inputprobe` | 0 | bauplan §4.3 |

## 9. Testbefehle (`testcmd.cpp`) – `shvi\ultimate_cmd.txt`
Vorlage MOD trainer_main.cpp:189-218. Alle 500 ms gelesen (nur wenn der Spieler-Ped existiert), dann gelöscht. Eine Zeile je Befehl:
- `<feature-id> [on|off|zahl]` → `ActivateFeature(…, "cmd")`
- `<settings-schlüssel> <wert>` → falls keine Feature-ID so heißt, aber der Schlüssel existiert: setzen + speichern (z. B. `debug.inputprobe 1`)
- `wait <ms>`; `#` = Kommentar. Nicht übernommen: MODs `call NAME …` (roher Native-Aufruf, verstößt gegen „nur Wrapper“).

## 10. Stand Bau (08.12. 10:52)
- `ultimate.asi` 239 104 Byte, SHA256 `08A1DCFEB29B412353DF54351A0464A88BCC15CF3E6B078D894366E718C2CAD9`, Defender: keine Bedrohung.
  Export nur `shvi_plugin_load`, einzige DLL-Abhängigkeit KERNEL32.dll (statische CRT).
- Bau Exit 0, keine Compiler-Warnungen (/W4). `ctest` (Simulator) bestanden. Settings-Rundlauf im Simulator geprüft (eigene Werte + fremder Schlüssel bleiben).
- Nicht im Simulator prüfbar: Sekundenzeile (Simulator läuft schneller als 1 echte Sekunde) und Testbefehle (Ped im Simulator = 0).
