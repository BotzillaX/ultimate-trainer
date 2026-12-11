# Bauplan Ultimate Trainer – Besitzer: Bauplaner – Status: fertig (wartet auf Kevins Freigabe)

Stand 08.12.2026. Nichts gebaut, nichts gestartet. Grundlage: analyse-team1..3.md, entscheidungen.md, fragen.md,
Stichproben in den Quellen nachgeprüft (Zeilen unten selbst gelesen, wenn ohne „laut Team“).
Kürzel: `S\` = `D:\VIctory-untrusted\samples-20261208\`; **MOD** = `S\modpapi__scripthook-vi` (Commit bfb9a3e, 07.12.);
**CH** = `S\Lechefdev__chiev-vi`; **NIT** = `S\Nitrous-0xide__gta6-larp-trainer\vendor\shvi`; **KE** = `S\ACDevkit__Kerosene`;
**EV** = `S\realKarasu__enVI\menu\viper`; NDB = `MOD\sdk\include\shvi\natives_full.hpp` (Zeile = Kommentar mit Hash + Stufe).
**[eigene Lösung]** = in keinem Repo gefunden, aus belegten Bausteinen zusammengesetzt, wird per Log-Zähler bewiesen.
**Bedienung/Aussehen:** Tastenbelegung, Öffnen/Schließen, Look und Menü-Anordnung legt `design.md` fest (Kevin 08.12.,
entscheidungen.md). Dieser Plan nennt dort nur **Aktionsnamen** und technische Grenzen. Abstimmung: fragen.md [10:25].

---

## 1. Ziel & Grenzen
- Nur **Einzelspieler / Free Roam**, Kevin privat und Freunde. Kein Online-Bezug (Kern sperrt Natives bei `is_blocked`, `shvi.h` ABI 1.0).
- **Lizenz GPL-3.0-or-later** (Weg B, entscheidungen.md). Bei Weitergabe geht der Quellcode mit.
- Vorlagen: GPL-3 (MOD, CH, NIT, EV, Americas, VIctoryTrainer) und MIT (KE, LeonidaTools, vicehook, Woovie) dürfen gelesen und
  nachgebaut werden – **in eigener Struktur, nicht blind kopiert**. **Ohne Lizenz (MenyooVI, ShadesMenu, LimitGrenadierEsteem): nur Ideen.**
- Pflichtdateien im Repo: `LICENSE` (GPL-3-Text), `THIRD_PARTY_NOTICES.md` mit: KE MIT-Hinweis (`KE\LICENSE:1-3`),
  NativeDB-Daten CC BY 4.0 (MOD, laut analyse-team1 §4), KE-Ortsdaten CC BY 4.0 falls genutzt (analyse-team3 §5),
  MOD/CH-Herkunft (GPL-3, `CH\NOTICE:8-12`). Jede übernommene Idee bekommt im Code einen Kommentar `// Quelle: Repo Datei:Zeile`.
- Alter Trainer (trainer.asi 06.12.) wird **nicht** übernommen (kevin-wuensche.md); nur seine Einstellungsnamen bleiben.

## 2. Voraussetzung Host – OFFENE KEVIN-ENTSCHEIDUNG K1
| | Ist | Soll |
|---|---|---|
| Kern | `D:\VIctory-scripthook\shvi\shvi_core.dll` vom 02.12., „ABI 1.7“ (shvi.log:1) | MOD bfb9a3e (07.12.), ABI 1.10 (`MOD\sdk\include\shvi\shvi.h:61-62`) |
| Move-Guard | **fehlt** (grep 0 Treffer, fragen.md 10:50/10:55) | `MOD\src\games\gta6\gta6_profile.cpp:1166-1354`: Job-Wartezeit 20 ms (`:1179`), Bewegung aufschieben + nachholen (`:1248-1309`, `MakePendingMoves :1326`, Aufruf `:1791`), **nur für Hash SET_ENTITY_COORDS** (`:1976`) |

**Was im Trainer davon abhängt:**
- **NoClip (Fahrzeug und zu Fuß)** und jede Wiederholung von `SET_ENTITY_COORDS` → ohne Guard Hänger + Watchdog nach 30 s
  (`CH\docs\TRAINER.md:160`, `gta6_profile.cpp:1166-1172`). Ohne K1 = NoClip bleibt im Menü **BLOCKED**.
- `script_owner_tick` (ABI 1.10, `shvi.h:255-267`) für Löschen/Spawnen/Uhr anhalten (CH TRAINER.md:147-148) → ohne K1 diese Features BLOCKED.
- Alles andere (Menü, Boost, Wegpunkt-Teleport per START_PLAYER_TELEPORT, Zeit, Wetter) läuft auch auf ABI 1.7.
- Trainer prüft beim Laden `abi_minor` und schreibt `trainer: core ABI 1.x, noclip=allowed|blocked` ins Log [eigene Lösung, Baustein `SHVI_API_HAS`, `shvi.h`].
  Beweis für den Guard ist die Kern-Logzeile `gta6: entity update job wait bounded on plugin ticks` (`gta6_profile.cpp:2573`).

**Ablauf K1 (Hauptagent, nicht Bau-Agent):** Quelle bauen wie MOD-CMake → Virenprüfung (Regel „Updates auf Viren prüfen“) →
alte DLL sichern nach `D:\VIctory-scripthook\_backup\shvi_core.dll.vor-bfb9a3e` → tauschen.
**Rückweg:** gesicherte DLL zurückkopieren (1 Datei). **Preis:** neuer Kern = neue ungetestete Kombination mit larp; erster Lauf mit Kevins Testplan §8 Schritt 0.

## 3. Architektur
Bau mit MOD-SDK: `shvi_add_mod(<name> SOURCES …)` (`MOD\sdk\cmake\ShviMod.cmake:102`, Beispiel `MOD\CMakeLists.txt:132`).
Natives **nur über die typisierten SDK-Wrapper** `natives_full.hpp` (GPL-3, darf rein) – nie selbst Zellen pushen (Entity = 2 Zellen, z. B. NDB:21625 `PLAYER_PED_ID [0 cells -> 2]`).

| Datei (Vorschlag `D:\fdg\ultimate-trainer\src\`) | Aufgabe | Quelle |
|---|---|---|
| `plugin_main.cpp` | `shvi_plugin_load`: ABI prüfen, `keyboard_register`, `script_register(ScriptMain)` | `MOD\samples\trainer\trainer_main.cpp:368-374` |
| `tick.cpp` | `ScriptMain`-Schleife: Kontext je Tick (dt, Ped, Fahrzeug), Features ticken, `script_wait(0)` | Kontext `MOD\samples\trainer\trainer.hpp:304-318` (dt aus Uhr, `PLAYER_PED_ID`, `GET_VEHICLE_PED_IS_USING`) |
| `log.h` | Zähler + Zeilen über `api->log` ins `shvi.log` (§7) | `shvi.h` ABI 1.0 `log` |
| `input.cpp` | eine Eingabequelle: Spiel-Controls (Pad) + Tastatur-Queue → Aktionen; Flanken, 4×-Zähler, Sperre | §4 |
| `menu.cpp` | SDK `ui.hpp` Menu/Layout (`MOD\sdk\include\shvi\ui.hpp:1-17, 278`) + `vi_ui.hpp` Backend (`UI_DRAW_RECT/TEXT`, `:12-15, 26-47`) | §6 |
| `move_core.cpp` | einzige Stelle, die Entities bewegt (`MoveTo`) | §5 |
| `f_noclip.cpp` | NoClip | §5 |
| `f_teleport.cpp` | Wegpunkt/Koordinaten/Speicherplätze | §5 |
| `f_vehicle.cpp`, `f_player.cpp`, `f_weapons.cpp`, `f_world.cpp`, `f_misc.cpp` | Features je Kategorie | §6 |
| `settings.cpp` | `shvi\ultimate_settings.txt`, Zeilen `schlüssel wert`, sofort speichern; alte Namen `tp.noclip`, `tp.noclipspeed`, `veh.boost`, `veh.boostkey`, `veh.boostspeed`, `settings.noclipfoot` | Idee CH `trainer_main.cpp:400` (GPL-3), KE `settings.cpp:1,8,85` (MIT) laut Team 3 |
| `testcmd.cpp` | Testbefehls-Datei `shvi\ultimate_cmd.txt` („<id> on/off/zahl“, lesen + löschen) | CH `samples\trainer\trainer_main.cpp:263, 415` |

**Plugin-Modell:** `script_register` (Fiber auf Spiel-Thread) – **nicht** `tick_register`, weil nur der Fiber-Weg in beiden
Beispielen getestet ist und der Guard auf Plugin-Ticks greift (`gta6_profile.cpp:1146-1149`, analyse-team1 §1; tick_register ungeprüft).
Tastatur-Rückruf läuft im Fensterthread: **keine Natives dort**, nur Flag/Queue (`shvi.h` Kommentar zu `keyboard_register`; `ui.hpp` `InputQueue :589-614`).

## 4. Eingabe
**Belegung (welche Taste welche Aktion) → `design.md`.** Hier nur Technik.

**4.1 Quelle (eine für alle Pads).** Pad nur über Spiel-Steuer-Natives, Gruppe 0:
`IS_CONTROL_PRESSED` 0x6A8DA5B50C5DE432 (NDB:14102 verified-high), `IS_CONTROL_JUST_PRESSED` 0xE224B6D0A7FBE8EF (NDB:14084 verified-high),
`GET_CONTROL_NORMAL` 0xACD84A9C13C36472 (NDB:14057 corroborated). Begründung: Host hat keine Pad-API (`shvi.h:96-131`),
XInput sieht kein DualSense (CH `trainer_main.cpp:147-149`), der alte Trainer las so Bewegung + Boost (fragen.md 10:50) → [Vermutung, starkes Indiz], dass jedes Pad, das larp dem Spiel gibt, ankommt; **Testplan §8 beweist es**.
Control-Hash = joaat("INPUT_…") (`MOD\src\games\gta6\vi_ui_adapters.h:18-20`). Kein XInput, kein HID-Leser, kein SDL im Trainer.
Flanken selbst bilden aus `IS_CONTROL_PRESSED` je Tick (EV `controls.rs:5-7`: „just pressed“ kann kurze Tipper verpassen).

**4.2 Belegte Control-Hashes** (von Spiel-Skripten übergeben, Name per joaat geprüft: `MOD\samples\trainer\trainer_data.inc:1-3, 95ff`):
MOVE_LR 0x4D8FB4C1, MOVE_UD 0xFDA83190, SCRIPT_RT 0x26E9CD17, SCRIPT_LT 0x2B314A1E, SPRINT 0x8FFC75D6, ATTACK 0x07CE1E61, AIM 0xF84FA74F,
GAME_MENU_UP 0x911CB09E / DOWN 0x4403F97F / LEFT 0xAD7FCC5B / RIGHT 0x65F9EC5B / ACCEPT 0x43DBF61F / CANCEL 0x308588E6, CONTEXT_A 0x5181713D, CONTEXT_B 0x3B24C470, PHONE 0x4CF871D0.

**4.3 OFFEN: welche Hashes Steuerkreuz (oben/unten/links/rechts), B/Kreis, RB, LB, LT im Spiel liefern.**
Bekannt ist nur: GAME_MENU_* wird von Skripten genutzt, ob das im Free Roam das Steuerkreuz ist, ist **unbelegt**; `INPUT_FRONTEND_*`
und `INPUT_SCRIPT_PAD_DOWN` stehen nur als Namen (`vi_ui_adapters.h:30-35`, `MOD\docs\SDK.md:113`), ohne Spielbeleg.
Plan zum Beleg (Reihenfolge): (1) erledigt: grep in allen Samples + NativeDB `natives.json` → kein Spielbeleg. (2) **Kandidaten-Logger**
im ersten Bau (Paket B): jede Sekunde für eine feste Liste (alle 4.2-Hashes + joaat von `INPUT_FRONTEND_UP/DOWN/LEFT/RIGHT/RB/LB/LT/RT/CANCEL/ACCEPT/X/Y`,
`INPUT_SCRIPT_PAD_UP/DOWN/LEFT/RIGHT`, `INPUT_SCRIPT_RB/RLEFT/RRIGHT`, `INPUT_COVER`, `INPUT_SELECT_WEAPON`) Zeilen
`input-probe: <name> pressed=N` – Kevin drückt einmal jede Taste der Reihe nach (Ansage in Log). (3) Ergebnis in `design.md`/hier eintragen,
erst dann NoClip-Aktivierung per Pad freischalten. Bis dahin: Tastatur-Gegenstücke funktionieren sofort.
**Rückfall, falls Steuerkreuz nicht über Controls kommt:** OFFENE KEVIN-ENTSCHEIDUNG K3 (§10).

**4.4 Spiel-Eingaben sperren.** Bei offenem Menü jeden Tick `UI_DISABLE_MENU_CONTROLS` (bindet auf `DISABLE_CONTROL_ACTION`, shvi.log belegt;
Liste `vi_ui_adapters.h:30-35`) + zusätzlich `DISABLE_CONTROL_ACTION(0, h, false)` 0xF863094301664992 (NDB:14029 verified-high) für die in 4.3
gefundenen Steuerkreuz-/B-Hashes. Wirkt nur eine Bildrunde → **jeden Tick** (EV `controls.rs:125-128`, gemessen ≤150 ms).
Nach Schließen weiter sperren, solange die Taste gehalten ist (Idee KE `ui.cpp:1517`, MIT).
Tastatur: Spiel bekommt Numpad sonst als Blinker (CH `trainer_main.cpp:46-48`); IAT-Umleitung `GetAsyncKeyState` = Idee CH `:72-95` → **nur wenn design.md es verlangt**, eigenes Paket.

**4.5 Konfliktregeln (Technik, verbindlich; konkrete Tasten aus design.md):**
1. NoClip-Steuerung (Tempo, Boost, rückwärts, hoch/runter) wird **nur** ausgewertet, wenn Menü zu **und** die Menü-Öffnen-Kombi-Taste nicht gehalten.
2. 4×-Zähler läuft nur bei geschlossenem Menü; ein Druck, der eine Menü-Kombi beginnt, setzt den Zähler zurück.
3. Eine Kombi „schluckt“ ihre Tasten bis zum Loslassen (Idee CH `ui.hpp:1462-1467` laut Team 3, AM `trainer_pad.rs:62-70`, GPL-3).
4. Tasten, die larp gehören, nie belegen: F5–F10, F2 (KE README:98-100; CH README).
5. **4×-Erkennung [eigene Lösung]:** Flanke (gedrückt jetzt, vorher nicht) zählen; Zeitfenster `noclip.tapwindow` ms ab erstem Druck (Startwert 1200, Team-2-Vorschlag);
   bei 4 → umschalten, Zähler 0. Flankenidee: Woovie `vhmm.cpp:1124-1131` (MIT). Log: `input: dpad-down tap n=… window_ms=…`.

## 5. NoClip / Boost / Teleport – Kern Schritt für Schritt
**5.1 `MoveTo(entity, p)` – die einzige Bewegung (move_core.cpp)**
`SET_ENTITY_COORDS(ent, p, true, false, false, false, -1.0f)` – Hash 0xF9F5FD94F97BC258 (NDB:4867 verified-medium).
**Erstes Flag true** (`MOD\samples\trainer\trainer.hpp:654-660`, Begründung 655-659; `CH\docs\TRAINER.md:161`). Ziel = Fußpunkt; GET liefert Mitte (`MOD trainer.hpp:2028-2030`).
Zähler je Aufruf (§7).

**5.2 NoClip (f_noclip.cpp)** – nachgebaut nach `MOD trainer.hpp:2034-2077` (GPL-3):
| # | Schritt | Native / Hash | Quelle |
|---|---|---|---|
| 0 | Freigabe: ABI ≥ 1.10 (K1) **und** Ziel = Fahrzeug; zu Fuß nur wenn `settings.noclipfoot=1` (Standard 0, gesperrt bis Test §8-4) | – | kevin-wuensche.md; analyse-team2 §4 „Zu Fuß“ |
| 1 | Ziel je Tick: `PLAYER_PED_ID` 0x6471F11FF69D8A77 (NDB:21625), `GET_VEHICLE_PED_IS_USING(ped,false)` 0xE5D157829F6B52FE (NDB:15454); Fahrzeug wenn gültig | | `MOD trainer.hpp:310-315` |
| 2 | Zielwechsel (ein/aussteigen) oder aus → altes Ziel freigeben (Schritt 8), Zustand leeren | | `:2045-2049` |
| 3 | Einschalten: `want = GET_ENTITY_COORDS(t,true)` 0x6C660BB25792A0F9 (NDB:4147); Schwerkraft aus: Fz `SET_VEHICLE_GRAVITY(e,false)` 0x588ADBCC60B33179 (NDB:32950 inferred-medium), Ped `SET_PED_GRAVITY(e,false)` 0x495269F5600BB849 (NDB:16631); `SET_ENTITY_COLLISION(e,false,false,false)` 0xF6BAC47309907DF6 (NDB:4846). **Kein FREEZE.** | | `:2039-2043, 2050-2056` |
| 4 | Aufschub-Erkennung: wenn letzter Tick bewegt hat: Abstand echte Pos ↔ want; `dx²+dy²<0,25 && |dz|<2` → `lift += dz`, sonst `want = echte Pos` (Kern hat ausgelassen) + Zähler `skipped` | | `:2057-2065` |
| 5 | Eingabe (**Stand 08.12., wie alter Trainer, Kevin**): linker Stick `MOVE_LR`/`-MOVE_UD` (Totzone 0,15) bzw. W A S D = vor/zurück/seitwärts flach zur Kamera; RT hoch / LT runter (Spielsteuerung, sonst direkter Pad-Leser `pad_direct.cpp`); Sprint/Umschalt ×2; B/○ Boost ×`noclip.boost`. MOVE_LR/UD werden im NoClip **nicht** gesperrt (sonst 0 im nächsten Tick). Keine Eingabe → **nichts aufrufen** | GET_CONTROL_NORMAL | r17-mod `trainer.hpp:2698-2711`; `:2066-2068` |
| 6 | Schritt = `tempo × min(dt, 0,1) × boost × sprint × Streaming-Bremse`, Tempo ≤ 60 m/s; dann **Sprungdeckel** `|Schritt| ≤ noclip.maxstep` (2,0 m/Tick) [eigene Lösung K4] → Zähler `capped` | | r17-mod `:2721-2737`; analyse-team2 §2, §4 |
| 7 | Richtung: Kamera→Fahrzeug flach, unter 0,3 m Abstand Kamera-Gier `GET_GAMEPLAY_CAM_ROT(2)`; Einheit gemessen (Kevins Spiel: Bogenmaß) | | r17-mod `:2716-2720`; KE `game.cpp:656-675` |
| 8 | `want += dir × schritt`; `MoveTo(t, want − (0,0,lift))`; `moved = true`; im Fahrzeug `SET_ENTITY_HEADING` zur Kamera; `REQUEST_COLLISION_AT_COORD` am Ziel | SET_ENTITY_COORDS | `:2073-2075`; r17-mod `:2740-2744` |
| 9 | Ausschalten: Schwerkraft + Kollision an (`SET_ENTITY_COLLISION(e,true,true,false)`), `SET_ENTITY_VELOCITY(e,0)` 0x91692E90E3664484 (NDB:5072); unverwundbar bis Landung, max. 8 s: `SET_ENTITY_INVINCIBLE` 0x3BD903475A3C78C9 (NDB:4933), `IS_ENTITY_IN_AIR` 0xB68DFF497791C813 (NDB:4564) | | MOD `:2046`; KE `noclip.cpp:65-70, 88-97, 117-127` (MIT) |
| 10 | Tempo: Stufen-Tabelle `noclip.speeds` = 2/5/10/25/50/100 m/s, Start 10, Stufe ± per Aktion (Taste aus design.md); Boost-Faktor ×4 beim Halten | | Tabelle = [eigene Lösung] (analyse-team2 §4); ×4 KE `noclip.cpp:152` |

**Ausdrücklich NICHT:** `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` 0xA3DF0FC3F6E71CA9 (NDB:6665 Stufe „guide“, vom Guard nicht geschützt);
`SET_ENTITY_COORDS_NO_OFFSET`; erstes Flag false (CH `trainer.hpp:7168` ist falsch); `FREEZE_ENTITY_POSITION` + jedes Tick neu lesen und setzen
(Hänger nach 3 s, Anheben 1 m/Tick: MOD `trainer.hpp:2028-2033`); dt ohne Deckel (CH `:7165`); Bewegung im Tastatur-Rückruf.
(Streaming-Bremse und `REQUEST_COLLISION` sind seit 08.12. drin, Kevin: wie im alten Trainer.)
**Risiko offen:** NIT sperrt NoClip trotz Flag true + Guard nach einer Zugriffsverletzung am 07.12. (`S\Nitrous-0xide__gta6-larp-trainer\README.md:166-173`) → NoClip bleibt „experimentell“ bis §8 bestanden.

**5.3 Fahrzeug-Boost (f_vehicle.cpp)** – `veh.boost` (an/aus), `veh.boostkey` (Aktion, Taste aus design.md), `veh.boostspeed` (5–150, Std. 40):
bei Flanke der Boost-Taste im Fahrzeug `SET_VEHICLE_FORWARD_SPEED(veh, boostspeed, false)` 0x60ED09180606D50B (NDB:32922). Quelle `MOD trainer.hpp:1724-1728`
(CH TRAINER.md:179 „JA“). Hinweis in Fußzeile: Motorrad wirft Fahrer ab (CH TRAINER.md:219). Variante „+15 m/s“ (KE `vehicles.cpp:747-750`) nur als Option, wenn Kevin will.

**5.4 Teleport (f_teleport.cpp)**
- **Wegpunkt / Koordinaten / Speicherplätze für den Spieler:** `START_PLAYER_TELEPORT(GET_PLAYER_INDEX(), p, GET_ENTITY_HEADING(ped), true,true,true,false,false,true)`
  0xA12259A42077DD3A (NDB:21812), Flags belegt `MOD trainer.hpp:2020-2024` („.checked 2026-12-06“, alle false → unter Karte); **500-ms-Sperre** gegen Mehrfachdruck
  (`NIT samples\trainer\trainer.hpp:666-679`). Wegpunkt: `IS_WAYPOINT_ACTIVE` 0x3954A11BDFD4E440, `_GET_WAYPOINT_COORDS` 0x3C0878C4D64CF2F8 (Stufe „guide“, aber MOD `:1975-1982` „.checked 349 m“).
- Kleine Schritte (vor/hoch/runter) und NoClip: `MoveTo` (§5.1), weil Engine-Teleport jedes Mal abblendet (NIT `:680-682`).
- Zähler: `tp: streamed n=… refused_busy=…`.

## 6. Menü
Darstellung: SDK `ui.hpp` + Host-Overlay über `UI_DRAW_RECT/UI_DRAW_TEXT` (`vi_ui.hpp:11-15`; Overlay auf Kevins larp belegt: shvi.log „overlay: attached … frames drawn“, analyse-team3 §4). **Kein eigener Present-Hook.**
Look, Kategorie-Reihenfolge, Abzeichen-Optik, Statuszeile → **design.md**. Pflicht aus Technik: jeder Eintrag zeigt Status
**OK / EXP / BLOCKED(Grund)**; Grund-Text kommt aus `native_exists` (ABI 1.5) bzw. Freigaben in §2 (Idee CH TRAINER.md:31-39).

Kategorien nach analyse-team3 §2 (Reihenfolge darf design.md ändern). Status: **B** = bestätigt im Spiel auf larp+SHVI (CH TRAINER.md), **E** = experimentell (lief / nur ViceHook / unser Test fehlt).
| Kategorie | Features (Status, Beleg CH `docs\TRAINER.md:`) |
|---|---|
| Gerade aktiv | Liste aller eingeschalteten Optionen, 1 Druck = aus (Idee alter Trainer, Log „Active now“) |
| Spieler | Fahndung löschen/nie gesucht B :177; Fahndungsstufe B :177; max. Fahndung B :123; Unverwundbar E :125; Heilen E :125; Max-Gesundheit 200 B :122,165; Lauftempo 0,2–1,15 B :153; Mini-Launch B :156,166; Spezialfähigkeit laden B :158; Charakter wechseln B :163; zweiten Charakter holen B :168; Auto-Gehen B :151 |
| Fahrzeug | **Boost B :179 (§5.3)**; Stopp B; Reparieren/Auto-Reparatur B :179; Motorleistung via `MODIFY_VEHICLE_TOP_SPEED` B :172; Höchsttempo via `SET_ENTITY_MAX_SPEED` B :154; Türen/Schlösser/Reifen/unsichtbar/löschen B :179; Motor an/aus B :182; ins nächste Fz. per `TASK_ENTER_VEHICLE` B (`S\Nitrous-0xide__gta6-larp-trainer\README.md:93-99`); Licht/Warnblinker E :205 |
| Fahrzeug spawnen | nach Name/Kopie B :180 – **ABI 1.7-Weg** `VI_CREATE_VEHICLE_ASYNC` + Pin (`MOD trainer.hpp:879-910`), Owner-Tick nötig → abhängig K1 |
| Waffen | Waffe geben B :162; Loadout B :185; Munition auffüllen/halten B :169-170; Magazin füllen B :157; unendl. Magazin E :249 |
| Teleport & NoClip | **NoClip E (§5.2)**; Wegpunkt B :181; Schritt vor/hoch/runter B :124,181; Speicherplätze B :181; Koordinaten B :181 |
| Welt / Zeit / Wetter | Uhrzeit B :121,178; Uhr anhalten B :148 (Owner-Tick, K1); Zeitlupe B :178; Pause via `SET_TIME_SCALE(0)` B :155; Wetter B :178; Regen/Wind über Wetterwahl B :171; Verkehr-/Fußgängerdichte B :183; Gebiet räumen B :183 (Owner-Tick) |
| Sonstiges | Freie Kamera B :149,184 (Owner-Tick); Farbfilter B :184; Position anzeigen B :120 |
| Einstellungen | Tasten (aus design.md), Menügröße, NoClip-Stufen, `noclip.maxstep`, `settings.noclipfoot`, Experimentell-Schalter |

**Nicht aufnehmen (belegt unmöglich / gefährlich):** Spezialfähigkeit aus (:192), Vitalwerte im Free Roam (:201), Fz.-Alarm (:194), Lackfarbe/Tuning-Teile (:253, :470),
Munition entfernen (:200), globale Schwerkraft (:167), Story-Figuren spawnen (:202), HUD ausblenden (:261), Geld setzen (nur Beute-Geld :245; KE EXP),
„jemand werden“ mit Story-Figur (CH README Known bugs: Spiel eingefroren), `SET_VEHICLE_CHEAT_POWER_INCREASE`/`SET_VEHICLE_MAX_SPEED`/`SET_GRAVITY_LEVEL` (wirkungslos :172,:154,:167), ESP/Visuals (Team 3: uninteressant).
Jede Zeile der Tabelle muss der Bau-Agent vor dem Bauen in CH TRAINER.md + CH/MOD `trainer.hpp` nachschlagen (Native + Argumente), nicht raten.

## 7. Log / Belegpflicht im Trainer (shvi.log, Präfix `ut:`)
- **Start:** `ut: load ABI 1.x size=… noclip=allowed|blocked owner_tick=yes|no` · `ut: settings loaded n=…`.
- **Je Sekunde (nur wenn sich etwas geändert hat):** `ut: tick n=… dt_max_ms=… menu_open=0/1`.
- **Eingabe:** `ut: input src=pad|kbd action=<name>` (je Druck); `ut: noclip tap n=1..4 window_ms=…`; Kandidaten-Logger §4.3 (nur bei `debug.inputprobe=1`).
- **NoClip je Sekunde:** `ut: noclip on=1 target=veh|ped moves=… skipped=… capped=… max_step_m=… lift=… speed=… boost_ticks=… cam=deg|rad` ·
  beim Umschalten `ut: noclip ON|OFF target=… pos=x,y,z` · beim Landen `ut: noclip landed invincible_ms=…`.
- **MoveTo gesamt:** `ut: move calls=… by=noclip|tp|launch` (vergleichbar mit Kern-Zeilen `put off … made` aus `gta6_profile.cpp:1297, 1345`).
- **Je Feature-Aktion:** `ut: feat <id> = <wert> ok|blocked(<grund>)`; wo CH einen Rücklese-Getter nennt, Getter-Wert danach loggen (`… readback=…`) – das ist das Ja/Nein.
- **Boost:** `ut: boost veh speed_before=… set=… after_1s=…`. **Teleport:** `ut: tp streamed to=… dist_m=… refused_busy=…`.

## 8. Testplan für Kevin (normal spielen, kein Kreis-/Streckenzwang)
0. **Kern (nach K1):** Spiel normal starten (larp-sauber-starten). Ja, wenn shvi.log `ABI 1.10` + `entity update job wait bounded` + `ut: load … noclip=allowed`.
1. **Eingabe:** `debug.inputprobe=1`, im Spiel jede Pad-Taste einmal (Steuerkreuz 4 Richtungen, A,B,X,Y, LB,RB,LT,RT) – PS5-Pad. Ja, wenn jede Taste eine `input-probe`-Zeile hat → Hashes nach §4.3 eintragen.
2. **Menü:** öffnen/blättern/schließen mit Pad und Tastatur, 2 Min normal spielen. Ja, wenn `ut: input …` je Druck und im Spiel nichts mitausgelöst (Kevin Ja/Nein).
3. **NoClip im Fahrzeug:** 5× an/aus (4× Steuerkreuz unten), je 1 Min frei fliegen, auch höchste Stufe + Boost. Ja, wenn kein Absturz und `capped>0` bei hoher Stufe und `skipped` (Aufschübe) ohne Hänger.
4. **NoClip zu Fuß** (nur wenn 3 bestanden, `settings.noclipfoot=1`): 3 Sitzungen. Nein/Absturz → bleibt gesperrt.
5. **Boost / Wegpunkt-Teleport:** je 10×. Ja, wenn `after_1s` ≈ `set` und alle Teleports auf dem Boden (Kevin Ja/Nein).
6. **Features:** Kevin probiert, was er will; Log zeigt `feat … readback`.
**Abnahme:** 0–3 und 5 bestanden, 30 Min Spiel ohne Absturz/Hänger, alle Pflicht-Wünsche (kevin-wuensche.md) mit PS5-Pad, Xbox-Pad, Tastatur. Absturz → Absturzadresse gegen 0x143652E11 (Flag-Muster) bzw. Hänger ~30 s (Job-Wait) prüfen (analyse-team1 §3).

## 9. Bau-Aufteilung (ein Paket = ein Besitzer der Dateien)
| Reihenfolge | Paket | Modell | Dateien | Abhängig |
|---|---|---|---|---|
| 0 | Kern-Update K1 (nur nach Freigabe) | Hauptagent | `D:\VIctory-scripthook\shvi\shvi_core.dll` | Kevin K1 |
| 1 | **A Gerüst + Log + Einstellungen + Testbefehle** | Opus | `plugin_main.cpp`, `tick.cpp`, `log.h`, `settings.cpp`, `testcmd.cpp`, CMake, `LICENSE`, `THIRD_PARTY_NOTICES.md` | – |
| 2 | **B Eingabe + Menü** (inkl. Kandidaten-Logger §4.3) | Opus | `input.cpp`, `menu.cpp` | A, design.md fertig |
| 2 | **C Kern-Bewegung + NoClip + Teleport** | **Fable** | `move_core.cpp`, `f_noclip.cpp`, `f_teleport.cpp` | A; Eingabe-Schnittstelle von B (nur Aktionsnamen) |
| 3 | **D einfache Features** (Spieler, Fahrzeug inkl. Boost, Waffen, Welt, Sonstiges) | Sonnet | `f_player.cpp`, `f_vehicle.cpp`, `f_weapons.cpp`, `f_world.cpp`, `f_misc.cpp` | A, B; Spawn/Owner-Tick-Teile erst nach K1 |
| 4 | **E Review** gegen diesen Plan (jede Zeile Quelle?) + Absturz-Review C | Opus (C-Review: Fable) | nur lesen | alle |
Regeln: Bau-Agent schreibt nur eigene Dateien; Schnittstellen (Aktionsnamen, `MoveTo`, Log-API) legt A als Header fest. Kein Spielstart durch Agenten (Memory „Bauen statt warten“); Build läuft nicht während larp läuft (Board-Regel 7).

## 10. Offene Entscheidungen für Kevin
| # | Frage | Vorteil | Nachteil / Preis | Rückweg |
|---|---|---|---|---|
| K1 | Kern auf modpapi bfb9a3e (ABI 1.10) aktualisieren? | Move-Guard → NoClip/Teleport-Hänger abgefangen; Owner-Tick für Spawn/Löschen | neuer Kern ungetestet mit unserem larp; Cache/Start einmal prüfen | alte DLL aus `_backup` zurück |
| K2 | NoClip zu Fuß nach bestandenem Test freigeben? | Wunsch-Funktion komplett | 4 Abstürze am 01.12. (Ursache unbewiesen); NIT sperrt NoClip ganz | Schalter `settings.noclipfoot=0` |
| K3 | Falls Steuerkreuz nicht über Spiel-Controls lesbar: (a) nur Tastatur/andere Pad-Taste für NoClip, (b) zusätzlich XInput (nur Xbox-Pad), (c) eigener DualSense-HID-Leser (wie alter Trainer, neu geschrieben) | (a) sicher, eine Quelle; (b)/(c) Wunschtaste bleibt | (b) kein PS5; (c) zweiter Eingabeweg, kann doppelt auslösen, mehr Code | Schalter in Einstellungen |
| K4 | Sprungdeckel `noclip.maxstep` Start 2 m/Tick (≈ 60 m/s bei 30 fps) | Schutz vor großen Sprüngen | höchste Stufe 100 m/s wird bei 30 fps auf 60 m/s gedeckelt | Wert in Einstellungen |
| K5 | Tastatur dem Spiel wegnehmen (IAT-Umleitung `GetAsyncKeyState`, Idee CH) | Numpad löst keine Blinker aus | Eingriff in Spiel-Import, mehr Risiko | Stufe 0 = aus |
| K6 | Boost-Art: Sprung auf Zieltempo (MOD) oder +15 m/s je Druck (KE) | – | Sprung: Motorrad wirft ab | Einstellung |
