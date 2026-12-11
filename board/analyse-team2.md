# analyse-team2 (NoClip, Boost, Fahrzeug, Teleport) – Status: fertig

Besitzer: Analyse-Team 2 (Opus). Stand 08.12.2026, 10:45. Nur gelesen, nichts gebaut/ausgeführt.
Pfade relativ zu `D:\VIctory-untrusted\samples-20261208\`. Abkürzungen: **KER** = ACDevkit__Kerosene, **LEO** = rdj415__LeonidaTools,
**SHA** = nass01900__ShadesMenu, **MOD** = modpapi__scripthook-vi (samples/trainer = Original des Chiev-/Nitrous-Trainers),
**NIT** = Nitrous-0xide__gta6-larp-trainer (vendor/shvi = Kopie von MOD), **CHV** = Lechefdev__chiev-vi, **VM** = 0x000NULL__vicehook (ViceMenu),
**WOO** = Woovie__vicehook-mod-menu, **MNY** = TheLinuxChoiceee__MenyooVI, **LVC** = larpingvibecoder__gta-vi-scripthook.

## 0. Drei Befunde vorweg (wichtig für alles Weitere)

1. **Host-Unterschied.** KER/LEO/MNY/VM/WOO laufen auf **ViceHook**, nicht auf ScriptHook VI. ViceHook fängt Fehler in Natives ab und gibt Nullen zurück (KER src/game.cpp:9). Unter unserem SHVI gibt es diesen Schutz nicht in gleicher Form. Ihre „im Spiel getestet“-Angaben gelten also für einen anderen Host.
2. **Chiev-Code ≠ Chiev-Doku.** CHV docs/TRAINER.md:160-161 beschreibt die Lösung (erstes Flag true, Bewegung aufschieben). Der NoClip in CHV samples/trainer/trainer.hpp:7147-7174 macht aber noch das Gegenteil: Er friert ein (:7150) und ruft `SET_ENTITY_COORDS(t, to, false, …)` (:7168). Die **reparierte Fassung steht in MOD** samples/trainer/trainer.hpp:2028-2077 (MoveTo mit Flag true :654-661). Das ist auch die Fassung, die NIT vendor/shvi/samples/trainer/trainer.hpp:2163-2218 übernommen hat.
3. **Der Absturzschutz steckt im KERN, nicht im Trainer.** MOD src/games/gta6/gta6_profile.cpp:1166-1354: Er begrenzt die Job-Wartezeit auf 20 ms (:1179). Ist ein Entity-Job offen, wird `SET_ENTITY_COORDS` aufgeschoben und im nächsten Tick nachgeholt, nach 3 s verworfen (:1248-1309). Eingebaut ist er **nur für `SET_ENTITY_COORDS`** (:1974-1980), nicht für `_NO_OFFSET`. Unser Kern meldet „ABI 1.7“ (shvi.log:1, Datei vom 02.12.); Upstream ist bei ABI 1.10 (MOD sdk/include/shvi/shvi.h:62). In unserer shvi_core.dll stehen die Log-Texte „update job“/„put off“ nicht (grep -a = 0 Treffer). **[Vermutung]** Unser Kern ist älter als der Fix vom 06.12. Ich habe Team 1 gefragt (fragen.md 10:40). Trifft das zu, ist ein **Kern-Update die Voraussetzung** für jeden NoClip, egal welche Umsetzung.

## 1. Vergleich der NoClip-Umsetzungen

| | KER/LEO/MNY (gleich) | SHA | MOD (= NIT, repariert) | CHV-Code (alt) | VM | LVC |
|---|---|---|---|---|---|---|
| Datei | KER src/noclip.cpp:129-181, 213-240; LEO identisch (diff: nur Kommentare/Namen); MNY src/features/noclip.cpp:152-210 | src/features/shades_features.cpp:3550-3592 | samples/trainer/trainer.hpp:2028-2077 | samples/trainer/trainer.hpp:7147-7174 | menu/menu.cpp:265-288 | trainer/features/60-misc.toml:30-40 |
| Aktivierung | Menü-Schalter oder einstellbare Taste (noclip.cpp:199-205, 214-216); Pad nur übers Menü | Menü-Schalter `s.noclip` (:3551) | Menü-Schalter `tp.noclip` (:2034); Hold::Frame | Menü-Schalter (:7147) | Menü-Schalter (menu.cpp:518) | Menü-Schalter |
| Bewegung | eigene Position `g_pos` (:131-132, bei >3 m Abweichung neu übernommen), **SET_ENTITY_COORDS mit Flag FALSE** (game.cpp:57), eingefroren + Kollision aus in jedem Frame (:161-162) | Position wird jedes Frame neu gelesen + Δ, **SET_ENTITY_COORDS_NO_OFFSET(…, true, false, false)** (:3584-3585), eingefroren, `SET_ENTITY_COMPLETELY_DISABLE_COLLISION` (:3553-3554) | eigene Position `want`, **nicht eingefroren**, Schwerkraft + Kollision aus (:2039-2043), **Flag TRUE** (:660), gemessener Höhenversatz `lift` (:2058-2065), bewegt nur bei Eingabe (:2068) | eigene Position, eingefroren (:7150), Flag FALSE (:7168), Kartengrenze `OnMap` (:7166) | Position jedes Frame gelesen, Flag FALSE (menu.cpp:54), eingefroren, Kollision aus (:267-268) | NO_OFFSET + Velocity 0 + Kollision aus pro Tick (:39) |
| Kamera-Bezug | GET_GAMEPLAY_CAM_ROT(2), Neigung einbezogen, seitlich waagerecht (:134-135, 155-156); Grad/Bogenmaß wird im Spiel ermittelt (:55, game.cpp:7-8); Blickrichtung = Kamera (:165) | camForwardVec, Kommentar: „RADIANS in GTA VI“ (:256-262) | rechnet mit Grad (×0.01745) (:2071-2072), `.guess = true` | wie MOD (Grad) (:7162-7163) | Vektor Kamera → Spieler, Grad/Bogenmaß egal (menu.cpp:270-276) | `$cam_heading` |
| Tempo | 10 m/s × 0.1-10 (:17, 38, 153), im Menü einstellbar (:206) | 5-120 m/s, Standard 25 (state.h:887, shades_ui.cpp:1013) | `tp.step` 1-500 m/s, Standard 5 (:1985) | `tp.step` × dt | 15 m/s | 1-200, Standard 15 (:35-36) |
| Boost/langsam | Shift ×4, Alt ×0.25 (:152) | Shift / L3 / A ×3, Alt / LB ×0.3 (:3555-3559) | – | – | Shift = 60 m/s (:277) | – |
| Hoch/runter | Space/E, Ctrl/Q; Pad RT/LT (:141, 147) | Space/Ctrl; Pad RT−LT (:3566-3571) | – (nur entlang der Kamera) | – | Space/Ctrl (:279) | – |
| Pad | linker Stick, Totzone 0.18 (:28-31, 145-146); XInput, 4 Slots gemischt (util.cpp:336-366) | linker Stick, Trigger, L3/A, LB (:3569-3571); eigener XInput-Leser (engine/gamepad.h:3) | Spiel-Control INPUT_MOVE_UD (:2066) | W/S | – | – |
| Tastatur | WASD, Space/E, Ctrl/Q, Shift, Alt (:139-141) | WASD, Space, Ctrl, Shift, Alt (:3562-3567) | W/S, Numpad 9 (trainer_main.cpp:34, 299) | W/S | W/S, Space/Ctrl, Shift | – |
| Zu Fuß / Fahrzeug | beides; das Fahrzeug fliegt mit, Wechsel wird erkannt (:230-237) | beides (moveEnt = Fahrzeug oder Spieler, :971/2687) | beides; Wechsel → neu greifen (:2045-2049) | beides (Target) | beides (`mover()`) | nur Ped |
| Frame-Zeit | dt aus Uhr, auf 0.1 s gedeckelt (main.cpp:85) | GET_FRAME_TIME, auf 0.001-0.05 begrenzt (:2681) | min(dt, 0.1) (:2067) | dt ohne Deckel (:7165) | GET_FRAME_TIME ohne Deckel (:277) | – |
| Beim Ausschalten | Kollision an, Einfrieren aus, Velocity 0, Alpha zurück, **unverwundbar bis zur Landung (max. 8 s)** (:64-70, 88-97, 117-127); Wiederherstellung nach Absturz/Reload über state.ini (:252-268) | Einfrieren aus, Kollision an, optional **Boden-Snap** über GET_GROUND_Z (:3588-3590, 281-295) | Schwerkraft + Kollision an (:2046) | Einfrieren aus (:7150) | Einfrieren aus, Kollision an (:284-288) | Kollision an |
| Extras | Transparenz, Unverwundbarkeit, Spiel-Eingaben gesperrt (:238), HUD (:242-250) | – | Höhenversatz-Korrektur | – | – | – |
| Im Spiel belegt | Doku „tested in game“ (noclip.cpp:163), aber unter ViceHook | unbelegt (README „very early build“) | CHV TRAINER.md:161, 203: 15 Sitzungen ohne Fehler, 17-28 fps, „experimentell“ | widerspricht der eigenen Doku | unbelegt für larp | unbelegt |
| Lizenz | MIT (KER/LEO LICENSE); MNY keine | **keine** | GPL-3 | GPL-3 | MIT | Apache-2.0 |

WOO hat keinen NoClip. Es ist nur ein Menü-Gerüst; die Pad-Kombination steht in src/vhmm.cpp:1137-1141.

## 2. Was ist bei hohem Tempo am absturzsichersten?

**Sprungweite pro Tick** (Höchstwert = Tempo × Faktor × Deckel der Frame-Zeit):
- KER: 10 × 10 × 4 × 0.1 = **40 m/Tick** (bei 25 fps: 16 m).
- SHA: 120 × 3 × 0.05 = **18 m/Tick**. Unter 20 fps wird es langsamer, weil die Frame-Zeit gedeckelt ist (:2681).
- MOD: 500 × 0.1 = **50 m/Tick** (Standard 5 m/s → 0.5 m).
- CHV-Code und VM: kein Deckel; ein Hänger-Frame ergibt einen beliebig großen Sprung.

**Streaming:** Keine der NoClip-Umsetzungen fordert während des Flugs Kollision an. Das gibt es nur in Teleport-Routinen: KER teleport.cpp:94-96, 146-147; SHA :282; VM menu.cpp:232. Wird die Kollision ausgeschaltet, gibt es im Flug nichts zum Durchfallen. Das Risiko liegt beim **Ausschalten über ungeladener Welt**. KER fängt das mit Unverwundbarkeit bis zur Landung ab (:117-127), SHA mit dem Boden-Snap (:3590).

**Flags / Einfrieren (belegt für unseren Host SHVI + Build 1794606036):**
- Erstes Flag false → Task-Abbau bei jedem Aufruf → Zugriffsverletzung bei schneller Wiederholung (CHV TRAINER.md:161; MOD trainer.hpp:655-660). Das betrifft KER, LEO, MNY, VM und den CHV-Code.
- Ein eingefrorener Ped, der jedes Frame versetzt wird → Hänger nach 3 s, Watchdog nach 30 s (MOD trainer.hpp:2028-2033). Das betrifft KER, SHA, VM und den CHV-Code.
- Jedes Frame die Position neu lesen und neu setzen → der Ped hebt sich um 1 m pro Frame (MOD :2029-2030), ein Fahrzeug um 0.55 m (CHV :7152-7155). Das betrifft SHA und VM.

**Ergebnis:** Am sichersten ist **MOD trainer.hpp:2028-2077 zusammen mit dem MOD-Kern (Move-Guard)**. Gründe: Flag true, nicht eingefroren, eigene Sollposition, Höhenversatz gemessen, dt ≤ 0.1, Bewegung nur bei Eingabe. Belegt sind 15 Sitzungen ohne Fehler (CHV TRAINER.md:161, 203).

**Gegenbeleg / Risiko:** NIT hat genau diesen Weg (Flag true, gleicher Kern-Stand mit Move-Guard: NIT vendor/shvi/src/games/gta6/gta6_profile.cpp:1233) trotzdem gesperrt. Grund: Am 07.12. folgte auf „zwei direkte SET_ENTITY_COORDS“ eine Zugriffsverletzung (NIT README.md:168-172; trainer.hpp:2215-2218). Ob das von Teleports mit großer Distanz oder vom NoClip kam, ist offen. **Kein Ansatz ist bewiesen absturzfrei.**

**[Vermutung]** Kevins „hohes Tempo → Absturz“ passt zu Flag false und Einfrieren, weil bei mehr Weg pro Tick mehr Task-/Job-Arbeit anfällt. Bewiesen ist das erst, wenn Team 1 per REA die Flags im alten trainer.asi gelesen hat (fragen.md 10:41).

## 3. Beste belegte Umsetzung je Feature

| Feature | Beste Quelle | Warum | Lizenz | Idee reicht / Code nötig |
|---|---|---|---|---|
| Fahrzeug-Boost | MOD trainer.hpp:1724-1728 (gleich: NIT :1847-1850, CHV :6801-6803; `veh.boost`: SET_VEHICLE_FORWARD_SPEED auf `veh.boostspeed` 5-150, Std. 40) – gleiche Namen wie Kevins alte Einstellungen | auf SHVI im Spiel gelaufen; Fallen dokumentiert: Motorrad wirft den Fahrer ab (CHV TRAINER.md:219), Tempo-Limit nur mit SET_ENTITY_MAX_SPEED (CHV TRAINER.md:154) | GPL-3 | **Idee reicht** (1 Native-Aufruf) |
| Variante „+X auf aktuelles Tempo“ | KER vehicles.cpp:747-750 (+15 m/s); VM menu.cpp:199-204 | weich statt Sprung auf Zielwert | MIT | Idee reicht |
| Teleport Wegpunkt (gestreamt) | NIT trainer.hpp:666-679 (MoveTo → START_PLAYER_TELEPORT(…, 1,1,1,0,0,1), 500-ms-Sperre); Flags belegt: MOD :2020-2024 „.checked 2026-12-06“ (alle false → unter die Karte) | Die Spiel-eigene Funktion lädt selbst die Umgebung; ersetzt direkte Koordinaten, die bei NIT abstürzten (README:168-172) | GPL-3 | Idee reicht |
| Teleport mit Bodensuche (Ersatz) | KER teleport.cpp:1-275: Halten in 40/140/8/…-m-Stufen + REQUEST_COLLISION + HAS_COLLISION_LOADED + 2,5 s Aufsicht + Rückkehr nach Hause | sehr gründlich, aber auf ViceHook und mit Flag false (game.cpp:57) | MIT | Idee übernehmen, mit Flag true neu schreiben |
| Fahrzeug-Spawn | MOD trainer.hpp:879-910 (VI_CREATE_VEHICLE_ASYNC über ein Spiel-Skript, Task-Pin nötig, **ABI 1.7**, passt zu unserem Kern); „Platz frei suchen, altes Auto einfrieren, einsteigen, Tempo übernehmen“: KER vehicles.cpp:335-424 | MOD = einziger SHVI-Weg (KER nutzt ViceHooks vspawn, game.cpp:460-467); KER-Ablauf = gutes Verfahren | MOD GPL-3, KER MIT | **MOD: Code-nah** (Byte-Layout b[0..10] :882-890 = Fakt/Schnittstelle, [Vermutung] als Fakt nachbaubar, Kevin/Team 1 entscheiden); KER-Ablauf: Idee reicht |
| Einsteigen ins nächste Auto | NIT README:93-99: TASK_ENTER_VEHICLE statt SET_PED_INTO_VEHICLE (Freeze bei streamendem Fahrzeug) | im Spiel belegt (Lauf 20:36) | GPL-3 | Idee reicht |

## 4. Vorschlag für Kevins Wunsch-Steuerung

Hier Kevins Belegung (kevin-wuensche.md), zusammengesetzt aus belegten Bausteinen. Der **Mehrfachdruck (4×)** findet sich in keinem Repo (grep über alle Samples ohne Treffer) → **[eigene Lösung]**, aus belegten Teilen gebaut.

| Aktion | Pad (Xbox / PS5) | Tastatur | Baustein + Quelle | Idee/Code, Lizenz |
|---|---|---|---|---|
| NoClip an/aus | 4× Steuerkreuz unten innerhalb ~1,2 s [Wert = Vorschlag, Kevin wählt] | einstellbare Taste (z. B. F11 wie KER-HUD/MNY) | Flanken-Erkennung „gedrückt in diesem Tick“: WOO vhmm.cpp:1124-1131 (press[]), KER ui::keyPressed (noclip.cpp:214). Zähler + Zeitfenster = [eigene Lösung]. Nicht auslösen, solange das Menü offen ist (Idee WOO :1137 nur bei g_padOpen) | Idee; MIT |
| Vor/zurück/seitlich | linker Stick, Totzone 0.18 | W/S/A/D | KER noclip.cpp:28-31, 139-146, 155-159 | Idee; MIT |
| Hoch/runter | RT hoch / **LB** runter [Vorschlag, weil LT jetzt rückwärts ist] | Space/E, Ctrl/Q | KER :141, 147 | Idee; MIT |
| Rückwärts (LT/L2 halten) | LT > 0.5 → Bewegungsrichtung umkehren | S | Umkehr = Vorzeichen wie MOD `noclipInput_ - GET_CONTROL_NORMAL` (:2066); LT-Lesen KER :147 | Idee |
| Boost (B/Kreis halten) | B ×4 | Shift ×4 | Faktor KER :152 (×4), SHA :3556-3560 (Pad-Boost auf Taste A/L3 ×3) | Idee; MIT / SHA ohne Lizenz → nur Idee |
| Tempo-Stufen | Steuerkreuz links/rechts = Stufe −/+ | Bild↓/Bild↑ oder Numpad −/+ [Vorschlag] | Stufen statt freier Zahl: KER-Bereich 0.1-10× (:38, 206). **Stufen-Tabelle mit Deckel: [eigene Lösung]** (z. B. 2/5/10/25/50/100 m/s) | Idee |
| Bewegungs-Kern | – | – | MOD :2028-2077: kein Einfrieren, Schwerkraft + Kollision aus, eigene Sollposition, `lift`-Messung, Flag **true** (:660), dt ≤ 0.1 (:2067), nur bei Eingabe bewegen | GPL-3 → **Idee reicht** (Verfahren ist in Kommentaren beschrieben); Kern-Schutz siehe 0.3 |
| Sprung-Deckel | – | – | dt-Deckel belegt (KER main.cpp:85, MOD :2067, SHA :2681). Zusätzlich **max. Meter pro Tick** (z. B. ≤ 10 m) = [eigene Lösung], Wert per Testlauf bestimmen | – |
| Kamera-Richtung | – | – | Grad/Bogenmaß ist **widersprüchlich belegt**: MOD ×0.01745 (:2071) vs. SHA „radians“ (:256). Sicherster Weg: VM menu.cpp:270-276 (Vektor Kamera → Spieler, einheitenfrei) oder KERs Messung im Spiel (noclip.cpp:55) | Idee; MIT |
| Spiel-Eingaben sperren | – | – | KER noclip.cpp:238 (blockGameInput ist ViceHook-API; SHVI-Gegenstück → Team 1/3) | Idee |
| Beim Ausschalten | – | – | Schwerkraft + Kollision an (MOD :2046), Velocity 0 (KER :69), unverwundbar bis zur Landung, max. 8 s (KER :117-127), Wiederherstellung nach Reload (KER :252-268) | Idee; MIT |
| Zu Fuß | – | – | nur mit Kern-Move-Guard + Flag true freigeben (CHV TRAINER.md:160-161); bis Team 1 den Kern bestätigt hat: **gesperrt lassen** wie im alten Trainer | – |
| Pad-Quelle | XInput (4 Slots gemischt) | – | KER util.cpp:336-366. **PS5 unter larp läuft über SDL, nicht XInput** (KER util.cpp:326, FEATURES.md:36) → offen, Frage an Team 3 (10:42) | Idee; MIT |

## 5. Lizenzen

| Repo | Lizenz | Beleg |
|---|---|---|
| ACDevkit__Kerosene | MIT | LICENSE:1-3 |
| rdj415__LeonidaTools | MIT (Copyright Kerosene) | LICENSE:1-3 |
| nass01900__ShadesMenu | **keine** → nur Ideen, nie Code | kein LICENSE im Repo (ls) |
| Nitrous-0xide__gta6-larp-trainer | GPL-3 | LICENSE:1-2 |
| modpapi__scripthook-vi | GPL-3 | LICENSE:1-2 |
| Lechefdev__chiev-vi | GPL-3 | katalog-scout-a |
| 0x000NULL__vicehook | MIT | LICENSE:1-3 |
| Woovie__vicehook-mod-menu | MIT (Datei vorhanden; Scout A hatte „unklar“) | LICENSE:1-3 |
| TheLinuxChoiceee__MenyooVI | keine | katalog-scout-a |
| larpingvibecoder__gta-vi-scripthook | Apache-2.0 | katalog-scout-a |

## Risiken / offen
1. Möglicherweise fehlt unserem Kern der Move-Guard ([Vermutung], Team 1). Ohne ihn hängt jeder Koordinaten-NoClip (MOD gta6_profile.cpp:1166-1173).
2. NIT sperrt NoClip trotz Flag true und Guard (NIT README:168-172). Deshalb muss der neue NoClip zuerst mit Log-Zählern pro Tick getestet werden (Testlauf-Muster).
3. Die Kamera-Einheit ist widersprüchlich belegt (siehe 4.).
4. PS5-Pad: Gibt XInput unter larp das DualSense nicht weiter, funktionieren 4× Steuerkreuz unten, B und LT auf PS5 nicht. Die Pad-Quelle ist zu klären.
5. Boost auf dem Motorrad wirft den Fahrer ab (CHV TRAINER.md:219).
