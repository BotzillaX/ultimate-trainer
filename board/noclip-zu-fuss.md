# NoClip zu Fuß – Untersuchung (08.12.2026)

Nur gelesen. Kein Code geändert, nichts gebaut, Spiel nicht gestartet, nichts ins Spiel kopiert.

Kürzel:
- ALT = `D:\VIctory-work\r17-mod\src\scripthook-vi\samples\trainer\trainer.hpp` (alter Trainer)
- NEU = `D:\fdg\ultimate-trainer\src`
- MOD = `D:\VIctory-build\shvi-core-bfb9a3e\src` (modpapi scripthook-vi, Commit bfb9a3e, ABI 1.10)
- S = `D:\VIctory-untrusted\samples-20261208`
- EXE = `D:\fdg\game_scarlett_master.exe` (Build 1794606036, Basis 0x140000000)

## Ergebnis in Kürze

1. **Die Abstürze vom 01.12. sind gefunden**, mit Adresse und Aufrufkette. Sie stehen in `D:\victory-appdata\data\7952987A\crashes.log`. Dazu gibt es sechs Speicherabbilder.
2. **Die Ursache ist jetzt im Spielcode belegt** (bisher laut analyse-team1 §3 „nicht direkt belegt“): Der alte NoClip rief `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` mit `p5 = false`. Bei einer Figur landet dieser Aufruf in derselben Spielfunktion wie `SET_ENTITY_COORDS` mit erstem Flag false. Das ist genau der Weg, den modpapi als Absturzursache beschreibt. Bei einem Fahrzeug geht derselbe Aufruf in eine andere Funktion. Deshalb flog das Auto und die Figur stürzte ab.
3. **Eine belegte Lösung gibt es, und sie ist im Ultimate Trainer schon eingebaut**: nur `SET_ENTITY_COORDS` mit erstem Flag true, kein Einfrieren, Schwerkraft und Kollision aus, Kern mit Move-Guard. Quelle: MOD `samples\trainer\trainer.hpp:654-661` und `:2025-2077`, `docs\TRAINER.md:160-161, 203`.
4. **Für Kevins Spiel zu Fuß ist das noch nicht bewiesen.** Der neue Kern lief heute nur im Fahrzeug. Zu Fuß fehlt der Test. Dafür ist kein neuer Code nötig, nur der vorhandene Schalter `settings.noclipfoot 1`. Der Testschritt steht in §5.
5. Kein anderer GTA-VI-Trainer hat einen besseren Beleg. Es gibt keinen Issue und keinen Changelog-Eintrag „on-foot noclip crash fixed“.

---

## 1. Was ist am 01.12. abgestürzt?

### 1.1 Fundorte

| Was | Wo | Stand |
|---|---|---|
| Absturzliste mit Adresse, Registern, Aufrufkette | `D:\victory-appdata\data\7952987A\crashes.log` (97 KB, bis 05.12.) | gelesen |
| Spiel-Kontext je Absturz (Position, Streaming, Skripte) | `D:\victory-appdata\data\7952987A\temp\gta6-victory-20261201-*.crash.log` | gelesen |
| Speicherabbilder, je etwa 313 MB | gleicher Ordner: `e1cd911a…dmp` (15:25:42), `c383632b…dmp` (18:56:22), `1027b06c…dmp` (19:03:40), `bacd1092…dmp` (19:07:34), `ebee27b3…dmp` (19:12:18), `e52f4ae5…dmp` (19:23:25) | vorhanden, **nicht geöffnet** |
| Emulator-Logs der Sitzungen | `D:\VIctory-analysis\logs-archiv\victory-nvidia-play-20261201-175406-11408.log`, `…-180553-12216.log`, `…-181051-896.log` (Zeiten im Namen sind UTC) | gelesen, keine Trainer-Zeilen darin |
| ScriptHook-Log vom 01.12. | nicht archiviert. `D:\VIctory-captures\shvi-logs` beginnt am 04.12. | fehlt |
| Zwei weitere Abstürze zu Fuß am 06.12. mit Trainer-Log | `%LOCALAPPDATA%\larp\data\7952987A\crashes.log` und `D:\VIctory-captures\shvi-logs\shvi-20261206-014100.log`, `shvi-20261206-143133.log` | gelesen, **neu** |

Die Datei `%LOCALAPPDATA%\larp\…\crashes.log` aus dem Auftrag beginnt erst am 05.12. Die Einträge vom 01.12. liegen im alten VIctory-Ordner (siehe oben).

### 1.2 Die Abstürze

Alle Zeiten Ortszeit. Adressen als Bild + Versatz, in Klammern die Adresse im Spiel.

| Zeit | Fehler | Stelle | Aufrufkette (innen zuerst) | Thread |
|---|---|---|---|---|
| 01.12. 15:25:38 | Lesen von 0x1C100000004 | +0xD1A89E (0x140D1A89E) | D1A6EF, 878E22, 11B071C … 13A9253, **50B2006**, 44C177, 52822A1 | Arbeits-Thread |
| 01.12. 18:56:19 | Schreiben nach 0 | +0x2215C35 | 2215ECA | Wachhund des Spiels |
| 01.12. 19:03:36 | Schreiben nach 0x1044000008 | +0x18AB73 (0x14018AB73) | **50B212E**, 44C177, 52822A1, 52820D4 … | Arbeits-Thread |
| 01.12. 19:07:31 | Sprung nach 0 | 0x0 | 8E2499, 8E18C8, 8E179E … 519ECA2, 2D66FD, 888FC7, 486012 | Arbeits-Thread |
| 01.12. 19:12:15 | Schreiben nach 0x1044000008 | +0x18AB73 | **50B212E**, 44C177, 52822A1 … | Arbeits-Thread |
| 06.12. 01:41:01 | Sprung nach 0xEBF470FE3 (kein Code) | – | **50B20BF**, 44C177, 52822A1 … | Arbeits-Thread |
| 06.12. 14:31:33 | Schreiben nach 0x1044000008 | +0x18AB73 | **50B212E**, 44C177, 52822A1 … | Arbeits-Thread |

Dazu:
- 19:03 steht nicht im Kommentar ALT `:2676`, ist aber dieselbe Stelle wie 19:12.
- 18:46:42 (+0x4E0AA96) ist der Flug mit etwa 100 m/s (ALT `:2721`). 19:23:22 (+0x20D63F, wieder über **50B2006**) konnte ich keiner Trainer-Aktion zuordnen, weil das ScriptHook-Log fehlt.
- Nach jedem Eintrag folgt 4 s später ein zweiter bei +0x22106E0. Das ist nur der Absturzmelder des Spiels (belegt in `D:\VIctory-analysis\optimierung-20261202\p7-f11-absturz.md:18`).
- Alle Abstürze passierten im Unterschlupf, Spieler-Position etwa -2352 / -5522 / 3 bis 8, „Streaming Requests“ 1 bis 81. Streaming war also nicht die Ursache.

### 1.3 Was an den Stellen steht (dumpbin auf EXE, derselbe Weg wie `D:\VIctory-analysis\trainer-rea\befunde.md`)

**Die „vier verschiedenen Stellen“ sind zum größten Teil eine Stelle.** Fünf der sieben Abstürze laufen durch dieselbe Funktion 0x1450B1FF0:

- Sie bekommt ein Objekt. Bei `[Objekt+10h]` steht ein Entity-Zeiger. Sie prüft `byte [Entity+30h] == 3` und liest `[Entity+9Ch]`. Das ist dieselbe Entity-Nummer, die der Move-Guard liest (MOD `gta6_profile.cpp:1215`, `e + 156`).
- Sie ruft zwei Funktionen über die Funktionstabelle des Objekts auf: bei 0x1450B212C über `[Tabelle+378h]` und bei 0x1450B20BD über `[Tabelle+2B8h]`.
- 19:03, 19:12 und 06.12. 14:31: Der Aufruf bei 0x1450B212C landete in 0x14018AB70. Dort steht nur `mov rax,rdx / mov dword ptr [rdx],0 / ret`, und `rdx` war Müll. Das Objekt hatte also nicht mehr die Tabelle, die der Code erwartet.
- 06.12. 01:41: Der Aufruf bei 0x1450B20BD sprang nach 0xEBF470FE3. Dort ist kein Code. Die Tabelle des Objekts war Müll.
- 15:25 und 19:23: Absturz tiefer unter dem ersten Aufruf (0x1450B2001).

Das heißt: Ein Arbeits-Thread des Spiels aktualisiert ein Objekt einer Entity, das in dem Moment schon abgebaut oder ersetzt ist. [Vermutung] Das Objekt ist ein Task der Figur. Ohne Symbole kann ich das nicht beweisen.

**18:56** ist kein Fehler im Spielcode, sondern der Wachhund: +0x2215C35 beendet das Spiel, wenn der Haupt-Thread 30 s steht. Belegt in `p7-f11-absturz.md:12-15` (dort auch die Upstream-Quelle `docs/crash-addresses.md`, Commit 05bd9844). ALT `:2686`: „fatal stop 34 s after switching on while standing still“. Der Trainer schrieb damals noch jedes Bild.

**19:07** hat eine andere Kette (über 0x1408E2499). Diese Stelle habe ich nicht zugeordnet.

**REA:** Ich habe eine Sitzung auf EXE geöffnet. Ghidra wurde in 330 s nicht fertig (120 MB). Kein Ergebnis. Sitzung geschlossen, `D:\VIctory-tools\rea-tmp` ist leer, kein Java-Prozess läuft mehr. Alles oben stammt aus `dumpbin /disasm /range`.

### 1.4 Der Auslöser: gleiche Spielfunktion wie „erstes Flag false“

Am 06.12. zeigt das Trainer-Log den Zusammenhang auf die Sekunde:
- `shvi-20261206-143133.log`: 14:31:27 „noclip: on (frozen, invincible …)“, 14:31:33.521 erste Zeile „noclip: keys …“. Das ist der erste Positions-Aufruf. Absturz 14:31:33.
- `shvi-20261206-014100.log`: 01:40:51 an, 01:41:00.817 erste Bewegung. Absturz 01:41:01.
- Beide Male stand die Figur im Unterschlupf im Obergeschoss (z = 7,0, Kamera 1,0 m entfernt; im Auto sind es 8 bis 14 m). Zu Fuß war seit 03.12. freigegeben (ALT `:1759`) und wurde direkt danach wieder gesperrt (Commit 348c6c5).
- Gegenprobe im selben Log-Ordner: Am 06.12. um 02:51 (45 s) und 11:40 (10 s) war NoClip zu Fuß an, **ohne zu steuern**. Kein Absturz. Einfrieren und Unverwundbarkeit allein stürzen also nicht ab. Der Positions-Aufruf tut es.

Was der Positions-Aufruf im Spiel macht (EXE, dumpbin):

| | `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` (alt) | `SET_ENTITY_COORDS` (neu) |
|---|---|---|
| Handler | 0x143C135B0 | 0x143C13760 |
| Weg | 0x141B74350 → 0x141B74440 | 0x145C30260 → 0x145C30320 |
| Entity-Art 2 (`[Entity+30h]`) | 0x141E18B50 | 0x141E18B50 (Aufruf bei 0x145C3047B) |
| Entity-Art 3 | **0x1459BF440** (Aufruf bei 0x141B745BD) | **0x1459BF440** (Aufruf bei 0x145C309C0) |
| Bit 0x10 im Flag-Wort | nur wenn `p5` wahr (0x141B745A1-AA) | nur wenn das Flag wahr ist (0x145C309A1-A6) |

- 0x1459BF440 wertet Bit 0x10 aus (0x1459BF4E9) und ruft 0x141CAAD40 → 0x141CAAD90 (0x1459BF5A7).
- MOD `samples\trainer\trainer.hpp:655-659`: „With the first flag false the engine ends a ped's tasks on each call (0x145C30320 sets bit 0x10 from it, 0x141CAAD90 tears the tasks down without). Repeated quickly that faulted inside the game's task teardown and the game ended.“
- MOD `docs\TRAINER.md:161`: „… and the game ended in its own update of the same tasks“.
- ALT `:2739` rief `…NO_OFFSET(t, to, 0.0f, false, false, 0.0f)`. `p5` war also false, Bit 0x10 fehlte.

Schluss:
- Der alte NoClip zu Fuß hat bei jedem Schritt denselben Abbau ausgelöst, den modpapi als Absturzursache gefunden hat. Das ist im Code belegt.
- Im Fahrzeug geht derselbe Aufruf in eine andere Funktion (0x141E18B50). Dort gibt es diesen Abbau nicht. Das erklärt „Auto 15 min gut, Figur stürzt ab“. Dass Art 3 die Figur und Art 2 das Fahrzeug ist, schließe ich aus genau diesem Verhalten. [Vermutung, passt zu allen Befunden]
- Dass die abgestürzten Objekte in 0x1450B1FF0 genau diese Tasks sind, ist [Vermutung]. Es passt zu modpapis Satz „in its own update of the same tasks“.

---

## 2. Andere GTA-VI-Trainer: wer kann NoClip zu Fuß belegt?

Die volle Vergleichstabelle steht in analyse-team2 §1. Hier nur, was für „zu Fuß ohne Absturz“ zählt.

| Trainer (Commit) | Wie | Beleg zu Fuß | Urteil |
|---|---|---|---|
| **modpapi scripthook-vi (bfb9a3e)** | Nicht einfrieren. `SET_PED_GRAVITY(false)` + `SET_ENTITY_COLLISION(false,false,false)`. Position nur bei Eingabe über `SET_ENTITY_COORDS(…, true, false, false, false, -1.0f)`. Eigene Sollposition, Höhenversatz wird gemessen, `dt` höchstens 0,1 s. Keine Task-, Ragdoll- oder Animations-Natives. `samples\trainer\trainer.hpp:654-661`, `:2025-2077` | Kommentar `:2025-2031` beschreibt Tests mit einer Figur („a ped stayed at 6.89 m for 5 s“). `docs\TRAINER.md:161`: 15 NoClip-Sitzungen, 90 Teleports, 18 Sprünge ohne Fehler. `:203`: „experimentell“, getestet bei 17 bis 28 fps. `:215`: ein Absturz ohne Ursache 60 ms nach „no-clip on“, nicht wiederholbar | **einzige belegte Quelle** |
| Chiev VI (47e2f89) | Doku wie modpapi (`docs\TRAINER.md:160-161`). Code friert aber ein und setzt mit Flag false (`samples\trainer\trainer.hpp:7147-7174`) | widerspricht sich | keine Quelle |
| Nitrous gta6-larp-trainer (5a49071) | Code wie modpapi (`vendor\shvi\samples\trainer\trainer.hpp:2163-2213`) | **gesperrt** (`:2214-2217`). Grund `README.md:166-170`: zwei direkte Teleports, danach Zugriffsverletzung. NoClip selbst wurde dort nicht als Auslöser gezeigt | Gegenbeleg, bleibt als Risiko |
| Kerosene (2e42fa0), LeonidaTools, MenyooVI | Einfrieren + Kollision aus + unverwundbar, jedes Bild `SET_ENTITY_COORDS` mit Flag **false** und `SET_ENTITY_HEADING` (`src\noclip.cpp:160-166`, `src\game.cpp:57`). `noclip.cpp:163`: „_NO_OFFSET didn't move you“ | „Tested in game under larp“ (`CHANGELOG.md:380`, `research\larp\NOTES.md:52, 101`), aber unter ViceHook, nicht unter unserem Kern. Ob zu Fuß oder im Auto, steht nicht da | nicht übertragbar. Flag false ist bei uns der belegte Absturzweg |
| El1xr (b08c3ff) | kein NoClip. Nur der Halte-Teleport `jump.rs` mit `…NO_OFFSET` | bei uns zu Fuß abgestürzt (§1.4) | keine Quelle |
| ShadesMenu, ViceMenu, Americas-PC-Menu, enVI | siehe analyse-team2 §1 | unbelegt | keine Quelle |

Issues und Changelogs:
- `gh issue list --search "noclip OR no-clip OR SET_ENTITY_COORDS"` in modpapi/scripthook-vi, Lechefdev/chiev-vi, Nitrous-0xide/gta6-larp-trainer, ACDevkit/Kerosene: kein Treffer.
- Websuche: nur GTA-V-Mods. Das deckt sich mit katalog-scout-b.md:25.
- Die Kopie von modpapi ist flach (ein Commit). Ein eigener Fix-Commit lässt sich deshalb nicht nennen. Der Stand ist bfb9a3e, die Befunde tragen das Datum 06.12.

---

## 3. Deckt der Move-Guard den Absturz zu Fuß ab?

Es sind zwei verschiedene Mechanismen. Der Guard deckt nur einen.

| Mechanismus | Unsere Abstürze | Was schützt | Beleg bei uns |
|---|---|---|---|
| **(a) Hänger:** Der Aufruf wartet ohne Zeitgrenze auf einen Update-Job der Entity (0x14542C600). Der Wachhund beendet das Spiel 30 s später. MOD `gta6_profile.cpp:1166-1172` | 18:56 (Wachhund, 34 s nach dem Einschalten). [Vermutung] Die 34 s passen zu MOD `trainer.hpp:2028-2029` („hung after 3 s of moving a frozen ped“) plus 30 s | **Kern:** Move-Guard schiebt `SET_ENTITY_COORDS` auf (`:1285-1314`, eingebaut nur für diesen Hash `:1976`). Dazu begrenzt der Job-Wait-Haken jede Wartezeit auf einem Plugin-Tick auf 20 ms (`:1195-1207`) | `D:\VIctory-scripthook\shvi\shvi.log` von heute: Zeile 6 „entity update job wait bounded on plugin ticks: yes“, Zeile 646 „put off“, zwei Flüge im Auto mit 11 und 9 Aufschüben, alle nachgeholt, kein Hänger |
| **(b) Abbau der Tasks:** Positions-Aufruf ohne Bit 0x10 (§1.4) | 15:25, 19:03, 19:12, 06.12. 01:41, 06.12. 14:31 | **Nicht der Guard.** Er prüft keine Flags. Es schützt der Trainer: NEU `move_core.cpp:99` ruft nur `SET_ENTITY_COORDS` mit erstem Flag true. Kein `_NO_OFFSET` im ganzen Trainer (review-absturz.md, „Was sauber ist“) | zu Fuß noch nicht getestet |
| offen | 19:07 (andere Kette), 19:23 (nicht zugeordnet) | unbekannt | – |

Antwort:
- **Laut Quelle ja, in Kevins Spiel noch nicht.** Kern und Trainer zusammen nehmen beide belegten Mechanismen weg. modpapi hat das mit einer Figur getestet.
- **Nachgewiesen ist es bei uns nur im Fahrzeug** (heute, zwei Flüge von 15 s und 9 s). Zu Fuß lief der neue Trainer noch nie (`noclip ON target=ped`: 0 Treffer).
- Restrisiko: 19:07, der eine unerklärte Absturz bei modpapi (`TRAINER.md:215`) und die Sperre bei Nitrous.

Eine Abweichung von der Quelle gibt es im neuen Trainer: Beim Einschalten ruft er zusätzlich `SET_ENTITY_VELOCITY(0)` (`f_noclip.cpp:569`) und `SET_ENTITY_INVINCIBLE(true)` (`:580`). modpapi tut das nicht.
- `SET_ENTITY_INVINCIBLE` auf der Figur lief im alten Trainer am 06.12. zweimal ohne Absturz (02:51 und 11:40, §1.4).
- `SET_ENTITY_VELOCITY` auf der Figur ist nur über Kerosene belegt (`src\noclip.cpp:69`, unter ViceHook). Unter unserem Kern zu Fuß ist das offen. Der Test in §5 Schritt A zeigt es, weil dort noch nichts bewegt wird.

---

## 4. Bauplan NoClip zu Fuß

Es muss nichts Neues gebaut werden. Der belegte Weg ist schon da. Diese Punkte dürfen sich nicht ändern:

| # | Regel | Quelle | Stand in NEU |
|---|---|---|---|
| 1 | Position nur über `SET_ENTITY_COORDS`, erstes Flag true | MOD `trainer.hpp:654-661`, `TRAINER.md:161`; §1.4 | `move_core.cpp:99` |
| 2 | Nie `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` oder `SET_ENTITY_COORDS_NO_OFFSET` auf der Figur | §1.4 (gleiche Funktion, Bit 0x10 nur mit `p5`) | nicht vorhanden |
| 3 | Nicht einfrieren. Halten über `SET_PED_GRAVITY(false)` + `SET_ENTITY_COLLISION(false,false,false)` | MOD `trainer.hpp:2025-2031`, `:2037-2041` | `f_noclip.cpp:222-224` |
| 4 | Nur bei Eingabe schreiben. Sollposition selbst führen, Höhenversatz messen (Figur etwa 1 m) | MOD `:2050-2065` | `f_noclip.cpp` Schritt 4 und 8 |
| 5 | Kern ABI 1.10 mit Guard. Die Log-Zeile „job wait bounded … yes“ muss da sein | MOD `gta6_profile.cpp:1976`, `:2570-2574` | `plugin_main.cpp:40`, shvi.log Zeile 6 |
| 6 | `dt` höchstens 0,1 s, Schritt höchstens `noclip.maxstep` | MOD `:2067`; bauplan §5.2 | vorhanden |
| 7 | Keine Task-, Ragdoll- oder Animations-Natives | MOD nutzt keine; ohne Beleg nichts dazu | vorhanden |
| 8 | Freigabe über `settings.noclipfoot` (Standard 0) | entscheidungen.md K2 | `f_noclip.cpp:175, 290` |

---

## 5. Kleinster sicherer Testschritt für Kevin

Ohne neuen Build. Rückweg jederzeit: `settings.noclipfoot 0`.

**Vorher (einmal):**
1. In `D:\VIctory-scripthook\shvi\ultimate_settings.txt`: `settings.noclipfoot 1` und `tp.noclipspeed 2`.
2. Nach dem Start in `shvi.log` prüfen:
   - `ScriptHook VI core, ABI 1.10`
   - `entity update job wait bounded on plugin ticks: yes`
   - `ut: noclip init … foot=1 allowed=1`
   Fehlt eine Zeile: nicht testen.
3. Draußen auf freier Fläche stehen, nicht im Unterschlupf. Alle alten Abstürze waren dort. [Vermutung] Der Ort war nicht die Ursache, aber so bleibt eine Unbekannte weg.
4. Nichts anderes anschalten: keine freie Kamera, kein Spawn, kein Teleport.

**Schritte, jeder ist ein Ja/Nein:**

| Schritt | Was Kevin tut | Ja, wenn im Log steht |
|---|---|---|
| A | NoClip an, 60 s nichts drücken, NoClip aus | `ut: noclip ON target=ped`, dann jede Sekunde `ut: noclip on=1 target=ped … moves=0`, am Ende `noclip OFF … target=ped` und `noclip landed`. Spiel läuft weiter. (Alter Trainer: Wachhund nach 34 s) |
| B | NoClip an, 10 s geradeaus mit 2 m/s, aus | `moves` steigt, `lift_cm` bleibt nach der ersten Bewegung stabil bei etwa 100, `resync=0`, `lift_clamped=0`. (Alter Trainer: Absturz beim ersten Schritt) |
| C | 3 s hoch, 3 s seitlich, 3 s runter, 60 s stehen, 5 s vor, aus | wie B. Das ist der Ablauf aus `D:\VIctory-analysis\trainer-test\noclip-fuss.txt` |
| D | Stufe 5, dann 10 m/s, je 30 s | wie B, `capped=0` |
| E | drei Sitzungen von je 1 min, auch Stufe 25 | bauplan §8-4 bestanden |

**In jedem Schritt zusätzlich prüfen:**
- `gta6: SET_ENTITY_COORDS put off …` und „has been made“ dürfen vorkommen. Im Auto waren es heute etwa 5 % der Schritte.
- Kein `move LOST`, kein `faulted: exception 0xE0534856`.

**Bei einem Absturz:**
- Sofort `settings.noclipfoot 0`.
- In `%LOCALAPPDATA%\larp\data\7952987A\crashes.log` die Adresse lesen und mit §1.2 vergleichen:
  - +0x2215C35 = Hänger (Mechanismus a). Dann greift der Guard für einen Aufruf nicht.
  - +0x18AB73 oder Kette über 50B2006 / 50B20BF / 50B212E = Mechanismus b. Dann baut noch etwas anderes die Tasks ab.
- Stürzt schon Schritt A ab (ohne Bewegung), sind die Einschalt-Aufrufe verdächtig (§3, `SET_ENTITY_VELOCITY` und `SET_ENTITY_INVINCIBLE`). Dann entscheidet Kevin, ob der erste Fuß-Test genau wie modpapi nur mit Schwerkraft und Kollision läuft.

**Hinweis zur Reihenfolge:** bauplan §8-3 verlangt vor dem Fuß-Test fünf Flüge im Fahrzeug von je 1 min, auch mit höchster Stufe. Heute waren es zwei kurze Flüge mit Stufe 10. Ob das reicht, entscheidet Kevin (entscheidungen.md K2).

---

## 6. Nächste Schritte

| # | Punkt | Stand | Beleg | Nächster Schritt: wer, Reihenfolge |
|---|---|---|---|---|
| 1 | Fahrzeug-Test nach bauplan §8-3 fertig machen | 2 von 5 Flügen, nur Stufe 10 | shvi.log 12:43, 12:46 | Kevin, 1. |
| 2 | Fuß-Test Schritt A bis E | offen | §5 | Kevin, 2. Hauptagent liest danach das Log |
| 3 | 18:56 als Hänger beweisen (Skript-Thread im Job-Warten) | [Vermutung] aus Zeit und Wachhund | Speicherabbild `c383632b…dmp` | nur falls Schritt A abstürzt: Agent öffnet das Abbild |
| 4 | 19:07 und 19:23 zuordnen | offen | §1.2 | nur falls der Fuß-Test an diesen Stellen abstürzt |
| 5 | analyse-team1 §3 („(b) für NoClip nicht direkt belegt“) | überholt durch §1.4 | dumpbin-Adressen | Hauptagent, beim nächsten Aufräumen |
