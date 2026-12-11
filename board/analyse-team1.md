# analyse-team1 (Kern & Absturzsicherheit) – Besitzer: Analyse-Team 1 – Status: fertig

Stand 08.12.2026. Quellen nur gelesen, nichts gebaut oder gestartet. larp/Spiel lief nicht (tasklist ohne Treffer).
Pfadkürzel: `S\` = `D:\VIctory-untrusted\samples-20261208\`, `H\` = `D:\VIctory-scripthook\shvi\`.
REA: `H\plugins\trainer.asi`, SHA256 9b73377c…7fa0, Ghidra 12.2, danach close_binary. Ergänzend `dumpbin /disasm`
(VS-BuildTools 14.44, derselbe Weg wie in `D:\VIctory-analysis\trainer-rea\befunde.md:8`).

## Kurzfassung
| Frage | Ergebnis | Beleg |
|---|---|---|
| Host | **modpapi ScriptHook VI, alter Stand** (ABI 1.7, Datei vom 02.12.), Start „hosted“ | `H\shvi.log:1`; Funktionstabelle passt Byte für Byte zu `S\modpapi__scripthook-vi\sdk\include\shvi\shvi.h:96-131` |
| Move-Guard (a) im Kern? | **Nein.** Erst modpapi (Stand 07.12.) / Chiev haben ihn | grep über `H\shvi_core.dll`: 0 Treffer für „put off“, „update job“, „move_putoff“ |
| Alter NoClip, erstes Flag (b)? | NoClip ruft **gar nicht SET_ENTITY_COORDS**, sondern `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` (ungeprüfter Name/Parameter), jeden Tick | REA FUN_180038cd0 |
| Alte Teleports | SET_ENTITY_COORDS mit **erstem Flag false** (genau Muster (b)) | dumpbin 0x18003835A u. a. |
| Ursache von Kevins NoClip-Absturz | **nicht belegt**; (a) ist möglich, weil der Kern keinen Schutz hat; (b) betrifft den NoClip selbst nicht direkt | siehe §3 |
| Empfehlung | Aktueller modpapi-Kern (Move-Guard) + Bewegung nach modpapi `trainer.hpp:654-661, 2034-2074` | §5 |

---

## 1. Host / ABI, Laden, Tick-Modelle

**Unser Host.** `H\shvi.log:1` „ScriptHook VI core, ABI 1.7. Host game_scarlett_master.exe (hosted start)“;
eingeschaltet über `D:\VIctory-scripthook\mod-env.cmd:3-4` (`VICTORY_SCRIPTHOOK=1`, `VICTORY_SCRIPTHOOK_DIR`).
`shvi_core.dll` ist vom 02.12. (Sicherungen `D:\VIctory-scripthook\_backup\shvi_core.dll.vor-*`, letzte 02.12. 09:43).
Das alte trainer.asi nutzt dieselbe Tabelle: `shvi_plugin_load` (0x1800694d0) prüft `abi_major==1` und
`size>=0xB8`, ruft `+0x60` (= `keyboard_register`) und `+0x28` (= `script_register`). Im NoClip werden `+0x40/+0x48/+0x50`
genutzt (= `native_init/native_push64/native_call`). Offsets laut `shvi.h:96-131`. **Beleg:** Basis = modpapi-SDK.

**Ladeweg.** Plugins exportieren `shvi_plugin_load` und bekommen eine Funktionstabelle; keine Import-Bibliothek; Ordner
`shvi\plugins\` (`S\modpapi__scripthook-vi\docs\ARCHITECTURE.md:81-87`). Unser trainer.asi exportiert genau eine Funktion
`shvi_plugin_load` (dumpbin /exports, RVA 0x694D0). larp-Hostvariante von Chiev: `SHVI_LOAD_DLLS` + Export
`victory_on_title_mapped` (`S\Lechefdev__chiev-vi\hosts\larp\shvi-loader.patch:5-10, 31-37`). Wir nutzen stattdessen
`VICTORY_SCRIPTHOOK` (eigener Start, oben).

**Tick-/Thread-Modelle (alle Repos):**
| Repo | Modell | Beleg | passt zu uns? |
|---|---|---|---|
| modpapi (= unser Kern) | Tick nach dem äußersten `script_call` auf dem Spiel-Thread; darin (1) Fibers je Skript (`script_register` + `script_wait`), (2) `tick_register` (ABI 1.1): einfache Rückrufe direkt auf dem Spiel-Thread, kein Fiber | `ARCHITECTURE.md:145-158, 236-240`; Tick-Ort `src\games\gta6\gta6_profile.cpp:1128-1149`; Logbeleg `H\shvi.log:71` „tick after script_call“ | **ja, direkt** |
| Chiev VI | Kopie von modpapi (Commit 78032d49) mit Erweiterungen; gleiches Modell | `S\Lechefdev__chiev-vi\NOTICE:8-12` | ja (gleiche ABI-Familie, Chiev = ABI 1.10, `sdk\include\shvi\shvi.h:61-62`) |
| Geckomacabre | `ScriptHookVI.dll` leitet nur an einen in larp eingebauten Host (`LARP_SHVI=1`) weiter; Fibers auf dem Skript-Thread + eigene `scriptRegisterTick` | `README.md:5-10, 39-41, 55` | **nein** (anderer Host, „not part of upstream larp“) |
| nanoeray | ScriptHookV-API, eine Fiber je Skript auf dem Skript-Thread | `README.md:11, 217` | nein (eigener Hook; Build-Nr. 930.048.020 laut Katalog) |
| larpingvibecoder | eigener Hook über Byte-Muster, Features als TOML | Katalog Scout A | nein |
| jamubc | Lua-Engine + Injector | Katalog Scout A | nein (Injektion) |
| LimitGrenadierEsteem | „Sunward“ Hook, ABI 1 eigene Exporte, Init/Tick/Shutdown auf Besitzer-Thread; README: Spielsitzung „pending“, Gameplay-Schnittstellen „unverified“ | `README.md:3, 69-76` | nein |
| JOperatingSystem | leeres Repo (nur `README.md` mit Überschrift) | `ls` | – |

**Welches Modell ist sicher?** Belegt sicher ist: alles läuft auf dem Spiel-Thread im modpapi-Tick. Der Move-Guard greift
nur auf „Plugin-Ticks“ (`t_tickThread` gesetzt, `gta6_profile.cpp:1146-1149`, Abfrage `:1286`) und holt aufgeschobene
Bewegungen am Tick-Anfang nach (`:1790-1791`). Beide modpapi-Trainer-Beispiele nutzen `script_register`
(`samples\trainer\trainer_main.cpp:373`; Chiev `:622`) – das ist der getestete Weg. `tick_register` ist laut Doku
fiber-frei (ARCHITECTURE.md:236), ob der Move-Guard dort genauso greift, habe ich **nicht** geprüft [offen].
→ Empfehlung: `script_register` wie die Beispiele.

## 2. Absturzmuster (a) Hänger und (b) Flag false – Code-Belege

Herkunft: Die Zeilen `docs/TRAINER.md:160-161` stehen **wortgleich in modpapi** (`S\modpapi__scripthook-vi\docs\TRAINER.md:161`
und Umgebung); Chiev hat sie übernommen. Die Lösung liegt **im Host-Kern, nicht im Trainer**.

**(a) Hänger: SET_ENTITY_COORDS wartet ohne Zeitlimit auf Entity-Jobs (0x14542C600).**
- Chiev `src\games\gta6\gta6_profile.cpp:1504-1513` Befund/Stack; `:1519-1531` Job nur 20 ms abfragen (`kJobWaitLimitUs`);
  `:1533-1546` `JobWaitDetour`: auf Plugin-Tick und Job offen → Native per Ausnahme 0xE0534856 verlassen;
  `:1550-1566` vorher prüfen, ob ein Job der Entity offen ist; `:1572-1584` `SehMoveGuardBusy`;
  `:1585-1653` Bewegung aufschieben, bis zu 4 Bewegungen merken, nach 3 s verwerfen; `:1663-1687` `MakePendingMoves`
  am Tick-Anfang; `:1688-1693` Handler-Hülle; `:1695-1704` MinHook auf `exe+0x542C600` (Aufruf `:3203`);
  **nur für den Hash `SET_ENTITY_COORDS`** (`:2437-2440`); Testschalter `shvi\move_putoff_test.txt` (`:3206-3208`).
- Gleicher Code in modpapi: `gta6_profile.cpp:1166-1354`, Installation `:1976`.
- Kein anderes Repo hat so etwas (grep `put off|JobWait|MoveGuard` nur in modpapi, Chiev, enVI-Kopie laut Katalog).

**(b) Erstes Flag false beendet Ped-Tasks → Zugriffsverletzung 0x143652E11.**
| Repo | Stelle | erstes Flag | Urteil |
|---|---|---|---|
| modpapi | `samples\trainer\trainer.hpp:654-661` `MoveTo` (Begründung 655-659), NoClip `:2034-2074` über `MoveKeepingTasks` | **true** | richtig, auch NoClip |
| Chiev | Teleport `trainer.hpp:3630-3634`, Launch `:2156` | true | richtig |
| Chiev | **NoClip `trainer.hpp:7168`** `SET_ENTITY_COORDS(t, to, false, …)` | **false** | **widerspricht der eigenen TRAINER.md:161** (Scout-A-Angabe „Chiev-NoClip mit true“ ist falsch) |
| Chiev | `:2378` Skydive, `:3573`, `:4257`, `:5819`, `:5846`, `:6116`, `:7021`, `:7059` | false | Einzelaufrufe bzw. fremde Entities; Risiko geringer, aber nicht belegt sicher |
| nanoeray | `trainer\trainer.cpp:161` (Teleport) | false | und: nanoeray setzt den Namen „SET_ENTITY_COORDS“ auf Hash **0xA3DF0FC3F6E71CA9** (`src\core.cpp:738`) – modpapi führt diesen Hash als `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET`, Stufe „guide“, den echten SET_ENTITY_COORDS als 0xF9F5FD94F97BC258 „verified-medium“ (`sdk\include\shvi\natives_full.hpp:4867, 6665`). Widerspruch der NativeDBs. |
| larpingvibecoder | `trainer\features\60-misc.toml:19`, `20-teleport.toml:24,26,39` | `SET_ENTITY_COORDS_NO_OFFSET`, Flags false | anderes Native; ob (a)/(b) dort gilt: unbelegt |
| Kerosene/MenyooVI/ViceMenu | (Katalog Scout A: `game.cpp:57`, `gx.cpp:80`, `menu.cpp:54`) | false | Team 2 prüft; anderer Hook (ViceHook) |

**Weiteres Detail aus modpapi-NoClip (gut):** `dt` auf 0,1 s gekappt (`trainer.hpp:2067`), Schwerkraft+Kollision aus statt
FREEZE (`:2039-2043`), erkennt eine vom Kern ausgelassene Bewegung und macht von der echten Position weiter (`:2058-2064`).
Chiev-NoClip (`:7147-7175`) hat **keine** dt-Kappung (`:7165`) und nutzt FREEZE (`:7150`).

## 3. Alter trainer.asi (REA, statisch)

**NoClip-Funktion `FUN_180038cd0`** (gefunden über String „noclip: keys …“ @0x1800be6d0 → Xref 0x180039a48):
1. **Nur im Fahrzeug**: zu Fuß Abbruch mit „noclip: refused on foot (crashed the game four times on 2026-12-01)“ (@0x1800be630).
2. Beim Einschalten: `FREEZE_ENTITY_POSITION(ent, 1)`, `SET_ENTITY_INVINCIBLE(ent, 1)`; beim Ausschalten FREEZE 0.
3. **Jeden Tick**, sobald gesteuert wird: Position neu mit `GET_ENTITY_COORDS(ent, 1)` lesen (kein eigener Positionsspeicher),
   Schritt addieren, dann **`_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET(ent, x, y, z, 0.0, false, false, 0.0)`**
   (8 Push-Zellen; Name laut modpapi-NativeDB Stufe „guide“ = Name und Parameter **ungeprüft**, `natives_full.hpp:6665`),
   danach im Fahrzeug `SET_ENTITY_HEADING`, dann `REQUEST_COLLISION_AT_COORD(x,y,z)` jeden Tick.
4. **Tempo pro Tick:** `schritt = min(dt, 0,1) × Streamingfaktor × min(Boost × tp.noclipspeed, 60)`; Boost = 2,0 bei
   `IS_CONTROL_PRESSED(0, 0x8FFC75D6 = INPUT_SPRINT)` oder Flag `+0x34`. Größter Sprung pro Tick: **60 m/s × 0,1 s = 6 m**
   (bei 30 fps ≈ 2 m). Streamingfaktor aus `GET_NUMBER_OF_STREAMING_REQUESTS` (alle 250 ms): >150 Anfragen → linear
   runter bis 0,25; ≥601 → **0 (Stillstand)** bis <300. → Der alte Autor hat Streaming-Überlast bei Tempo selbst vermutet.
   Höheres Tempo = **größere Sprünge pro Tick bis 6 m**, mehr Streaming und mehr Kollisionsanfragen.
5. Andere Bewegungen im alten Trainer: generischer Helfer `FUN_1800382c0` und weitere Stellen rufen
   `SET_ENTITY_COORDS(ent, pos, 0, 0, 0, 0, -1.0f)` – **erstes Flag false** (dumpbin: `xor ecx,ecx` ×4 + `mov ecx,0BF800000h`
   bei 0x18003835A, 0x18001B34D, sowie Fenster bei 0x18001317F, 0x18005E00B). Das ist die alte modpapi-`MoveTo` vor dem Fix vom 06.12.
   Datei trainer.asi ist vom 06.12. 14:33, Kern vom 02.12. → beide vor dem Fix.

**Passt das zu (a)/(b)?**
- (a) **möglich, nicht belegt**: Der Kern hat keinen Job-Schutz. Ob `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` denselben
  Job-Warteweg (0x14542C600) nimmt, ist nicht geprüft [Vermutung]. Selbst der neue modpapi-Guard schützt **nur** den Hash
  SET_ENTITY_COORDS (`modpapi gta6_profile.cpp:1976`) – das alte Native wäre auch mit neuem Kern ungeschützt.
- (b) **für den NoClip nicht direkt belegt**: anderes Native, Flags-Bedeutung unbekannt. Für die alten **Teleports** passt (b) genau.
  Kevins 4 Abstürze zu Fuß (01.12., „Zugriffsverletzung in Spielcode“) passen im Muster zu (b) (Task-Abbau nur bei Peds)
  [Vermutung]; Beweis wäre die Absturzadresse = 0x143652E11 bzw. ein Hänger in `WaitForSingleObject` + Watchdog nach 30 s.
- Tempo: Sprungweite bis 6 m/Tick und Dauer-Streaming sind belegt; dass genau das abstürzt, ist **unbelegt**.
- **Nächster Schritt (Beweis):** vorhandene Absturzberichte/Logs vom 01.12. und von Kevins NoClip-Abstürzen auf Adresse
  0x143652E11 (→ b) oder Hänger ~30 s vor Ende (→ a) prüfen. Wer: Hauptagent. Keine Codeänderung nötig dafür.

## 4. Lizenzen (Bau-Regel aus entscheidungen.md: ohne Lizenz nie Code kopieren; bei MIT Hinweis mitführen)
| Repo | Lizenz | Beleg | Übernahme |
|---|---|---|---|
| modpapi/scripthook-vi | GPL-3.0-or-later; NativeDB-Daten CC BY 4.0 | `LICENSE:1-2`; Chiev `NOTICE:8-12` | Code → Trainer wird GPL-3; NativeDB-Daten mit Namensnennung |
| Lechefdev/chiev-vi | GPL-3.0-or-later (Basis modpapi) | `NOTICE:1-3, 8-12` | wie modpapi |
| Geckomacabre/Script-Hook-VI | zlib | `Cargo.toml:6`, `LICENSE` | Code erlaubt, Herkunft nicht falsch darstellen |
| nanoeray/ScriptHookVI | MIT | `LICENSE:1-3` | Code erlaubt mit MIT-Hinweis |
| larpingvibecoder/gta-vi-scripthook | MIT OR Apache-2.0 | `Cargo.toml:19` | Code erlaubt mit Hinweis |
| jamubc/ScriptHookVI | MIT | `Cargo.toml:6` | erlaubt mit Hinweis (für uns unpassend) |
| JOperatingSystem/ScriptHookVI | keine | keine LICENSE | nichts kopieren (Repo ist leer) |
| LimitGrenadierEsteem/ScriptHookVI | **keine** | keine LICENSE-Datei | **nie Code kopieren**, nur Idee |
| alter trainer.asi | unbekannt, kein Quellcode | – | nur Ideen (Kevin: alten Code nicht übernehmen) |

## 5. Empfehlung: Basis
| Baustein | Inhalt | IDEE reicht oder CODE? | Lizenz | Beleg |
|---|---|---|---|---|
| Host | **modpapi ScriptHook VI, aktueller Stand (bfb9a3e, 07.12., ABI 1.10)** statt unseres Kerns vom 02.12. Wir nutzen den Kern unverändert als eigenes Programm; der Trainer spricht nur über `shvi.h` mit ihm | Kern = fertiges Programm, kein Kopieren in unseren Trainer. `shvi.h` muss eingebunden werden → [offen: ob das Einbinden eines GPL-Headers den Trainer GPL macht, entscheidet Kevin; Wahl A/B laut entscheidungen.md] | GPL-3 | `docs\TRAINER.md:160`, `gta6_profile.cpp:1166-1354, 1976` |
| Plugin-Modell | `shvi_plugin_load` + `script_register` (Fiber auf Spiel-Thread), wie beide Trainer-Beispiele | Idee reicht | – | `trainer_main.cpp:373` |
| Bewegung | `SET_ENTITY_COORDS` (Hash 0xF9F5FD94F97BC258, „verified-medium“), **erstes Flag true**, übrige false, letzter Wert -1.0f | Idee reicht (Fakt/Verfahren) | GPL-3-Quelle, aber Fakt | modpapi `trainer.hpp:654-661`, `TRAINER.md:161` |
| NoClip-Schleife | eigene Sollposition führen; ausgelassene Bewegung erkennen und von echter Position weitermachen; dt ≤ 0,1 s; Schwerkraft+Kollision aus; Pitch der Kamera | Idee reicht (selbst schreiben) | GPL-3-Quelle | modpapi `trainer.hpp:2034-2074` |
| Tempo-Grenze | Sprung pro Tick begrenzen; Streaming-Bremse wie im alten Trainer ist eine Idee, Wirkung unbelegt [Vermutung] | Idee | – | REA FUN_180038cd0 |
| Nicht nehmen | `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` (ungeprüft, nicht vom Guard geschützt); Chiev-NoClip `:7168` (Flag false); FREEZE + Neu-Lesen jeden Tick | – | – | §2, §3 |

Wichtig: Kern-Update braucht vorher Virenprüfung (Regel „Updates auf Viren prüfen“) und Kevins Freigabe; Bauen ist nicht
Aufgabe von Team 1.

## 6. Pad-Eingabe unabhängig vom Pad-Typ (Zusatzfrage Team 2/3)
| Weg | Sieht DualSense unter larp? | Beleg |
|---|---|---|
| **Spiel-Steuer-Natives** `GET_CONTROL_NORMAL(0, INPUT_*)`, `IS_CONTROL_PRESSED`, `IS_CONTROL_JUST_PRESSED` | **ja** [Vermutung mit starkem Indiz]: das Spiel bekommt seine Eingabe von larp, egal welches Pad; der alte NoClip liest so Bewegung und Boost | alter trainer.asi FUN_180038cd0: `GET_CONTROL_NORMAL` mit 0x4D8FB4C1 MOVE_LR, 0xFDA83190 MOVE_UD, 0x26E9CD17 SCRIPT_RT, 0x2B314A1E SCRIPT_LT; `IS_CONTROL_PRESSED(0, 0x8FFC75D6 SPRINT)` = Boost. Namen: modpapi `samples\trainer\trainer_data.inc:96-125`. NativeDB: IS_CONTROL_PRESSED / IS_CONTROL_JUST_PRESSED „verified-high“, GET_CONTROL_NORMAL „corroborated“, DISABLE_CONTROL_ACTION „verified-high“ (`natives_full.hpp:14029-14102`). Chiev TRAINER.md:181: Wegpunkt „with the pad“ gesetzt. |
| `IS_DISABLED_CONTROL_*` | nicht in modpapi-NativeDB gefunden (grep 0 Treffer) | `natives_full.hpp` |
| Host-ABI | **keine** Pad-API; nur `keyboard_register` (Tastatur, Fensterthread) | `shvi.h:96-131` |
| XInput | **nein** für DualSense ohne Umsetzer; Chiev-Menü liest nur XInput | Chiev `trainer_main.cpp:129-149` |
| eigener HID-Leser | ja, so macht es der alte Trainer zusätzlich („pspad“): SetupDi*/HidD_*/CreateFileW im Import-Text, Log „[plugin] pspad: DualSense (USB) opened“ | `H\shvi.log:311`; Strings in trainer.asi |
Empfehlung: Menü und NoClip über **Spiel-Steuer-Natives** (eine Quelle für alle Pads), Menütasten dabei mit
`DISABLE_CONTROL_ACTION` vor dem Spiel verbergen (Log `H\shvi.log`: „UI_DISABLE_MENU_CONTROLS bound to DISABLE_CONTROL_ACTION“).
Offen/nicht belegt: welche INPUT_* das Steuerkreuz (D-Pad) und B/Kreis sind – nur `INPUT_SCRIPT_PAD_DOWN` als Name in
`modpapi docs\SDK.md:113` gesehen, Hash nicht. Wie der alte Trainer „4× Steuerkreuz unten“ erkennt, ist nicht ausgewertet
(nur String @0x1800be588) [offen].
