# Review E + Integration – Besitzer: Prüfer E (Opus) – Status: fertig

Stand 08.12.2026 11:31. Geprüft gegen bauplan.md, design.md, schnittstellen.md, entscheidungen.md, fragen.md (bis [11:40]).
move_core.cpp, f_noclip.cpp, f_teleport.cpp wurden **nicht im Detail** geprüft (das macht parallel der Fable-Agent);
nur ihre Schnittstellen (f_noclip.h, move_core.h) und die Log-Rate.

## Ergebnis Bau
- `D:\fdg\ultimate-trainer\build\shvi\plugins\ultimate.asi`, 732 160 Byte,
  SHA256 `D12F3E4B1152A546A31572319A336E309596AAFD7C72109DF1F44D9C3570F7E1`.
- Vorher `tasklist`: weder larp noch game_scarlett_master lief. Bau `--clean-first` Exit 0, 20 Quellen, /W4 **0 Warnungen**.
- `ctest` bestanden (Simulator: `ut: load ABI 1.10`, `features n=117 ok=107 exp=10 blocked=0`, kein „registered twice“, kein „WITHOUT beleg“).
- Defender (`MpCmdRun -Scan -ScanType 3`): keine Bedrohung. **Nicht** nach shvi\plugins kopiert, Spiel nicht gestartet.

## Prüfpunkte (Aufgabe 1)
| Punkt | Ergebnis | Beleg |
|---|---|---|
| Jede Spiel-Logik mit Quelle, Unbelegtes als [eigene Lösung] | ja. Jedes Feature hat `beleg` (Registry prüft es, Simulator 0 × „WITHOUT beleg“); Abweichungen sind als [eigene Loesung]/[Vermutung] markiert | tick.cpp:110, Kommentare je Datei |
| SET_ENTITY_COORDS nur in move_core | ja. Sonst nur in Kommentaren und `needs`-Listen | grep: einziger Aufruf move_core.cpp:68 |
| `_NO_OFFSET` | kommt nirgends als Aufruf vor (nur Verbots-Kommentare) | grep |
| FREEZE_ENTITY_POSITION | **kommt vor**: Freie Kamera (f_misc.cpp, MOD trainer.hpp:806/824) und „Einsteigen“ beim Spawnen (f_spawn.cpp, KE vehicles.cpp:377-381). Beide belegt und **nicht** das verbotene NoClip-Muster (einmal einfrieren, nicht jeden Tick bewegen). Aber Wechselwirkung mit NoClip → Fund M1 | siehe unten |
| belegt unmögliche Features (bauplan §6 Liste) | nicht drin (kein Alarm, Lack/Tuning, Vitalwerte, Spezialfähigkeit aus, globale Schwerkraft, HUD aus, Geld, CHEAT_POWER/SET_VEHICLE_MAX_SPEED/SET_GRAVITY_LEVEL, ESP). „Mich klonen“ ist belegt (CH TRAINER.md:180), keine Story-Figur per Hash (:202) | grep |
| needsCoreK1-Arbeit nur auf Owner-Tick | ja, wo das Vorbild es verlangt: veh.delete (f_vehicle StepDelete), Kamera anlegen/zerstören (f_misc), Spawn löschen + Uhr anhalten (OnOwnerTick, f_spawn.cpp:449). Spawn-Erzeugung/Waffe geben laufen wie MOD ohne Owner-Tick (MOD trainer.hpp:879-913, :676-711) | – |
| PAUSE_CLOCK nur auf Owner-Tick | ja, einziger Aufruf in OnOwnerTick-Lambda f_world.cpp:176, Feature needsCoreK1, kein settingKey (startet nie von selbst) | f_world.cpp:163-183 |
| Keine Natives im Tastatur-Callback | ja. InputOnKey: nur Atomics, GetKeyState (Win32), Mutex-Queue | input.cpp:352-357, plugin_main.cpp:21 |
| Boost nur über ctx.actions[VehBoost].pressed | ja (f_vehicle.cpp VehicleTick). Zusätzlich gibt es die Menü-/Testaktion `veh.boostnow` (bewusste Auswahl, kein Tastendruck im Spiel) | f_vehicle.cpp:~415 |
| Datenrennen | keine gefunden: Fensterthread ↔ Fiber nur über Atomics/Mutex; Counters, Settings, Registry nur im Fiber | input.cpp:148-151 |
| Endlosschleifen | keine. Warteschleifen begrenzt (Owner 600 Ticks, Spawn 30 Versuche/600 Waits/90 s, Kamera 600 Ticks) | – |
| Ressourcen (Tasks, Kameras, Modelle) | Kamera: DESTROY_CAM auf Owner-Tick nachgeholt; Spawn-Task-Pin nach Fertig/90 s gelöst (laufender Task bewusst nie gelöst, CH trainer.hpp:5051-5052 → Zähler `leaked_pins`); Waffen-Pins nach 5 s gelöst (MOD :741-747). Modelle werden nicht angefordert (asynchrone Erzeugung) | – |
| Log-Zähler höchstens 1×/s | ja: `Counters::FlushAll` nur jede Sekunde (tick.cpp:251-254). `Line()` nur bei Ereignissen. Ausnahmen siehe K2/K3 | log.h, tick.cpp |

## Funde
| # | Schwere | Fund | Stand |
|---|---|---|---|
| M1 | **mittel** | Freie Kamera friert das Ziel ein; NoClip prüft die Kamera nicht (f_noclip.cpp kennt „freecam“ nicht). Kamera an → 4× ↓ → NoClip bewegt jeden Tick ein eingefrorenes Fahrzeug = genau das verbotene Muster „FREEZE + jedes Tick setzen“ (bauplan §5.2, MOD trainer.hpp:2028-2033 Hänger nach 3 s). Dasselbe für das beim Spawnen festgehaltene Fahrzeug (bis zu 90 s, weil asynchron; KE hält nur wenige Bilder). | **behoben** [eigene Lösung]: f_misc StepFreecam beendet die Kamera im selben Tick, sobald NoClip aktiv ist (Zähler `freecam_off_noclip`); f_spawn SpawnTick lässt das festgehaltene Fahrzeug los (Zähler `held_released_noclip`). Hinweis an Fable: ggf. zusätzlich in f_noclip verweigern. |
| M2 | mittel | Lizenz falsch angegeben: weapon_list.inc stammt aus enVI `menu/viper/…/logic.rs`; dieser Teil ist **LGPL-2.1-or-later** (menu/viper/LICENSE, Cargo.toml:6/10, README:164), nicht GPL-3. LGPL-2.1 §3 erlaubt GPL → vereinbar. | **behoben**: THIRD_PARTY_NOTICES.md + Kommentare weapon_list.inc:1, f_weapons.cpp:9 |
| M3 | mittel | ragetools/vi-data@83e3ab2 hat **keine Lizenz** (GitHub API: license null, README ohne Lizenz, geprüft 08.12.). Genutzt nur indirekt über MODs GPL-3-Datei trainer_models.inc (Modell-, Wetter-, Timecycle-Namen = Spiel-Bezeichner). | in THIRD_PARTY_NOTICES.md vermerkt; **offen für Kevin** (Regel „ohne Lizenz nur Ideen“ – hier nur Namen, wie MOD) |
| M4 | mittel | Doppel-Druck uneinheitlich: D1 (veh.explode, veh.delete, misc.cleararea) per eigener Readback-Lösung („run refused“ + roter Fehler-Toast im Menü), D2 per `confirm` (vom Menü bisher ignoriert). | **behoben**: menu.cpp `NeedsSecondPress` nutzt `Feature::confirm` (rote Zeile „Nochmal ✕ zum Bestätigen“, 3 s, anderer Knopf bricht ab, design.md §5.1); D1-Eigenlösung entfernt, die drei Features haben `confirm` + `desc`. Testbefehle führen direkt aus (bewusst). |
| M5 | mittel | Auto-Reparatur: Schwelle 900 bei VI-Werten 0..1 (MOD :1699, NativeDB coverage.md:453 „1 untouched, 0 after EXPLODE“) → SET_VEHICLE_FIXED läuft alle 750 ms. Kein Repo mit VI-Schwelle gefunden (grep alle Samples: KE/vicehook nutzen 1000 = GTA-V-Skala; ShadesMenu ohne Lizenz). | **bleibt wie in Chiev getestet** (CH TRAINER.md:179); nur Kommentar f_vehicle.cpp ergänzt. Befund für Kevins Test: Wirkung/fps beobachten |
| M6 | mittel | Spawn mit „Einsteigen“: eigenes Fahrzeug bleibt eingefroren, bis das neue fertig ist (bis 90 s Timeout). KE hält nur wenige Bilder. | **offen** (kein Beleg für kürzere Grenze); Log `spawn … end: … after N ms` zeigt es im Test |
| K1 | klein | Waffen-Features (refill, equip, fillclip, infclip) rufen Natives ohne Ped-Prüfung. Praktisch sicher: Menü ist ohne Ped versteckt, Testbefehle laufen nur mit Ped. | offen |
| K2 | klein | `weapons give … status` schreibt bei Fehlschlag **eine Zeile pro Waffe** (Alle Waffen = bis 117 Zeilen in 3 Ticks). Kein Dauer-Spam, aber Stoß. | offen (Vorschlag: nur erste Zeile + Zähler) |
| K3 | klein | move_core „move deferred“: bei Mini-Launch unter ~12 fps (Schritt > 1 m) könnte jede Tick-Bewegung eine Zeile schreiben (Fable-Bereich). | Hinweis an Fable |
| K4 | klein | Freie Kamera merkt sich das alte Ziel; nach Tod/Respawn wird beim Ausschalten das alte Ped entfroren (wie MOD :806). | offen, wie Vorlage |
| K5 | klein | menu.cpp Beschreibung zeigte nie `desc`. | **behoben** (2 Zeilen mit Umbruch an Leerzeichen; gesperrt: Grund + desc) |

Keine **kritischen** Funde in meinem Bereich.

## Integration (Aufgabe 2)
| | Entscheidung | Datei |
|---|---|---|
| a | enVI (LGPL-2.1-or-later für VIper-Teil) und vi-data (keine Lizenz, nur indirekt) ergänzt | THIRD_PARTY_NOTICES.md |
| b | Kategorie „Fahrzeug holen“ → **„Spawnen“** (Enum bleibt VehicleSpawn). design.md nicht geändert, Notiz in fragen.md | tick.cpp CategoryName |
| c | player.timescale/holdtimescale → Kategorie Welt; im Menü direkt vor „Pause“ einsortiert. Registrier-/Tick-Reihenfolge unverändert, Pause gewinnt weiter | f_player.cpp, menu.cpp BuildRows |
| d | Schwelle 900 bleibt (kein Beleg für bessere), Befund M5 | f_vehicle.cpp (Kommentar) |
| e | `confirm` + `desc` im Menü genutzt, D1-Eigenlösung vereinheitlicht | menu.cpp, f_vehicle.cpp, f_misc.cpp |
| f | Zugklasse heißt jetzt „Schiene (EXP)“ – Kevin entscheidet | f_spawn.cpp |
| g | Pille liest `ut::NoclipState()` (Tempo, Stufe, Boost, Faktor) und zeigt bei `capped` grau „max“ (design.md §3.7 Ersatz, „⏸“ unbewiesen T4) | menu.cpp DrawPill |
| h | Zeile „NoClip zu Fuß (Einstellung settings.noclipfoot)“ mit Abzeichen GESPERRT (bzw. „frei“ bei 1), Wählen → Toast mit Grund, Beschreibung nennt den Schalter | menu.cpp Row::FootInfo |

## Offen / für Kevins Test
- M3 vi-data-Lizenz (Kevin), M6 Haltezeit beim Spawnen, f Zugklasse, M5 Auto-Reparatur beobachten.
- Hinweis an Fable: M1 (NoClip sollte eine laufende Freie Kamera selbst erkennen) und K3.
- Bereit für Kevins Test aus Sicht E: **ja**, sobald der Fable-Absturz-Review von move_core/f_noclip/f_teleport ohne kritischen Fund ist.
