# analyse-team3 – Status: fertig (08.12.2026, Menü / Bedienung / Feature-Breite)

Abkürzungen für Quellen (alle unter `D:\VIctory-untrusted\samples-20261208\`):
- **CH** = Lechefdev__chiev-vi (Chiev VI v0.6.0, auf ScriptHook VI = **unsere Plattform**)
- **KE** = ACDevkit__Kerosene (0.9.2, auf ViceHook)
- **MY** = TheLinuxChoiceee__MenyooVI (1.5.2, auf ViceHook; Dateiaufbau wie Kerosene)
- **VM** = 0x000NULL__vicehook (ViceMenu) bzw. ZYY817__vicehook-cn (chinesische Übersetzung, `menu-cn.cpp`)
- **AM** = HUAXIANs__Americas-PC-Menu (Rust, in Darner-Emulator eingebaut)
- **EV** = realKarasu__enVI (eigener Emulator + VIper, patcht die exe)
- **VT** = Keel62155__VIctoryTrainer (Patch-Satz für modpapi-SHVI-Trainer)
- **YO** = Yoshi-233__larp-trainer (Panel, steuert Kerosene von außen)
- **NT** = jamubc__NativeTrainerVI (Lua, nur Gerüst)
- **LOG** = `D:\VIctory-scripthook\shvi\shvi.log` (unser eigener Lauf auf larp, heute 09:03)

Lizenz-Regel (Hauptagent 10:16, entscheidungen.md): pro Baustein **IDEE** (nur Verfahren nachbauen) oder **CODE** (müsste übernommen werden) + Lizenz. Ohne Lizenz → nie Code.

---

## 0. Kurzfassung

- **Stärkste Belege:** CH `docs/TRAINER.md:136-209` = Lauf über **alle Kategorien im Spiel, Xbox 1.0.2.1 unter larp**, je Feature mit Messwert (Getter, Position, Zähler). Zweitbeste Quelle: KE `docs/FEATURES.md:7-32` („Works in game“ pro Zeile), aber unter ViceHook.
- **Bester Menü-Aufbau:** CH-Hauptmenü (Kategorien mit Zähler + Hinweis + Symbol, Fußzeile erklärt jede Option, Abzeichen EXP/LOCKED/BLOCKED/N/A) kombiniert mit KE-Komfort (Suche in jeder langen Liste, „Zuletzt“, Hilfetext pro Eintrag, Tastenbelegung im Menü änderbar).
- **Beste Pad-Steuerung:** Quasi-Standard **RB/R1 + Steuerkreuz links** öffnet (CH, KE, MY gleich), Steuerkreuz bewegt/ändert, A/Kreuz wählt, B/Kreis zurück, Halten = Wiederholung (350/90 ms CH, 320/75→30 ms KE). Achtung: CH liest das Pad **nur über XInput** → PS5-Pad nur mit DS4Windows/Steam Input (siehe 3.4, Frage an Team 1).
- **Darstellung:** Auf unserer Plattform belegt stabil: **ScriptHook-VI-Kern zeichnet per ImGui-D3D12-Overlay** (Present-Hook), das Plugin liefert nur Rechtecke/Text (`UI_DRAW_RECT/TEXT`). LOG zeigt `overlay: attached … 4830 frames drawn` auf larp. Kein eigenes ImGui im Trainer nötig.

---

## 1. Feature-Gesamtliste

Spalte „Bestätigt“: **JA** = im Spiel gemessen mit Beleg; **JA-VH** = im Spiel bestätigt, aber unter ViceHook (nicht unser Hook); **lief** = lief ohne Fehler, Wirkung nicht zurückgelesen; **nein** = nur vorhanden/EXP; **GEHT NICHT** = belegt unmöglich/blockiert.
Spalte „Weg (Befund)“ = was laut Test funktioniert, wo „ging nicht → so geht es“.

### 1.1 Spieler
| Feature | Trainer | Bestätigt | Weg (Befund) / Beleg |
|---|---|---|---|
| Unverwundbar / God | CH, KE, MY, VM, AM, EV | lief (CH), JA-VH (KE ohne EXP-Abzeichen) | CH TRAINER.md:125 „called without fault, no read-back“; KE README:118 Badge-Regel |
| Heilen | CH, VM, AM, EV | lief | CH TRAINER.md:125 |
| Max. Gesundheit | CH | JA, aber nur bis 200 | `SET_PED_MAX_HEALTH`: 130→200 (TRAINER.md:122); mehr als 200 geht nicht, jetzt „auf 200 + heilen“ (TRAINER.md:165, 191) |
| Fahndung löschen / nie gesucht / „Fahndungssystem aus“ | CH, KE, MY, VM, AM, EV | JA | TRAINER.md:177 „stays 0 while on, 2 when off“ |
| Fahndungsstufe setzen | CH, KE, AM | JA (12-06) | TRAINER.md:177; vorher ohne Wirkung (TRAINER.md:129) |
| Max. Fahndungsstufe | CH | JA | 6→3→5 (TRAINER.md:123) |
| Polizei ignoriert | CH, VM | nein (Native verhaltensgeprüft) | TRAINER.md:114, 241 |
| Unsichtbar | CH, KE, MY, VM, AM | nein (CH), JA-VH | CH Liste TRAINER.md:74 |
| Kein Ragdoll, Ausdauer, Atem | CH, MY, VM | nein | TRAINER.md:74-76 |
| Bewegungstempo (schneller laufen) | CH, VM, AM | JA (Bereich) | nur 0,2…1,15 erlaubt (TRAINER.md:153) |
| Springen / Super-Sprung | CH, VM, AM | JA als „Mini-Launch“ | Spiel hat keinen freien Sprung; Lösung: Spieler pro Frame anheben (TRAINER.md:166) |
| Hochschleudern (Launch) | CH, VM | JA | Velocity wird überschrieben → `SET_ENTITY_COORDS` pro Frame, 2,95→10,64 m (TRAINER.md:156); **erstes Flag true** (TRAINER.md:161) |
| Spezialfähigkeit laden | CH | JA | 4. Argument true: 10→20 (TRAINER.md:158) |
| Spezialfähigkeit aus | CH | GEHT NICHT | TRAINER.md:192 |
| Vitalwerte setzen | CH | GEHT NICHT im Free Roam | Getter = -1 (TRAINER.md:201) |
| Charakter wechseln (Jason↔Lucia) | CH | JA | `native.func_029143`, Hash wechselte (TRAINER.md:163) |
| Zweiten Charakter holen / zu ihm teleportieren | CH | JA | 6 m vor Spieler (TRAINER.md:168) |
| Modell wechseln („jemand werden“) | CH, KE, MY, AM | JA-VH (KE FEATURES.md:16); CH: Story-Figur fror Spiel ein | CH README Known bugs „Become someone … froze the game“ |
| Kleidung/Wardrobe | KE, MY, AM, CH(beta) | KE: EXP | KE FEATURES.md:17 |
| Geld | CH, KE, MY, AM, EV | nein/EXP | CH README: Anzeige erst nach Kauf; CH TRAINER.md:245 `SET_PED_MONEY` = nur Beute-Geld; KE README Known limits „Cash is EXP … $20,000“ |
| Selbstmord, Einfrieren, Auto-Gehen | CH | Auto-Gehen JA (4,7 m in 5 s, TRAINER.md:151) | |

### 1.2 Fahrzeug
| Feature | Trainer | Bestätigt | Weg / Beleg |
|---|---|---|---|
| **Boost** | CH, KE, MY, VM, AM | **JA** | TRAINER.md:179; Motorrad wirft Fahrer ab (TRAINER.md:219) |
| Stopp | CH | JA | TRAINER.md:179 |
| Reparieren / Auto-Reparatur / unzerstörbar | CH, KE, MY, VM, AM | JA | TRAINER.md:179; KE FEATURES.md:15 |
| Motorleistung | CH, KE, VM | JA (CH-Weg) | `SET_VEHICLE_CHEAT_POWER_INCREASE` wirkungslos → `MODIFY_VEHICLE_TOP_SPEED` % (TRAINER.md:172) |
| Höchstgeschwindigkeit begrenzen | CH | JA | `SET_VEHICLE_MAX_SPEED` wirkungslos → `SET_ENTITY_MAX_SPEED` (TRAINER.md:154) |
| Burnout | CH | JA (CH-Weg) | Native setzt nur Flag → Auto pro Frame festhalten (TRAINER.md:164) |
| Alarm | CH | GEHT NICHT | TRAINER.md:194 |
| Türen, Schlösser, Reifen, unsichtbar, keine Schwerkraft, explodieren, löschen | CH, VM, AM | JA | TRAINER.md:179 |
| Motor an/aus, Lenk-Bias | CH, AM | JA | TRAINER.md:182; Bias pro Frame (TRAINER.md:159) |
| Ins nächste Fahrzeug | CH, VM, AM | JA, aber 1× Fehler bei liegendem Motorrad | TRAINER.md:179, 218 |
| Licht, Warnblinker, Handbremse, Gurt, waschen, umdrehen | CH, VM, AM | lief | TRAINER.md:205-206 |
| Lackfarbe / Tuning-Teile | CH, KE, MY, AM | GEHT NICHT (Native fehlt); KE: nur Leistung | CH TRAINER.md:253, 470; KE FEATURES.md:14-15 |
| Tacho | CH, KE, MY, VM | nein (KE: Done) | KE FEATURES.md:36 |
| Jasons Privatwagen ersetzen | CH | JA (als Jason) | TRAINER.md:86-88, 207-209 |
| Fahrzeug-Schwerkraft in der Nähe | CH | JA | `SET_GRAVITY_LEVEL` wirkungslos → `SET_VEHICLE_GRAVITY` je Fahrzeug (TRAINER.md:167) |

### 1.3 Waffen
| Feature | Trainer | Bestätigt | Weg / Beleg |
|---|---|---|---|
| Unendliches Magazin | CH, KE, MY, VM | ✅ in CH-Vergleich | TRAINER.md:249 |
| Magazin füllen | CH | JA | braucht 16-Byte-Inventar-ID, nicht Hash (TRAINER.md:157) |
| Munition auffüllen / halten | CH, KE | JA | zusätzlich `SET_PED_AMMO_BY_TYPE` (TRAINER.md:169-170) |
| Einzelne Waffe geben | CH, KE, MY, AM, EV | JA | Async-Native über Skript-Wrapper (TRAINER.md:162, 353-356); 10 von 22 Hashes sofort abgelehnt |
| Waffensammlung (Loadout) | CH, KE, VM, VT | JA | TRAINER.md:185, 432-435 (ersetzt Inventar) |
| Ausrüsten, ablegen | CH | JA | TRAINER.md:185; Achtung „autosave failed“-Dialog (TRAINER.md:213) |
| Munition entfernen | CH | GEHT NICHT im Free Roam | TRAINER.md:200 |
| Explosiv-/Brandmunition, One-Hit | KE, MY, VM | nein für CH (kein Native, TRAINER.md:250); KE: vorhanden | KE README:72 |

### 1.4 Welt / Zeit / Wetter
| Feature | Trainer | Bestätigt | Weg / Beleg |
|---|---|---|---|
| Uhrzeit setzen | alle | JA | 08:00→09:00 (TRAINER.md:121), TRAINER.md:178 |
| Uhr anhalten | CH, KE, VM | JA | nur auf Owner-Tick (TRAINER.md:148) |
| Spieltempo / Zeitlupe | CH, KE, MY, VM | JA | TRAINER.md:178 |
| Pause | CH | JA (CH-Weg) | `SET_GAME_PAUSED` stoppt Trainer selbst → `SET_TIME_SCALE(0)` (TRAINER.md:155) |
| PC-Uhr folgen | CH, VM | JA | TRAINER.md:178 |
| Wettertyp, zufällig, zurück | alle | JA | TRAINER.md:178; KE 165 Typen (FEATURES.md:31) |
| Regen / Wind | CH, KE, VM | JA (CH-Weg) | Setter wirkungslos → passendes Wetter wählen (TRAINER.md:171) |
| Dichte Verkehr/Fußgänger | CH, KE, VM | JA | 431→344 Fz. (TRAINER.md:183); KE: EXP |
| Gebiet räumen | CH, KE, VM | JA | 144→104 Peds (TRAINER.md:183); KE FEATURES.md:24 |
| Peds töten, Fz. explodieren/reparieren/schleudern | CH, VM | JA | TRAINER.md:183 |
| Keine Polizei/Züge/Boote, Flucht | CH, KE, VM | lief | TRAINER.md:207 |
| Verkehr einfrieren, Krawall | KE, MY, CH(beta) | JA-VH | KE FEATURES.md:24 |
| Schwerkraft global | CH, VM | GEHT NICHT | TRAINER.md:167 |

### 1.5 Teleport
| Feature | Trainer | Bestätigt | Weg / Beleg |
|---|---|---|---|
| Wegpunkt (hin/entfernen) | alle | JA | TRAINER.md:181 (Wegpunkt mit Pad gesetzt) |
| Schritt vor/hoch/runter | CH | JA | z +5 m (TRAINER.md:124, 181) |
| Speicherplätze | CH (9), VM (3), KE (Bookmarks) | JA | TRAINER.md:181; KE FEATURES.md:29 |
| Koordinaten | CH, KE, MY | JA | TRAINER.md:181 |
| Engine-Teleport (lädt Gebiet) | CH, VT | JA | Flags `(1,1,1,0,0,1)`, sonst unter der Karte (TRAINER.md:150) |
| Benannte Orte (1 414) | KE, MY, CH | JA-VH | KE FEATURES.md:36 „Locations … no longer drop you under the map“ |
| Teleport rückgängig | KE, MY, CH(beta) | JA-VH | KE FEATURES.md:33 |
| NoClip | CH, KE, MY, VM, AM | CH: lief 15×, „experimentell“ | TRAINER.md:203; Absturzursachen TRAINER.md:160-161 → **Team 2** |
| **Pflicht-Regeln für jede Bewegung** | CH | JA | `SET_ENTITY_COORDS` erstes Flag **true** (TRAINER.md:161); Aufschub bei offenem Entity-Job (TRAINER.md:160); Set setzt Fuß, Get liefert Mitte (TRAINER.md:226-227) |

### 1.6 Spawn
| Feature | Trainer | Bestätigt | Weg / Beleg |
|---|---|---|---|
| Fahrzeug nach Name / Kopie | CH, KE, MY, VT, AM, EV | JA | TRAINER.md:180, 358-371 (64-Bit-Schlüssel, eigener Wrapper); KE FEATURES.md:10 |
| Ped nach Name / Kopie, Klon | CH, KE, MY | JA | TRAINER.md:180 |
| Objekt kopieren | CH | JA | TRAINER.md:180 |
| Gespawnte / nahe löschen | CH, KE | JA | nur auf Owner-Tick + Mission-Entity, 19/19 (TRAINER.md:147) |
| Story-Figuren spawnen | CH | GEHT NICHT im Free Roam | 0 von 22 (TRAINER.md:202) |
| Bodyguards | KE, MY, CH(beta) | JA-VH | KE README:73 |
| Entity-Listen (Umgebung) | CH, KE | JA nach Fix | Pool lief über → 3 Abstürze; Fix: Referenzen wiederverwenden (TRAINER.md:173) |

### 1.7 Sonstiges
| Feature | Trainer | Bestätigt | Beleg |
|---|---|---|---|
| Freie Kamera | CH, KE, MY | JA | nur auf Owner-Tick (TRAINER.md:149, 184) |
| Farbfilter | CH | JA (Screenshot) | TRAINER.md:184 |
| Statuszeile / Position loggen | CH, VM | JA | TRAINER.md:120 |
| Kamera-Wackeln aus, Radio weiter | CH, VM | lief | TRAINER.md:207 |
| HUD ausblenden | — | GEHT NICHT (keine Natives) | CH TRAINER.md:261; KE FEATURES.md:28 |
| Erste Person | KE, MY, CH | JA-VH | KE README:72 |
| Clean-Recording, Ghost Observer | KE, MY | Done (KE) | KE FEATURES.md:25, 28 |
| ESP/Visuals | KE, MY | Done (KE) | für uns uninteressant |
| Selbsttest/Diagnose der Natives | KE, CH | JA | KE README:123; CH TRAINER.md:31-34 |
| Testbefehls-Datei (`trainer_cmd.txt`, autorun) | CH | JA | trainer_main.cpp:171-292 – **ideal für Kevins Testlauf-Muster** |

**Fazit Feature-Breite:** CH = 194 Features in 9 Kategorien (TRAINER.md:51-62), davon ~60 im Spiel auf larp gemessen. KE/MY = größter Umfang (Wardrobe, NPC, Orte), aber unter ViceHook. VM/EV/AM = kleinere Mengen, ohne eigene Testprotokolle.

---

## 2. Menü-Aufbau

| Trainer | Hauptkategorien | Untermenüs | Suche | Favoriten / Zuletzt | Speichern | Hilfetext |
|---|---|---|---|---|---|---|
| **CH** | Spawn vehicle, Player, Police, Appearance, Body&gym, Weapons, Vehicle, Tuning, Spawn, Teleport, Time, Weather, World, Misc, Beta test, Settings (trainer.hpp:3272, 3292, 3310) | ja, Fahrzeuge nach Klasse | `Searchable()` auf Listen (trainer.hpp:3325, 4081-4118); Tippen optional (3450) | Favoriten mit „Rechts“ (trainer.hpp:4171-4180, Datei `trainer_favorites.txt`, trainer_main.cpp:399) | `trainer_settings.txt` (trainer_main.cpp:400) | Fußzeile pro Option inkl. Grund für gesperrt (trainer.hpp:3251-3262); Hinweis + Zähler + Symbol pro Kategorie (3308) |
| **KE** | 17 Einträge: Player, Weapons, Vehicle Spawner, Vehicle Options, Wardrobe, Animations, Peds, NPC Inspector, Bodyguards, Creator&Freecam, Locations, Teleport&Bookmarks, World, Visuals, Time&Weather, Mission, Menu Settings (src/main.cpp:34-50) | ja | „Search…“ + „Search in <Kategorie>“ (vehicles.cpp:610-615, locations.cpp:129-154) | „Recent“ Orte (locations.cpp:175, 333) | `Kerosene\settings.ini` (settings.cpp:1, 8, 85) | jeder `link()` hat Beschreibung (main.cpp:34-50) |
| **MY** | Menyoo-Stil, 11 Bereiche (README:34-58) | ja | ja (README:106) | – | `settings.ini` (README:127; gui/prefs.cpp:69, 113) | „line under the list explains“ (README:105); Löschen 2× drücken (README:108) |
| **VM** | 8 Seiten: Spieler, Waffen, Fahrzeug, Teleport, Zeit, Wetter, Welt, Sonstiges (ZYY README:7-15) | flach | nein | nein | – | nein |
| **AM** | 11 Kategorien / 22 Seiten (README.md:34), LB/RB blättert Seiten, X = Suche (trainer_pad.rs:122-128) | ja | ja | gespeicherte Outfits | JSON-Presets (README.en.md Quick Start) | – |
| **NT** | 9 Bereiche (README:36), ausgegraute Einträge mit Grund (README:37) | ja | – | – | Settings | Grund bei grau |
| **EV/Viper** | Joueur, Armes, Véhicules, Monde + F5-F9-Kurztasten (README:84-88) | – | Waffensuche | – | `persist.rs` (menu/README) | – |

**Am übersichtlichsten (Bewertung, [Meinung]):** CH-Schema als Grundgerüst, weil es (a) ehrlich markiert, was geht (EXP / LOCKED / BLOCKED / N/A mit Grund, TRAINER.md:31-39), (b) eine Fußzeile pro Option hat und (c) Kategorien mit Zähler zeigt. Ergänzen aus KE: Beschreibungstext an **jeder** Kategorie, „Suche in dieser Kategorie“ und „Zuletzt“. Aus MY: gefährliche Aktionen 2× bestätigen. Aus dem alten Trainer (LOG Zeile `item 0 of 9 'Active now'`): Seite „Gerade aktiv“ ganz oben – zeigt alle eingeschalteten Optionen, gut zum schnellen Ausschalten.
Vorschlag Grundeinteilung (≤ 10 Einträge, Kevins Pflicht vorn): **Gerade aktiv · Spieler · Fahrzeug (inkl. Boost-Einstellungen) · Fahrzeug spawnen · Waffen · Teleport & NoClip · Welt/Zeit/Wetter · Sonstiges · Einstellungen** (+ „Test/Beta“ nur bei eingeschaltetem Experimentell-Schalter).

| Baustein | IDEE / CODE | Lizenz |
|---|---|---|
| Abzeichen EXP/LOCKED/BLOCKED/N/A + Fußzeilen-Grund | IDEE reicht | CH GPL-3; KE MIT |
| Favoriten per „Rechts“, Datei pro Liste | IDEE reicht | CH GPL-3 |
| Suche in jeder langen Liste, „Zuletzt“ | IDEE reicht | KE MIT |
| Einstellungen als Textdatei `schlüssel wert`, sofort speichern | IDEE reicht | CH GPL-3 / KE MIT |
| 2× bestätigen bei Löschen | IDEE reicht | MY: **keine LICENSE-Datei** (README:166 nennt GPL-3, Datei fehlt) → nur Idee |
| Fertige Menü-Bibliothek (`shvi/ui.hpp` Menu/Layout/InputQueue) | CODE wäre bequem | GPL-3 (modpapi/CH SDK) – bei Weg A selbst schreiben |

---

## 3. Bedienung

### 3.1 Öffnen / Navigieren / Zurück
| Trainer | Tastatur | Pad öffnen | Pad navigieren | Beleg |
|---|---|---|---|---|
| CH | F4 (+ wählbar `menu_key`, nicht F5/F8/F9/F10 wegen larp), **nur Numpad** 8/2/4/6/5/0 | RB + Steuerkreuz links | Kreuz bewegt (Halten wiederholt 350/90 ms), A wählt, B zurück | README Controls; trainer_main.cpp:4-5, 32-42; ui.hpp:1449-1491 |
| KE | F5 unter larp (F7 = larp-Ego-Ansicht), Pfeile **oder** Numpad | RB + Kreuz links (R1 + links) | wie CH; Wiederholung 320 ms → 75 ms → nach 1,2 s 30 ms | README:84-98; ui.cpp:424, 675-711 |
| MY | F3, Pfeile/Numpad | RB + Kreuz links | wie CH | README:11-17 |
| VM | F4, Pfeile/Numpad | **RB + Kreuz rechts** | wie CH | menu-cn.cpp:591-614 |
| AM | F4 | **R3 + Kreuz rechts** | + LB/RB Seite, X Suche | trainer_pad.rs:62, 114-133 |
| NT | F4 | **RB + A** | Kreuz | README:30 |

Ergebnis: **RB + Kreuz links** ist bei drei Trainern gleich (CH, KE, MY) und KE schreibt ausdrücklich „ViceMenu already uses RB + d-pad right“ (ui.cpp:686). Konflikt mit Kevins NoClip-Aktivierung (4× Kreuz unten) gibt es nicht. [Prüfen durch Kevin] RB+links im Spiel: RB = Deckung/Waffenrad? Wird unten durch „Combo verschlucken“ abgefangen.

### 3.2 Eingaben ans Spiel sperren
| Trainer | Verfahren | Beleg | auf unserer Plattform? |
|---|---|---|---|
| **CH/SHVI** | jedes Frame `UI_DISABLE_MENU_CONTROLS` → `DISABLE_CONTROL_ACTION(0, c, false)` für 14 Controls (FRONTEND_*, PHONE, CHARACTER_WHEEL, ATTACK, AIM, MELEE …) | trainer_main.cpp:512; src/games/gta6/vi_ui_adapters.h:4-6, 30-35, 60-70 | **JA**, LOG: `UI_DISABLE_MENU_CONTROLS bound to DISABLE_CONTROL_ACTION` |
| CH Tastatur | `GetAsyncKeyState`-Import der exe umbiegen, meldet Menütasten als „oben“; Stufen 0/1/2/3 in Einstellungen („Spiel bekommt alles / nur Menütasten weg / ganze Tastatur weg“) | trainer_main.cpp:45-96, 509-510; trainer.hpp:3447-3449 | JA (Numpad steuerte sonst Blinker, Kommentar :46-48) |
| CH Tippen in Suche | zusätzlich 22 Lauf-/Fahr-Controls sperren | trainer_main.cpp:505-514; vi_ui_adapters.h:38-46 | JA |
| CH Pad | Pad wird **nicht** komplett gesperrt („A controller is never blocked“, trainer.hpp:3449); nur die 14 Controls, und Tipp-Controls 3 s nach Pad-Nutzung (trainer_main.cpp:514) | | Lücke: Steuerkreuz kann im Spiel z. B. Telefon/Waffe auslösen, nur teilweise abgedeckt |
| KE/MY/VM | `blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV)`, auch noch solange Taste nach dem Schließen gehalten wird („blockLinger“) | KE ui.cpp:1513-1518; MY gui.cpp:2783-2791; VM menu-cn.cpp:806-810 | **nein** – ViceHook-Funktion, gibt es in SHVI nicht |
| MY | „Walk While Open“: nur Menütasten gesperrt, Rest bewegt Figur | MY README:124-125; gui/prefs.cpp:143 | Idee übertragbar |
| AM | Pad-Bits vor dem Spiel ausmaskieren; Kombi-Tasten bleiben „gefangen“ bis losgelassen | trainer_pad.rs:58-70, 105-106 | nein (im Emulator), aber das „captured bis loslassen“-Prinzip ist übertragbar |

### 3.3 Konflikte mit Spiel/larp-Tasten
- larp belegt **F5?/F6 (Maus frei), F7 (Ego-Ansicht), F9 (FPS), F10 (Menü)**, GIMZZY-Build auch F2 (KE README:98-100; CH README „Not F5, F8, F9 or F10: larp uses them“). → **F4** ist frei und bei CH/VM/NT/AM Standard.
- Pfeile/Enter/Backspace gehören dem Spiel; Buchstaben in Suche bewegten die Figur (CH trainer_main.cpp:30-31, Spieltest 04.12.) → CH nutzt nur Numpad. KE nutzt auch Pfeile, sperrt aber die ganze Tastatur.
- Zahlen in Suche lösten Favoriten/Spawns aus → bei aktiver Suche tippt Numpad Ziffern (CH ui.hpp:1520-1525).
- KE: Pad über ViceHook ging im Vollbild auf manchen larp-Builds nicht → zusätzlich direkt lesen, nur wenn Spielfenster vorn ist (KE ui.cpp:576-608). Gleiches Prinzip in CH: XInput-Abfrage nur alle 2 s, wenn kein Pad (trainer_main.cpp:129-163).

### 3.4 PS5-Pad – offener Punkt
- CH liest Pad nur über `XInputGetState` (trainer_main.cpp:147-149). XInput sieht ein DualSense **nicht** ohne DS4Windows/Steam Input.
- KE: „under larp … every pad larp reads itself, PlayStation pads included … only when `SDL3.dll` is in its bin folder“ (KE README:101-104) – das geht über ViceHooks `getPadState`, nicht über SHVI.
- Plattform-neutraler Weg [Vermutung, nicht belegt]: Menü-Tasten über die Spiel-Natives `IS_DISABLED_CONTROL_JUST_PRESSED` lesen – dann zählt jedes Pad, das larp an das Spiel liefert. In CH nicht benutzt (grep ohne Treffer). → Frage an Team 1 in fragen.md.

### 3.5 Empfehlung Bedienung
| Baustein | Quelle | IDEE / CODE | Lizenz |
|---|---|---|---|
| F4 öffnet, zweite Taste wählbar (Liste ohne larp-Tasten) | CH README | IDEE | GPL-3 |
| Numpad 8/2/4/6/5/0 als Standard, Pfeile optional | CH trainer_main.cpp:32-42 | IDEE | GPL-3 |
| RB + Kreuz links öffnen, Kombi bis Loslassen verschlucken | CH ui.hpp:1462-1467, AM trainer_pad.rs:62-70 | IDEE | GPL-3 / GPL-3 |
| Wiederholung beim Halten 320 ms, dann 75 ms, nach 1,2 s 30 ms, max. 1 Schritt/Frame | KE ui.cpp:424, 702-711 | IDEE | MIT |
| Spielsperre über `DISABLE_CONTROL_ACTION` jedes Frame, Liste erweitern um Steuerkreuz-Controls (Telefon, Waffenwahl) | CH vi_ui_adapters.h:30-35 | IDEE (Liste = Fakten, Hashes von Namen) | GPL-3 |
| Tastatur-Sperrstufen 0/1/2 in Einstellungen | CH trainer.hpp:3447-3449 | IDEE | GPL-3 |
| `GetAsyncKeyState`-IAT-Umleitung | CH trainer_main.cpp:72-95 | Standard-Win32-IAT-Patch, IDEE reicht | GPL-3 |
| „Sperre noch solange Taste gehalten“ nach Schließen | KE ui.cpp:1517 | IDEE | MIT |
| Pad nur lesen, wenn Spielfenster vorn | KE ui.cpp:576-582 | IDEE | MIT |
| „Gehen bei offenem Menü“ | MY | nur IDEE | keine Lizenzdatei |

---

## 4. Darstellung

| Trainer | Weg | Beleg | larp/D3D12 belegt? |
|---|---|---|---|
| **CH / modpapi SHVI** | Plugin baut Zeichenliste (Rechteck/Text/Bild normiert 0..1) → `UI_DRAW_RECT/TEXT/RECT_EX/IMAGE`; **Kern** zeichnet sie mit **ImGui DX12** im `IDXGISwapChain::Present`-Hook (MinHook), Queue aus `ExecuteCommandLists`/Creation-Hook | sdk/include/shvi/vi_ui.hpp:1-22, 48-71; src/engine/draw.h:1-19; src/core/overlay_d3d12.cpp:1-16; docs/ARCHITECTURE.md:256-280 | **JA**: LOG `overlay: DXGI hooks in`, `attached (queue via creation hook)`, `3840x2160 … 4830 frames drawn`; CH README larp 1.1.8-1.2.4 getestet. Notschalter `shvi\overlay.off` (core_main.cpp:661-663) |
| Spiel-eigene Zeichen-Natives | **gibt es nicht** in 1.0.2.1 (UI ist Data-Binding/Scaleform) | CH vi_ui_adapters.h:8-15; VM README:195 | – |
| KE / MY / VM (ViceHook) | eigenes durchsichtiges Fenster `ViceHookOverlay` (WS_EX_LAYERED/TRANSPARENT) über dem Spielfenster, GDI-artig | vicehook src/overlay.cpp:177, 224-226; KE ui.cpp:610-614 | ja laut KE README:28-31 (larp 1.2.4 Fenster + Alt+Enter), aber **exklusiver Vollbild verdeckt es** (KE README:106-110) |
| AM | eigene D3D12-„Glas“-HUD im Emulator-Renderer | AM README.md:5; frontend/darner-gpu/trainer.rs | nein (Darner) |
| EV/Viper | Scaleform-Menü (`menu.gfx`) in gepatchter exe | EV menu/README.md (Building) | nein (eigener Emulator, patcht exe) |
| NT | ScriptHookVI-Lua-Menübibliothek | NT README:41 | nein |

**Empfehlung:** Den vorhandenen SHVI-Kern-Overlay benutzen (Plugin zeichnet nur über `UI_DRAW_*`). Kein eigener Present-Hook im Trainer → kein zweiter Eingriff in larps D3D12, keine Konflikte. Belegt auf unserem Rechner (LOG). Aussehen: CH-Stile „ViceGlass/ViStyle/Classic“ zeigen, was mit Rechteck+Text+Rundung+Verlauf geht (trainer_main.cpp:359-370), Menügröße 0,6-1,6 einstellbar (trainer.hpp:3445-3446), Statuspille unten links (trainer_main.cpp:536-573), weil oben links larps FPS-Zeile steht (:546).
IDEE/CODE: Overlay ist Teil des SHVI-Kerns, den wir ohnehin laden (keine Übernahme nötig). Stil = IDEE. Lizenz SHVI/CH GPL-3.

---

## 5. Lizenzen

| Repo | Lizenz | Beleg |
|---|---|---|
| Lechefdev__chiev-vi | GPL-3.0-or-later | LICENSE:1-2, README (Credits and license) |
| modpapi__scripthook-vi | GPL-3.0 | katalog-scout-a.md |
| ACDevkit__Kerosene | MIT (Hinweis mitführen; Orte-Daten CC BY 4.0, NativeDB CC BY 4.0) | LICENSE:1-3; README „Licence“ |
| TheLinuxChoiceee__MenyooVI | **keine LICENSE-Datei** (README:166 behauptet GPL-3) → wie „keine“ behandeln | `ls` ohne LICENSE |
| HUAXIANs__Americas-PC-Menu | GPL-3.0-or-later | LICENSE:1-2; README.en.md Credits |
| realKarasu__enVI | GPL-3.0 (VIper LGPL-2.1+) | LICENSE:1-2; menu/README.md Licenses |
| Keel62155__VIctoryTrainer | GPL-3.0-or-later | LICENSE:1-2; README:86-88 |
| Yoshi-233__larp-trainer | GPL-3.0-or-later | LICENSE:1-2; README:63 |
| jamubc__NativeTrainerVI | MIT | LICENSE:1-3; README:59 |
| ZYY817__vicehook-cn | MIT (Upstream 0x000NULL/vicehook MIT) | LICENSE:1-3 |
| 0x000NULL__vicehook | MIT | katalog-scout-a.md |

ZYY817 Binär (REA, statisch, Ghidra): `ViceMenu.asi` SHA256 6ef2c1d8…2352, Strings `ViceMenu`, `VICEMENU`, `blockGameInput`, `\ViceMenu.selftest` – passt zu `menu-cn.cpp`; Binär nur ViceHook-Plugin, für SHVI nicht nutzbar. Sitzung geschlossen.

---

## 6. Hinweise an andere Teams
- **Team 2:** CH-NoClip liest nur W/S bzw. Numpad 9/3 (trainer_main.cpp:100-104, 461), **kein Pad-Stick**. Pad-NoClip-Muster: KE noclip.cpp (Stick+Trigger), VM menu-cn.cpp:279-281 (Kreuz vor/zurück, A hoch, B runter, LB schnell). Kevins Wunsch (B=Boost, LT rückwärts, Kreuz links/rechts=Tempo) kollidiert mit VM-Belegung (B = runter) – bewusst eigene Belegung wählen.
- **Team 1:** siehe fragen.md (PS5-Pad unter larp + SHVI).
- **Testen:** CH `trainer_cmd.txt` / `trainer_autorun.txt` (trainer_main.cpp:171-292) erlaubt Feature-Tests ohne Klickarbeit + Log-Zeile pro Schritt – passt zu Kevins Testlauf-Muster (IDEE, GPL-3).
