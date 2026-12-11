# review-absturz (Absturz-Prüfer C) – Bewegung: move_core, NoClip, Teleport

Stand 08.12.2026. Nur gelesen, kein Code geändert, nichts gebaut oder gestartet.

Kürzel:
- NEU = `D:\fdg\ultimate-trainer\src`
- MOD = `D:\VIctory-build\shvi-core-bfb9a3e\src`
- CH = `D:\VIctory-untrusted\samples-20261208\Lechefdev__chiev-vi`
- NIT = `D:\VIctory-untrusted\samples-20261208\Nitrous-0xide__gta6-larp-trainer`
- ALT = `D:\VIctory-work\r17-mod\src\scripthook-vi\samples\trainer\trainer.hpp` (Stand 06.12.)

## Ergebnis in Kürze

- **Kritische Funde: keine.**
- **Mittel: 5 Funde** (M1–M5). Keiner davon liegt auf dem Weg „NoClip im Fahrzeug, normale Tempostufe, sonst nichts an“.
- **Klein: 8 Funde** (S1–S8).
- **NoClip im Fahrzeug kann für den ersten Test freigegeben werden**, mit den vier Bedingungen unter „Freigabe“.
- NoClip zu Fuß bleibt gesperrt (K2). M1 sollte vorher behoben sein.

Was sauber ist:
- Es gibt genau einen `SET_ENTITY_COORDS`-Aufruf im ganzen Trainer: `move_core.cpp:71`, erstes Flag `true`. Das entspricht MOD `trainer.hpp:660`.
- Kein `_NO_OFFSET`-Native, kein Rohaufruf eines bewegenden Natives. `shvi::invoke` gibt es nur für `GET_ENTITY_MODEL` (`f_spawn.cpp:80`) und `SET_AMMO_IN_CLIP` (`f_weapons.cpp:324`).
- NoClip friert nicht ein und fordert keine Kollision an. Es schreibt nur bei Eingabe (`f_noclip.cpp:472`, `:480`).
- `dt` ist auf 0,1 s gedeckelt (`f_noclip.cpp:486`), der Sprungdeckel greift danach (`:491-499`).
- NaN und Inf werden vor dem Native abgefangen (`move_core.cpp:56`, `f_noclip.cpp:391`, `:478`, `:489`).

## Freigabe für den ersten Fahrzeug-Test

1. **Guard-Zeile prüfen.** Nach dem ersten Start mit dem neuen Kern muss in `shvi.log` stehen: `gta6: entity update job wait bounded on plugin ticks: yes`. Fehlt sie oder steht dort `NO (hook failed)`: nicht testen (siehe M3).
2. **Nichts anderes anschalten.** Keine freie Kamera, kein Fahrzeug-Spawn, kein Teleport während NoClip an ist (siehe M2, M4).
3. **Tempo.** Erst Stufe 10, dann 25, dann 50/100 mit Boost. `noclip.maxstep` bleibt 2,0.
4. **Log lesen.** In der Zeile `ut: noclip on=1 …` muss `lift_cm` nach der ersten Bewegung stabil bleiben (Fahrzeug etwa 55, Ped etwa 100). Springt `lift_cm` auf über 200 oder ins Negative: sofort NoClip aus, das ist M1.

Restrisiko, das kein Code-Fund ist:
- MOD `docs/TRAINER.md:215`: zwei Abstürze ohne Ursache, einer 60 ms nach „no-clip on“.
- NIT `README.md:166-173`: NIT sperrt NoClip trotz Flag true und Guard.
- Deshalb bleibt NoClip „experimentell“ (bauplan §5.2 „Risiko offen“).

---

## Mittel

### M1 – `lift` kann weglaufen, dann schießt die Entity pro Tick weiter als der Sprungdeckel

**Stelle:** `f_noclip.cpp:415-431` (Schritt 4), `:503` (`want.z - lift`).

**Mechanik:**
- `lift` wird nur im Zweig `closeBy && !stayed` geändert (`:425`). Im anderen Zweig (`:427`) bleibt es stehen.
- `stayed` (`:423`) erkennt eine ausgelassene Bewegung nur, wenn der letzte Schritt größer als 5 cm war und die Entity sich weniger als 2 cm bewegt hat.
- Fall A, kleine Schritte: Stufe 2 m/s bei mehr als 40 fps, oder ein nur leicht ausgelenkter Stick. Dann ist `lastStep` höchstens 0,05 m und `stayed` ist immer falsch. Eine ausgelassene Bewegung wird als `lift` gebucht, wie im Original MOD `:2060-2061`.
- Fall B: Die Entity driftet während des Aufschubs mehr als 2 cm pro Tick.
- In beiden Fällen läuft `want` jeden Tick weiter. Bei N ausgelassenen Ticks in Folge mit Höhenanteil s summiert sich der Fehler auf s·N·(N+1)/2. Beispiel: s = 0,05 m, N = 9 ergibt 2,25 m.
- Bleibt der Fehler unter 2 m, heilt er sich beim nächsten gelungenen Schritt selbst (ein Ruck von höchstens 2 m).
- Ab 2 m heilt er nicht mehr: Jeder weitere Schritt landet um `|lift|` daneben, also `|dz| >= 2`, also Zweig `:427` (`want = at`), `lift` bleibt falsch. Solange gesteuert wird, springt die Entity jeden Tick um den Fehlbetrag nach oben (beim Steigen) oder nach unten (beim Sinken).
- Der Sprungdeckel begrenzt nur `d` (`:491-494`), nicht `lift`. K4 ist in diesem Fall umgangen.

**Beleg:**
- MOD `trainer.hpp:2057-2065` hat dieselbe Buchung ohne Grenze für `lift`.
- MOD `gta6_profile.cpp:1248-1250`: Aufschub dauert „a few frames“. Neun Ticks in Folge sind also selten, aber nicht ausgeschlossen.
- Große Sprünge pro Tick sind Kevins Absturzmuster „hohes Tempo“ (kevin-wuensche.md:11, analyse-team1 §3 Punkt 4).

**Wahrscheinlichkeit:** gering im Fahrzeug bei Stufe 10 und mehr (Schritt über 5 cm, `stayed` greift). Höher bei Stufe 2 und beim feinen Steuern.

**Fix-Vorschlag [Vermutung, in keinem Repo so vorhanden; aus belegten Teilen]:**
- `lift` nach jeder Änderung auf −2 … +2 m begrenzen. Das ist dieselbe 2-m-Grenze wie MOD `:2060`.
- Im Zweig `:427` zusätzlich `lift = 0` setzen, wenn `|dz| >= 2`. Dann wird `lift` beim nächsten Schritt neu gemessen, wie beim Einschalten (`:393`).
- Zähler `lift_reset` als Beweis.

### M2 – NoClip, Teleport-Schritte und Launch können eine eingefrorene Entity bewegen

**Stellen:**
- `f_misc.cpp:186-187`: freie Kamera friert `c.Target()` ein.
- `f_spawn.cpp:320-321`: Fahrzeug-Spawn friert das alte Auto ein, bis das neue da ist (bis zu 90 s, `f_spawn.cpp:289`).
- `f_noclip.cpp:239-244` (`Refusal`): prüft weder freie Kamera noch Spawn-Halt.
- `f_teleport.cpp:112-129` (`Direct`) und `f_player.cpp:103-121` (`LaunchTick`): prüfen es auch nicht.

**Ablauf:** freie Kamera an, dann 4× Steuerkreuz unten. Oder: im Auto ein Fahrzeug spawnen und während der Wartezeit NoClip anschalten. Dann schreibt NoClip jeden Tick `SET_ENTITY_COORDS` auf eine eingefrorene Entity.

**Beleg:**
- MOD `trainer.hpp:2028-2033`: „It also hung without the lift, after 3 s of moving a frozen ped.“
- bauplan §5.2 „Ausdrücklich NICHT: FREEZE_ENTITY_POSITION …“.
- ALT `:2694` und `:2739`: Der alte Trainer hat genau so gearbeitet (eingefroren + jeden Tick setzen).
- Ob der Move-Guard diesen Hänger mit abdeckt, steht in keiner Quelle. Das ist offen.

**Fix-Vorschlag (belegt durch vorhandenes Muster):**
- Die Gegenrichtung gibt es schon: `f_misc.cpp:157-161` verweigert die freie Kamera, wenn NoClip an ist.
- Dasselbe in `Refusal`: NoClip verweigern, wenn `FindFeature("misc.freecam")->on`. Die Abfrage über die Feature-ID ist das Muster aus `f_noclip.cpp:186-189`.
- Für den Spawn-Halt braucht Paket D eine kleine Abfrage (z. B. `SpawnHolding()`), die `Refusal`, `Direct` und `StartLaunch` lesen.

### M3 – NoClip-Freigabe prüft nur die ABI-Nummer, nicht ob der Guard wirklich sitzt

**Stelle:** `plugin_main.cpp:40` (`noclipAllowed = abi_minor >= 10`), genutzt in `f_noclip.cpp:240`.

**Beleg:**
- MOD `gta6_profile.cpp:2570-2574`: Der Job-Wait-Haken wird nur bei Build 1794606036 gesetzt und kann scheitern („NO (hook failed)“).
- MOD `gta6_profile.cpp:1976`: Der Guard wird nur eingebaut, wenn `g_jobWaitOriginal` und `entityResolve_` gesetzt sind.
- ABI 1.10 sagt darüber nichts.
- Entlastung: Kevins Spiel hat genau diesen Build (`D:\VIctory-scripthook\shvi\shvi.log:89` „build key (PE timestamp) 1794606036“). Im Normalfall sitzt der Guard also.

**Fix-Vorschlag (belegt, ohne Code):**
- Vor dem Test die Log-Zeile aus „Freigabe“ Punkt 1 prüfen.
- Den Schalter `shvi\move_putoff_test.txt` einmal mit N = 20 nutzen (CH `docs/TRAINER.md:160`: 20 Teleports alle aufgeschoben und alle nachgeholt). Dann müssen in `ut: move …` die Zähler `deferred` und `arrived` steigen und `lost` bei 0 bleiben.
- Eine Abfrage aus dem Trainer heraus gibt die ABI nicht her. [Vermutung] Das Lesen von `shvi.log` im Trainer wäre eine eigene Lösung, die nicht nötig ist.

### M4 – Zweiter Teleport oder NoClip während eines laufenden Engine-Teleports

**Stellen:**
- `f_teleport.cpp:66-73`: Die Sperre ist nur 500 ms lang.
- `f_teleport.cpp:88-109`: `Streamed` prüft nicht, ob noch ein Engine-Teleport läuft.
- `f_teleport.cpp:112-129`: `Direct` auch nicht.
- `f_noclip.cpp:239-244`: NoClip lässt sich während eines laufenden Engine-Teleports einschalten. Umgekehrt ist es gesperrt (`f_teleport.cpp:92-96`).

**Folge:**
- Ein Engine-Teleport dauert Sekunden (Abblenden, Laden). Nach 500 ms ist ein zweiter `START_PLAYER_TELEPORT` möglich, oder ein `MoveTo` mitten hinein.
- Wird NoClip währenddessen eingeschaltet, ist die Kollision aus, während das Spiel den Spieler auf den Boden setzen will.
- Was das Spiel dann tut, steht in keiner Quelle. [Vermutung] Risiko: unter der Karte landen.

**Beleg für den Fix:**
- CH `samples/trainer/trainer.hpp:4543-4556` (`StepEngineTeleport`): fragt `IS_PLAYER_TELEPORT_ACTIVE` alle 250 ms ab und bricht nach 20 s mit `STOP_PLAYER_TELEPORT` ab.
- Beide Natives stehen in MOD `sdk/include/shvi/natives_full.hpp:21591` und `:21828` („corroborated“).
- NIT `trainer.hpp:672-677` hat nur die 500 ms. Die sind richtig umgesetzt, decken diesen Fall aber nicht ab.

**Fix-Vorschlag (belegt):**
- Solange `IS_PLAYER_TELEPORT_ACTIVE()` wahr ist: `Streamed`, `Direct` und das Einschalten von NoClip verweigern. Zähler `refused_active`.
- Nach 20 s `STOP_PLAYER_TELEPORT`, wie CH.

### M5 – „Direkt“ über weite Strecken ist als bestätigt markiert, ist aber das alte Absturzmuster

**Stelle:** `f_teleport.cpp:132-135` (`Far` mit `tp.method = 1`), Status `B` für alle Teleport-Einträge (`:164`).

**Beleg:**
- NIT `README.md:166-170`: zwei direkte `SET_ENTITY_COORDS` in der freien Welt, danach Zugriffsverletzung. Deshalb gehen dort alle Teleports über die Engine.
- ALT `:2768`: „SET_ENTITY_COORDS over a long distance faulted or froze the game (20:08, 20:30, 20:38)“. Das war mit Flag false und ohne Guard.
- Dagegen CH `docs/TRAINER.md:161`: 90 Teleports mit Flag true ohne Fehler.
- Die Lage ist also widersprüchlich belegt.

**Fix-Vorschlag (belegt, klein):**
- Standard bleibt Engine. Das ist schon so.
- Die Wahl „Direkt“ als `E` (experimentell) kennzeichnen statt `B`.
- Abwägung für Kevin: „Direkt“ blendet nicht ab und ist schneller, hat aber den Gegenbeleg von NIT.

---

## Klein

### S1 – Kamera-Einheit: Annahme „Grad“ ist für diesen Build wahrscheinlich falsch

**Stelle:** `f_noclip.cpp:172` (unbekannt = Grad), `:155-171` (Messung).

**Beleg:**
- ALT `:2716-2717`: „radians in this build (shvi.log 15:25: cam rot z 2.69 while the heading from positions was 2.93)“. Das ist eine Messung aus Kevins eigenem Spiel.
- MOD `trainer.hpp:2071` rechnet mit Grad und markiert das als `.guess` (`:2077`).

**Schlimmster Fall:**
- Kein Absturz. `DirFrom` liefert immer einen Vektor der Länge 1, die Schrittlänge hängt nicht von der Einheit ab, der Deckel bleibt wirksam.
- Bis 12 Stimmen gesammelt sind, fliegt man fast genau nach Norden, egal wohin die Kamera schaut (Bogenmaß als Grad gelesen ergibt höchstens 0,055 rad).
- In der Ich-Perspektive, oder wenn die Kamera nicht auf den Spieler zeigt, kommt keine Stimme zustande. Dann bleibt es bei „deg?“ und beim Flug nach Norden.

**Fix-Vorschlag (belegt):**
- Richtung zuerst einheitenfrei aus dem Vektor Kamera → Spieler nehmen, wie ALT `:2712-2716` und ViceMenu `menu.cpp:270-276` (analyse-team2 §4).
- Die Messung nur als Rückfall für die Nahkamera behalten.
- Oder kleiner: die unbekannte Einheit als Bogenmaß annehmen. Beleg dafür ist nur ALT.

### S2 – Trainer-Fiber stirbt: Schwerkraft und Kollision bleiben aus

**Stelle:** `tick.cpp:224-256` (eine Schleife, kein eigener Schutz), `f_noclip.cpp:177-181`.

**Beleg:** MOD `src/core/fiber_scheduler.cpp:79-81`: „script crashed with SEH exception …; it will not be resumed“. Danach ruft niemand mehr `Release`.

**Folge:** Die gehaltene Entity bleibt bis zum Neustart ohne Schwerkraft und ohne Kollision.

**Fix-Vorschlag:** Kerosene stellt den Zustand nach einem Neustart über eine Datei wieder her (KE `noclip.cpp:252-268`, analyse-team2 §1). Nur als Idee, für den ersten Test nicht nötig.

### S3 – Andere Natives sind nicht vom Guard gedeckt und werden bei offenem Job nicht nachgeholt

**Stellen:**
- `f_noclip.cpp:178-180` (`SET_*_GRAVITY`, `SET_ENTITY_COLLISION`)
- `f_noclip.cpp:198`, `:402` (`SET_ENTITY_VELOCITY`)
- `f_teleport.cpp:101` (`START_PLAYER_TELEPORT`), `:121` (`SET_ENTITY_HEADING`)
- `f_vehicle.cpp:145`, `:321` und `f_spawn.cpp:265` (`SET_VEHICLE_FORWARD_SPEED`)
- `f_vehicle.cpp:363` (`SET_ENTITY_VELOCITY` jeden Tick, Burnout)

**Beleg:**
- MOD `gta6_profile.cpp:1195-1207`: Der Job-Wait-Haken gilt für jedes Native auf einem Plugin-Tick. Er wartet höchstens 20 ms und verlässt das Native dann mit Ausnahme 0xE0534856. Es gibt also keinen Endlos-Hänger.
- MOD `src/core/invoker.cpp:95-103`: Der Aufruf gilt dann als fehlgeschlagen, das Ergebnis ist 0, eine Log-Zeile „invoker: native … faulted“ wird geschrieben.
- Nachgeholt wird nur `SET_ENTITY_COORDS` (`gta6_profile.cpp:1976`).
- Im Spiel gelaufen: Boost (CH `docs/TRAINER.md:179`, und Kevin hatte nie Abstürze, entscheidungen.md K6), Burnout mit `SET_ENTITY_VELOCITY` jeden Tick über 9 s (CH `:164`), Engine-Teleport (MOD `trainer.hpp:2023` „.checked“).

**Urteil:**
- Laut den Quellen unkritisch für Abstürze.
- Folge im seltenen Fall: Ein einzelner Aufruf geht verloren. Beim Ausschalten könnte Schwerkraft oder Kollision aus bleiben.
- Ob diese Natives überhaupt in den Job-Warteweg laufen, steht in keiner Quelle. [Vermutung]

**Beweis im Test:** `shvi.log` nach „faulted: exception 0xE0534856“ durchsuchen. Kein Treffer = kein Problem.

**Zum Boost:** Er wird bei aktivem NoClip nicht ausgelöst (`input.cpp:810`).

### S4 – Landeschutz: zweites Ausschalten überschreibt den ersten Schutz

**Stelle:** `f_noclip.cpp:203-207` (`g_land = Landing{}`), `:231-233`.

**Folgen:**
- Wird innerhalb der 8 s ein zweites Mal mit einer anderen Entity ausgeschaltet, bleibt die erste unverwundbar. Das geht nur mit NoClip zu Fuß.
- Dasselbe gilt für den Ped, wenn in den 8 s die Figur wechselt (`Same(g_land.ped, c.ped)` ist dann falsch).
- Nach dem Tod wird `SET_ENTITY_INVINCIBLE(true)` auf den toten Ped gesetzt (`:200` über Grund „Spieler tot“, `:369`).
- Kein Absturzmuster in den Quellen.

**Fix-Vorschlag [Vermutung]:** Vor dem Überschreiben den alten Schutz beenden (ein Aufruf der vorhandenen Logik aus `LandingTick`). Bei Grund „Spieler tot“ keinen Landeschutz setzen.

### S5 – `noclip.maxstep = nan` in der Einstellungsdatei schaltet den Deckel ab

**Stelle:** `f_noclip.cpp:96` (`Clamp` gibt NaN unverändert zurück), `:129`, `:491`. `settings.cpp:168-174` (`strtof` nimmt „nan“ an).

**Folge:**
- `len > NaN` ist immer falsch, der Deckel ist aus.
- Mit eigenen Werten in `noclip.speeds` (bis 500 m/s, `:113`) und Boost 10 wären 500 m pro Tick möglich.
- Tritt nur bei Handeingabe von „nan“ auf.

**Fix-Vorschlag (belegt durch eigenes Muster):** dieselbe `std::isfinite`-Prüfung wie `f_noclip.cpp:113`, sonst Standardwert.

### S6 – „Im Fahrzeug“ gilt schon beim Einsteigen

**Stelle:** `tick.cpp:86-87` (`GET_VEHICLE_PED_IS_USING`), genutzt von `Refusal` in `f_noclip.cpp:242`.

**Folge:** [Vermutung, GTA-V-Bedeutung] Das Native liefert das Fahrzeug schon, während der Ped noch einsteigt. Dann greift NoClip das Auto, obwohl der Spieler draußen steht.

**Beleg:** MOD macht es genauso (`trainer.hpp:313-315`), dort ohne bekannten Fehler.

**Fix-Vorschlag, falls es im Test auffällt:** zusätzlich `IS_PED_SITTING_IN_ANY_VEHICLE` prüfen (MOD `natives_full.hpp:15940`, „corroborated“).

### S7 – Fehlgeschlagenes `GET_ENTITY_COORDS` liefert (0,0,0) und gilt als gültige Position

**Stelle:** `f_noclip.cpp:390-391`, `:432-438` (Resync auf `at`), `move_core.cpp:62`, `:93`.

**Beleg:** MOD `src/core/invoker.cpp:95-103`: Ein fehlgeschlagenes Native gibt Nullen zurück.

**Folge:** [Vermutung] Wenn der Getter einmal fehlschlägt, setzt NoClip `want` auf den Kartenursprung. Der nächste Schritt wäre ein Sprung dorthin. Kein Beleg, dass der Getter je fehlschlägt.

**Fix-Vorschlag [Vermutung]:** exakt (0,0,0) wie „nicht endlich“ behandeln (Tick auslassen).

### S8 – Fremde Schalter während NoClip

**Stelle:** `f_vehicle.cpp:371`, `:375` (`veh.nogravity`); `f_noclip.cpp:197`.

**Folgen:**
- Wird „Keine Schwerkraft (Fahrzeug)“ während NoClip ausgeschaltet, kommt die Schwerkraft zurück, die Kollision bleibt aus: Das Auto fällt durch die Welt, bis NoClip aus ist. NoClip selbst bleibt stabil (Resync, `:432-438`).
- Beim Ausschalten von NoClip wird die Schwerkraft eingeschaltet, auch wenn `veh.nogravity` an ist. Dessen Intervall setzt sie danach wieder.
- Kein Absturzmuster.

**Fix-Vorschlag:** `veh.nogravity` bei aktivem NoClip nicht schreiben. Das Muster gibt es schon in `f_vehicle.cpp:363` (`!NoclipActive()`).

---

## Antworten auf die sieben Fragen

### 1. Flag, Schrittweite, NaN, ungültige Entity, verstellter Zustand

- **Erstes Flag false:** nein. Einziger Aufruf ist `move_core.cpp:71` mit `true`. Alle Aufrufer gehen über `MoveTo`: `f_noclip.cpp:503`, `f_teleport.cpp:120`, `f_player.cpp:115`, `f_spawn.cpp:626`.
- **Mehr als `noclip.maxstep` pro Tick durch NoClip:**
  - Im Normalfall nein (`f_noclip.cpp:491-499`).
  - Ausnahme M1 (`lift` läuft weg).
  - Ausnahme S5 (NaN in der Einstellung).
  - Beim ersten Schritt kommt einmalig die Höhe `lift` dazu (rund 0,55 m beim Fahrzeug, rund 1 m beim Ped), wie bei MOD.
  - Holt der Kern am Tick-Anfang einen aufgeschobenen Schritt nach und folgt im selben Tick der neue Schritt, sind es zwei Aufrufe mit je höchstens `maxstep`.
- **Andere Aufrufer:**
  - Teleport-Schritte bis 50 m und Ziel-Teleports sind absichtlich größer. Sie sind einzeln und durch die 500-ms-Sperre begrenzt.
  - Launch macht höchstens 12 m/s × 0,1 s = 1,2 m pro Tick (`f_player.cpp:111-113`).
- **NaN/Inf:** abgefangen (siehe oben). Rest: S5, S7.
- **Ungültige Entity:**
  - Das Ziel kommt immer aus dem Kontext desselben Ticks (`tick.cpp:75-89`). Dazwischen liegt kein `script_wait`.
  - Gemerkte Referenzen werden vor Gebrauch mit `DOES_ENTITY_EXIST` geprüft (`f_noclip.cpp:194`, `:225`, `:371`; `f_spawn.cpp:625`).
  - Tod: `f_noclip.cpp:369` schaltet ab.
  - Ladebild: `f_noclip.cpp:355` macht nichts ohne Ped. Danach „Ziel weg“ (`:371`) oder Resync.
  - Aussteigen: bei gesperrtem Fuß-NoClip „zu Fuss gesperrt“, das Auto wird freigegeben (`:368`, `:384-385`).
  - Fahrzeug zerstört, aber noch vorhanden: NoClip läuft weiter. Dazu gibt es keinen Beleg in beide Richtungen.
- **Dauerhaft verstellt:** nur in den Fällen S2 (Fiber tot), S3 (verlorener Aufruf), S4 (Landeschutz) und S8.

### 2. Greift der Move-Guard für jeden Bewegungsweg?

- Für jede Positionsänderung ja: Alle gehen über `SET_ENTITY_COORDS`.
- Der Guard gilt nur auf Plugin-Ticks (`gta6_profile.cpp:1286`). Unser Fiber läuft dort (siehe Frage 3).
- Weitere bewegende Natives werden aufgerufen. Liste und Urteil stehen in S3: laut Quellen unkritisch, der Job-Wait-Haken begrenzt die Wartezeit für alle.
- Offen bleibt M3: ob der Guard wirklich eingebaut ist.

### 3. Fiber oder Tastatur-Thread?

- Alles läuft auf dem Script-Fiber: `plugin_main.cpp:50` (`script_register`), Schleife `tick.cpp:224-256`.
- Der Tastatur-Rückruf (`plugin_main.cpp:22`, `input.cpp:352-357`) schreibt nur in Atomics und in eine Warteschlange mit Mutex. Er ruft keine Natives und kein `ActivateFeature`.
- Menü und Testbefehle lösen Features im Fiber aus (`MenuTick`, `testcmd::Step`).
- Fiber-Ticks laufen innerhalb von `g_vi.tick()`. Dort ist `t_tickThread` gesetzt, und `MakePendingMoves()` läuft direkt davor (`gta6_profile.cpp:1146-1149`, `:1791-1792`).
- `script_wait`: Es gibt genau ein `shvi::wait(0)` am Schleifenende (`tick.cpp:255`). Kein Modul wartet mitten im Tick. Der Kontext ist deshalb innerhalb eines Ticks nie veraltet.
- Lange Pausen zwischen Ticks (Ladebild, Hänger) fängt der `dt`-Deckel ab. Die Erkennung in Schritt 4 setzt dann auf die echte Position zurück.

### 4. Aufschub-Erkennung ([eigene Lösung] 2/3)

- Im Normalfall logisch richtig.
- Ausgelassen und stehen geblieben: `want = at`. Der Schritt verfällt und wird nicht nachgeholt. Das ist sicher, kostet aber kurz Tempo.
- Vom Kern am Tick-Anfang nachgeholt: Die Entity ist bei `want`, also `closeBy` und nicht `stayed`, die `lift`-Messung stimmt.
- Neuer Schritt nach einem Aufschub: Der Kern verwirft den alten gemerkten Schritt (`gta6_profile.cpp:1291-1293`). Es gibt also keinen Doppelschritt.
- **Ruckeln:** nur einmalig. Beim ersten Schritt hebt sich die Entity um `lift` und kommt im nächsten Schritt zurück, wie bei MOD.
- **Hochschießen:** möglich, siehe M1.
- **Endlos-Resync:** nein. Der Zweig `:432-438` setzt nur `want = at` und zählt. Er ruft kein Native und kann nicht schwingen. Fällt die Entity (S8), zählt `resync` hoch, sonst passiert nichts.

### 5. Kamera-Einheit

Schlimmster Fall ist eine falsche Flugrichtung (Norden), kein größerer Schritt, kein NaN. Siehe S1.

### 6. Teleport

- **Flags (1,1,1,0,0,1):** richtig (`f_teleport.cpp:101`, wie MOD `trainer.hpp:2022-2023`). Die Richtung kommt wie dort von `GET_ENTITY_HEADING(c.ped)`.
- **500-ms-Sperre:** richtig (`:37`, `:66-77`). Sie gilt gemeinsam für Engine, Direkt und Schritte. Der Stempel wird nur bei einem ausgeführten Teleport gesetzt.
- **Im Fahrzeug:**
  - Engine: Der Aufruf ist derselbe. Laut NIT `README.md:168-170` gehen dort Spieler- und Fahrzeug-Teleports diesen Weg. MOD hat nur „zu Fuß auf dem Boden“ geprüft. Fahrzeug bleibt also Testpunkt (`tp result … veh=1`).
  - Direkt und Schritte: bewegen das Fahrzeug über `MoveTo`. Danach folgt `SET_ENTITY_HEADING` (`:121`, wie MOD `:2007-2008`). Der ist nicht vom Guard gedeckt (S3).
- **Während eines laufenden Teleports:** nicht gesperrt, siehe M4.
- **Bei aktivem NoClip:** Engine-Teleport wird verweigert (`:92-96`). Direkt und Schritte sind erlaubt, NoClip übernimmt danach die neue Position (Resync).

### 7. Was würde Kevins alte Absturzmuster wieder auslösen?

| Altes Muster | Beleg ALT | Im neuen Code |
|---|---|---|
| Eingefroren + jeden Tick setzen | `:2694`, `:2739` | nur über M2 (freie Kamera oder Spawn-Halt zusammen mit NoClip) |
| `_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET` jeden Tick | `:2739` | nicht vorhanden |
| `REQUEST_COLLISION_AT_COORD` jeden Tick | `:2744` | nicht vorhanden |
| `SET_ENTITY_HEADING` jeden Tick im Flug | `:2743` | nicht vorhanden (nur einmal nach einem Direkt-Teleport) |
| Erstes Flag false bei Teleports | `:2568`, `:3394` | nicht vorhanden |
| Hohes Tempo, bis 6 m pro Tick | `:2722`, `:2737` | gedeckelt auf 2 m. Ausnahmen M1 und S5 |
| NoClip zu Fuß | `:2676-2678` | gesperrt (K2). Vor der Freigabe M1 beheben, denn beim Ped ist `lift` größer und das Task-Thema kommt dazu |
| Weite direkte Teleports | `:2768` | nur mit `tp.method = Direkt` (M5) |
| Uhrzeit einfrieren (`PAUSE_CLOCK` ohne Owner-Skript) | `:4239` | nicht mein Prüfbereich. `f_world.cpp:166-176` ruft `PAUSE_CLOCK` nur auf einem Owner-Tick. Das soll der Prüfer für Welt/Zeit bestätigen |

---

## Nächste Schritte

| # | Fund | Schwere | Fix belegt? | Nächster Schritt: wer, Reihenfolge |
|---|---|---|---|---|
| M3 | Guard-Zeile im Log | mittel | ja (ohne Code) | Hauptagent, 1. – vor dem ersten Start prüfen |
| M2 | NoClip + eingefrorene Entity | mittel | ja (eigenes Muster) | Paket C + D, 2. – vor dem Test, sonst Testregel „nichts anderes an“ |
| M1 | `lift` läuft weg | mittel | [Vermutung] | Paket C, 3. – vor Tempo 50/100 und vor NoClip zu Fuß; im ersten Test über `lift_cm` beobachten |
| M4 | Teleport im Teleport | mittel | ja (CH `:4543-4556`) | Paket C, 4. |
| M5 | „Direkt“ als B markiert | mittel | ja | Paket C, 5.; Kevin entscheidet, ob „Direkt“ bleibt |
| S1 | Kamera-Einheit | klein | ja (ALT, ViceMenu) | Paket C nach dem ersten Test (Log `noclip cam units=`) |
| S5 | NaN-Deckel | klein | ja | Paket C, mit M1 zusammen |
| S2–S4, S6–S8 | Rest | klein | teils [Vermutung] | erst nach Testbefund |
