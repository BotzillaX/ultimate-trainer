# design – Besitzer: Design/UX-Agent – Status: fertig (wartet auf Kevins Freigabe)

Stand 08.12.2026. Bedienung und Aussehen des neuen Ultimate Trainers. Kreativ nur bei Bedienung/Look (entscheidungen.md),
**Tastenbelegung des Spiels = Fakt mit Beleg.** Vorschau zum Ansehen: `design-vorschau.html` (im Browser öffnen, ohne Internet).
Kürzel: `S\` = `D:\VIctory-untrusted\samples-20261208\`, **LARP** = `D:\VIctory-forks\CNF-Larp`, Zweig `kevin-fg` (Commit 35bb0af),
**QPS** = `board\quelle-steuerung-ps5.md`, **QXB** = `board\quelle-steuerung-xbox.md` (beide Mobalytics, 01.12.2026, von Kevin geliefert).

Kennzeichen: **[Beleg]** Quelle genannt · **[Vermutung]** + Prüfweg im Testlauf · **[eigene Lösung]** aus belegten Bausteinen, in keinem Repo
gefunden · **[Design]** frei gewählt (Kevins Freigabe für Kreativität).

---

## 0. Kurzfassung

| Thema | Entscheidung | Warum |
|---|---|---|
| Menü öffnen/schließen (Pad) | **Steuerkreuz ↓ halten + A / ✕ drücken** | ↓ allein zeigt im Spiel nur HUD/Ziel (reine Anzeige, QPS/QXB „Objective/Minimap“). Solange ↓ gehalten ist, nimmt der Trainer dem Spiel A/✕ schon **vorher** weg → Sprung/Handbremse kommen nie an. Keine andere Pad-Taste ist so harmlos (Tabelle §1). |
| Menü öffnen (Tastatur) | **F4** | F4 gehört weder larp (F7–F10) noch dem Tastatur-Ersatzpad von larp (LARP `gameinput.rs:71-88`). |
| Menü bedienen | Steuerkreuz / Numpad 8-2-4-6, A/✕ bzw. Num 5 wählen, B/○ bzw. Num 0 zurück, LB/RB bzw. Num 7/9 Reiter, X/□ bzw. Num + Favorit | Quasi-Standard aller VI-Trainer (analyse-team3 §3.1), nur Öffnen ist anders |
| Spiel bei offenem Menü | **Alle Knöpfe + Steuerkreuz gesperrt, Sticks + Trigger frei** (weiter fahren/laufen, Kamera) – Schalter „Bewegen bei offenem Menü“ | Menü greift nicht ins Spiel ein, man kann aber weiterfahren |
| NoClip an/aus | **4× Steuerkreuz ↓ tippen** (Kevins Wunsch bleibt) · Tastatur **F11** | ↓ ist die harmloseste Taste; Taps 2–4 werden dem Spiel weggenommen |
| NoClip fliegen | Linker Stick = Richtung, **RT/R2 = vor, LT/L2 = zurück** (Kevin), **RB/R1 hoch, LB/L1 runter**, **B/○ halten = Boost** (Kevin), **Steuerkreuz ←/→ = Tempostufe** (Kevin), ↑ = Stufe zurück auf Start | Während NoClip sperrt der Trainer alle Knöpfe fürs Spiel (sein eigener Zustand, also ohne Wettlauf) → Blinker/Licht/Radio lösen nicht aus |
| Look | „Leonida Nacht“: dunkles Glas, Koralle als Fokus-Farbe, Mint = AN, Bernstein = EXP, links oben, Größen in Bildschirmhöhe | ruhig, kontrastreich, 4K und 1080p gleich proportioniert |

---

## 1. Tasten-Konflikt-Tabelle

### 1.1 Pad (PS5 / Xbox)
Spielwirkung: **QPS** (PS5) und **QXB** (Xbox) – laut Kevin 1:1 gleich (QXB Kopf). Gegenprobe im Netz (gleiche Belegung, Stand Nov./Dez. 2026):
Mobalytics Xbox <https://mobalytics.gg/gamebase/guides/grand-theft-auto-6-xbox-series-controls>, Shacknews <https://www.shacknews.com/article/151419/gta6-xbox-controls>,
GTABase <https://www.gtabase.com/articles/gta-6/gta-6-controls-guide-ps5-xbox-button-layout>, StealthyGaming <https://stealthygaming.com/gta-6-controls/>
(dort: „Rockstar hasn't published an official controls page“). Abweichende Zusatzangaben sind markiert.
Alle Angaben gelten für das Steuerschema **Default** (es gibt auch Classic/Left-Handed – Mobalytics/Shacknews). → Frage an Kevin, welches er nutzt.

| Taste PS5 / Xbox | Zu Fuß (QPS) | Zielen (QPS) | Fahrzeug Land/Wasser (QPS) | Flugzeug / Fahrrad / Schwimmen / Fallschirm (QPS) | Trainer nutzt sie für | Urteil |
|---|---|---|---|---|---|---|
| Steuerkreuz ↑ | Handy; halten = Waink-App | Zoom rein | Handy | Handy / Handy / – / – | Menü: hoch · NoClip: Tempo auf Start | nur bei offenem Menü / aktivem NoClip (dann gesperrt) |
| Steuerkreuz ↓ | **Ziel/Minikarte** (StealthyGaming/WikiGTAVI: „Show HUD and Objective“); halten = Schnellnavigation | Zoom raus | Ziel/Minikarte | Minikarte | **Menü-Kombi (halten)**, **NoClip 4× tippen**, Menü: runter | **harmloseste Taste**: kurzer Druck = nur Anzeige. Halten (Schnellnavigation) wird nicht benutzt (§2.1) |
| Steuerkreuz ← | Radio; halten = Radio-/Fahrzeug-Menü | Schulter wechseln | **Blinker links**; halten = Fahrzeug-Menü | Radio / – | Menü: Wert − · NoClip: Tempo − | nur gesperrt nutzbar (Kevins Konflikt 4 gelöst §2.6) |
| Steuerkreuz → | Sprengsatz zünden; halten = Partner-Menü / Figur wechseln | Zünden | **Blinker rechts** | Partner-Menü | Menü: Wert + · NoClip: Tempo + | nur gesperrt nutzbar |
| Kreuz / A | Springen / Klettern | – | **Handbremse** | – / Sprint / Auftauchen / Fallschirm öffnen | **Menü-Kombi (2. Taste)**, Menü: wählen | wird schon **vor** dem Druck gesperrt, solange ↓ gehalten ist (§2.1) |
| Kreis / B | Ducken; halten = Ausruhen | Ducken | **Licht; halten = Ducken** | Gieren rechts / Bunnyhop / – | Menü: zurück · **NoClip: Boost** | nur gesperrt nutzbar (Kevins Konflikt 3 gelöst §2.6) |
| Quadrat / X | Nahkampf | Nahkampf | Nahkampf (Tür auftreten) | Gieren links / Nahkampf | Menü: Favorit an/aus | nur bei offenem Menü |
| Dreieck / Y | **Interagieren / Einsteigen** | Waffe schnell wechseln | **Ein-/Aussteigen** | Aussteigen / Absteigen / – / Fallschirm lösen | Menü: zu „Favoriten“ springen | **öffnet nie etwas** (Kevins Beispiel); nur bei offenem Menü, NoClip: gesperrt (kein Aussteigen in der Luft) |
| L1 / LB | Waffe weg; halten = Waffen-/Item-Menü | Waffe weg | Waffe weg; halten = Ausrüstung | – / – / Waffe weg / – | Menü: Reiter links · NoClip: runter | nur gesperrt nutzbar |
| R1 / RB | **Deckung** (GTABase/gta-zone: halten D-rechts + R1 = Figur wechseln) | Deckung; halten = Schnellwurf (Shacknews) | **Schießen** | Schießen / Schießen / Tauchen / Schießen | Menü: Reiter rechts · NoClip: hoch | **nie zum Öffnen** (Kevins Konflikt 1: RB+← bei Chiev/Kerosene löst Deckung/Schuss + Radio/Blinker aus) |
| L2 / LT | Zielen / Interagieren | Zielen | **Bremsen / Rückwärts** | Gas weniger / Bremsen / Zielen / Bremse links | NoClip: zurück (Kevin) | passt inhaltlich; bei offenem Menü **frei fürs Spiel** |
| R2 / RT | Schießen | Schießen | **Gas** | Gas mehr / Treten / Schießen / Bremse rechts | NoClip: vor | bei offenem Menü frei fürs Spiel |
| L3 / LS-Klick | Rennen; halten = Sprint | Rennen | Hupe / Nitro | Fahrwerk / Klingel / schneller | – | nie (L3+R3 = Fokus, StealthyGaming/GTABase) |
| R3 / RS-Klick | nach hinten schauen (gta-zone: Klick = anlehnen) | Zoom / Wurfbahn | nach hinten schauen | – | – | nie |
| Linker Stick | Bewegen | Bewegen | Lenken | Neigen / Lenken | NoClip: Richtung | bei offenem Menü frei |
| Rechter Stick | Umsehen | Umsehen | Umsehen | Umsehen | NoClip: Kamera (bleibt beim Spiel) | immer frei |
| Touchpad / View | **Karte** | – | Karte | Karte | – | **nie** (Kevins Punkt 5); Druck bei offenem Menü **schließt unser Menü** |
| Options / Menu | **Pause** | – | Pause | Pause | – | **nie**; Druck schließt unser Menü, Pause geht normal auf |

Hinweis Kevins Punkt 2 (4× ↓): ↓ halten = Schnellnavigation, beim Zielen Zoom raus → gelöst über „nur kurze Taps zählen“ und Sperre ab Tap 2 (§2.5).

### 1.2 Tastatur – was unter **unserem larp** im Spiel ankommt
Kein offizieller PC-Tastatursatz: Das Spiel ist der Xbox-Build; die Tastatur kommt nur über larp. **[Beleg]** LARP `crates/larp-hle/src/modules/gameinput.rs`
(Zweig `kevin-fg`, gleich in `main`):
- `:1-5, 71-88` „while none is connected, the keyboard drives one stand-in gamepad“: **Esc = Menu(Pause), Tab = View(Karte), Enter = A, Rück = B, X = X, Y = Y,
  Pfeiltasten = Steuerkreuz, Q = LB, E = RB, F = L3, H = R3**; `:73` „Sticks: W/A/S/D left, I/J/K/L right; triggers Z and C“.
  Achtung: Windows-Tastencodes (VK) – auf deutscher Tastatur ist „Y“ die Taste mit der Aufschrift Y [Beleg: VK hängt am Layout, Microsoft „Virtual-Key Codes“
  <https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes>].
- `:159-163, 696` sobald **ein echtes Pad einmal benutzt wurde**, drückt die Tastatur keine Pad-Tasten mehr („the keyboard no longer presses the pads“).
  → Mit Kevins DualSense kommt die Tastatur im Spiel gar nicht an [Beleg Code]; ohne Pad wirkt sie wie oben.
- `:236-272, 280-282` larp nimmt sich **F7, F8** (Aufnahme-Werkzeuge), **F9** (Leistungsanzeige), **F10** (larp-Menü, dort auch Pfeile/Enter/Esc/Tab/Bild↑↓ solange es offen ist).
- Ob das Spiel die Tastatur zusätzlich als eigenes Gerät liest: **[Vermutung] nein** – Indiz: `IS_USING_KEYBOARD_AND_MOUSE` liefert im Build eine Konstante
  (`S\modpapi__scripthook-vi\nativedb\db\1794606036\natives.json`, PAD 0xD81D48E75A8E2B98 „return_evidence: wrapper:constant“). **Prüfung:** Testlauf T3 (§6).
- Numpad mit **NumLock aus** sendet Pfeiltasten → Steuerkreuz im Spiel (Blinker) [Beleg `S\0x000NULL__vicehook\README.md:63`; CH `trainer_main.cpp:46-48` Blinker].
  Mit NumLock an sind Numpad-Ziffern **in keiner larp-Tabelle** → sie erreichen das Spiel nicht [Beleg LARP `gameinput.rs:74-88`].

| Taste | Spiel (über larp-Ersatzpad, nur ohne echtes Pad) | larp selbst | Trainer nutzt | Urteil |
|---|---|---|---|---|
| F4 | – | – | **Menü auf/zu** | frei (auch Chiev/ViceMenu/NT-Standard, analyse-team3 §3.1) |
| F11 | – | – | **NoClip an/aus** | frei in larp `kevin-fg`; Kerosene nutzt F11 ebenso für NoClip (KE README / FEATURES.md:36) |
| F2, F5, F6 | – | andere larp-Builds (KE README:98-100, CH README) | – | meiden (Freunde-Builds) |
| F7–F10 | – | larp | – | nie |
| Numpad 8/2/4/6/5/0/7/9/+ (NumLock an) | – | – | Menü-Bedienung | konfliktfrei |
| Pfeile, Enter, Rück | Steuerkreuz, A, B | F10-Menü | Menü-Bedienung **nur bei offenem Menü** (dann im Spiel gesperrt) | Zweitweg |
| Esc / Tab | Pause / Karte | – | – (Esc schließt zusätzlich unser Menü) | nie belegen |
| W A S D / Leertaste / Strg / Umschalt | linker Stick / – / – / – | – | NoClip-Tastatur | nur bei aktivem NoClip ausgewertet (Bewegung dann gesperrt) |
| Bild↑ / Bild↓ | – | F10-Menü-Seiten | NoClip Tempo + / − | frei, solange larp-Menü zu |

**Entscheidung:** Tastatur-Sperre per `GetAsyncKeyState`-Umleitung (bauplan K5) ist **nicht nötig**, solange NumLock an ist. Stattdessen zeigt das Menü einen
gelben Hinweis, wenn NumLock aus ist (Windows `GetKeyState(VK_NUMLOCK)`, <https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getkeystate>).

---

## 2. Bedienkonzept

### 2.1 Öffnen / Schließen – „↓ halten + A“  [eigene Lösung aus belegten Bausteinen]
Ablauf (Pad):
1. Spieler drückt **Steuerkreuz ↓** → Spiel zeigt kurz Ziel/HUD (harmlos, QPS).
2. **Ab dem ersten Tick, in dem ↓ gehalten ist**, sperrt der Trainer jeden Tick die A-Aktionen fürs Spiel (Springen, Handbremse, Auftauchen, Fallschirm, Blocken).
   Weil die Sperre **vor** dem A-Druck steht, gibt es keinen Wettlauf. Bausteine: `DISABLE_CONTROL_ACTION` jeden Tick (NDB verified-high, EV `controls.rs:125-128`),
   Parameter `disableRelatedActions=true` sperrt alle Aktionen derselben Taste (EV `controls.rs:144` Kommentar) [Vermutung, dass das in VI alle A-Aktionen trifft → T1].
3. **A innerhalb von 400 ms nach ↓-Druck** → Menü öffnet. Ab jetzt ist auch ↓ gesperrt, damit die Schnellnavigation (↓ halten) nicht aufgeht.
   400 ms = [Vermutung] unter der Haltezeit der Schnellnavigation → **T2 misst sie**; Wert in `ui.combo_ms`.
4. A und ↓ bleiben „geschluckt“, bis beide losgelassen sind (Idee CH `ui.hpp:1462-1467`: `held_ = dirs`; AM `trainer_pad.rs:62-70`). Erst dann wirkt A im Menü.

Schließen: dieselbe Kombi, **B/○ auf der obersten Ebene**, F4, Num 0 oben, Esc, Options/Menu oder Touchpad/View (die beiden gehen dann normal ans Spiel).
Warum nicht die Alternativen (alle mit Beleg der Spielwirkung aus §1.1):

| Kandidat | Spielwirkung des ersten Drucks | verworfen weil |
|---|---|---|
| RB/R1 + ← (Chiev, Kerosene, Shades) | Deckung bzw. Schießen; ← Radio/Blinker | ändert Spielzustand vor der Kombi (Kevin Punkt 1) |
| RB + → (ViceMenu) | Deckung/Schießen; → Zünden! | Sprengsatz zünden |
| R3 + → (Americas) | Blick nach hinten (Kamera springt) | Kopfschmerz-Faktor, → Zünden |
| L1 halten + R3 (modpapi PS5, `pad_map.h:4-7`) | Waffe weg / Waffenrad | ändert Spielzustand |
| L3 + R3 | Fokus (Zeitlupe) | Spielwirkung |
| Y/Dreieck | Einsteigen/Interagieren | Kevins Verbot |
| **↓ halten + A (gewählt)** | **nur HUD/Ziel-Anzeige** | – |
| Ersatz, falls T1 zeigt, dass A trotzdem springt: **↓ halten + X/□** | Nahkampf (gleich gesperrt) | Einstellung `ui.combo_second=A|X` |

Tastatur: **F4** (wählbar F3, F11, F12, Pos1, Einfg – Liste ohne larp-Tasten).

### 2.2 Navigation
| Aktion (Name für bauplan) | Pad | Tastatur |
|---|---|---|
| `menu.toggle` | ↓ halten + A/✕ | F4 |
| `menu.up` / `menu.down` | Steuerkreuz ↑ / ↓ | Num 8 / Num 2 (bei offenem Menü auch ↑/↓) |
| `menu.left` / `menu.right` (Wert −/+, lange Listen: Seite) | Steuerkreuz ← / → | Num 4 / Num 6 (auch ←/→) |
| `menu.select` | A / ✕ | Num 5 / Enter |
| `menu.back` | B / ○ | Num 0 / Rück |
| `menu.tab_prev` / `menu.tab_next` | LB / L1 · RB / R1 | Num 7 / Num 9 |
| `menu.fav_toggle` | X / □ | Num + |
| `menu.fav_jump` (Favoriten ⇄ zurück) | Y / △ | Num * |
| `menu.search` (lange Listen) | – (Pad: Buchstaben-Sprung mit LB/RB in Listen) | Num / , dann tippen (Zahlen über Numpad = Ziffern, CH `ui.hpp:1520-1525`) |

- Ränder: unten weiter = **springt nach oben** (und umgekehrt), mit 120 ms kurzer Bremse am Ende, damit man beim Halten nicht durchrauscht [Design].
- Zurück merkt sich den zuletzt gewählten Eintrag jeder Ebene; Menü öffnet wieder dort, wo es geschlossen wurde [Design].

### 2.3 Halten-Wiederholung
Erstes Wiederholen nach **320 ms**, dann alle **75 ms**, nach **1,2 s** alle **35 ms**, höchstens 1 Schritt pro Bild
[Beleg KE `ui.cpp:424, 702-711` (320/75/30 ms), CH `ui.hpp:1456` (350/90 ms); 35 statt 30 ms = Design, damit 30-fps-Bilder nicht zwei Schritte verschlucken].
Bei Zahlenwerten (Tempo, Uhrzeit) wächst nach 1,2 s auch die Schrittweite ×5 [Design].

### 2.4 Eingabesperre bei offenem Menü und saubere Freigabe
| Gruppe | bei offenem Menü | Begründung |
|---|---|---|
| Steuerkreuz, A B X Y, LB RB, L3 R3 | **gesperrt** (jeden Tick) | Menütasten dürfen nichts im Spiel auslösen |
| linker/rechter Stick, LT RT | **frei** (Standard) | weiterfahren, Kamera drehen; Schalter `ui.walk_open=1|0` (Idee MY „Walk While Open“, README:124 – nur Idee) |
| Options/Menu, Touchpad/View, Esc | **frei**; Druck schließt unser Menü sofort | Pause/Karte haben Vorrang, nie Overlay über dem Pausenmenü |

**Technik-Pflicht (an bauplan):** gesperrte Controls liefern über `IS_CONTROL_PRESSED` „nicht gedrückt“ → **erst lesen, dann sperren**, jeden Tick in dieser Reihenfolge
[Beleg EV `trainer.hpp:1363` „Read … before DISABLE (IS_CONTROL_PRESSED goes false after)“; EV `controls.rs:133-134` „it reads as up“]. `GET_DISABLED_CONTROL_NORMAL`
ist in VI nur Kandidat (0xF5F81D30CBD8EC18 „unnamed“, natives.json) → nicht verwenden.

**Freigabe beim Schließen (kein Nachrutschen):**
1. Jede Taste, die beim Schließen gehalten ist, bleibt gesperrt, **bis sie losgelassen ist + 2 Ticks** (Idee KE `ui.cpp:1517` blockLinger, CH `held_`).
2. Trigger/Sticks waren nie gesperrt → kein Ruck beim Schließen.
3. Schließen per B/○: das B bleibt bis Loslassen gesperrt → die Figur duckt sich nicht / Licht geht nicht an.
4. Log je Schließen: `ut: menu close by=<aktion> held_mask=… released_after_ms=…` (Beweis im Testlauf).

### 2.5 NoClip-Aktivierung „4× ↓“ – Spielwirkung entschärft  [eigene Lösung]
- Gezählt werden nur **Taps** (gedrückt < 250 ms); ein längeres Halten = Schnellnavigation des Spiels → Zähler 0.
- **Tap 1** geht ans Spiel (HUD/Ziel kurz sichtbar – reine Anzeige). **Ab Tap 1 bis Fensterende (1,2 s)** sperrt der Trainer ↓ fürs Spiel (lesen-dann-sperren),
  Taps 2–4 lösen also nichts mehr aus. Nach Fensterende ohne 4. Tap: Sperre weg.
- Wird während des Fensters A gedrückt (↓ gehalten) → Menü-Kombi gewinnt, Zähler 0 (bauplan 4.5 Regel 2).
- Nicht gezählt bei offenem Menü und während Zwischensequenz/Ladebild (§5.3).
- Rückmeldung: ab Tap 2 erscheinen oben in der Mitte kleine Punkte **● ● ○ ○** (200 ms Ausblenden), damit Kevin sieht, dass gezählt wird [Design].
- Aus: wieder 4× ↓ (während NoClip ist ↓ ohnehin gesperrt → keine HUD-Anzeige).

### 2.6 NoClip-Belegung (aktiv) – Stand 08.12. abends: wie im alten Trainer (Kevin)
Kevin 08.12.: „Das soll so sein wie bei dem alten, nur halt ohne dass es crasht.“ Die erste Belegung (RT vor, LT zurück, RB/LB hoch/runter) hat er
verworfen. Gebaut und von Kevin im Spiel bestätigt (Stick + Tempo, 08.12. ~14:40): Vorlage r17-mod `trainer.hpp:2698-2744`, `trainer_main.cpp:424-472`.

Sperre fürs Spiel: Knöpfe, Steuerkreuz und Trigger werden im Flug gesperrt (lesen-dann-sperren). **Ausnahme: der linke Stick zu Fuß
(INPUT_MOVE_LR/UD) wird NICHT gesperrt**, sonst liest der Trainer im nächsten Tick 0 (Beleg Log `noclip steer pad=0.00/-0.00`, 08.12. 14:07; der alte
Trainer sperrte ihn auch nie). Im Fahrzeug bleiben VEH_MOVE_* gesperrt. Frei: rechter Stick (Kamera), Options/Touchpad.

| Aktion (Name) | Pad | Tastatur | Herkunft |
|---|---|---|---|
| `noclip.toggle` | 4× ↓ tippen (nur im Fahrzeug oder bei NoClip an) | F11 | Kevin; Tipp-Regel r17-mod `trainer.hpp:2624-2627` |
| `noclip.stick` vor/zurück/seitwärts, flach zur Kamera | linker Stick (Totzone 0,15) | W A S D | r17-mod `trainer.hpp:2708-2711` |
| `noclip.lift` hoch / runter | **RT / R2** hoch · **LT / L2** runter | Leertaste/E · Strg/Q | r17-mod (Kevin: „das alte war gut“) |
| `noclip.sprint` (halten, ×2) | Sprint-Taste des Spiels | Umschalt | r17-mod `trainer.hpp:2721-2722` |
| `noclip.boost` (halten, ×`noclip.boost`, Std. 4) | **B / ○** | – | Kevin |
| `noclip.speed_down` / `noclip.speed_up` | Steuerkreuz ← / → | Bild↓ / Bild↑ | Kevin |
| `noclip.speed_reset` | Steuerkreuz ↑ | Pos1 | [Design] |
| – (frei) | A, X, Y, RB, LB, L3, R3 | – | Y gesperrt = kein Aussteigen in der Luft |

Tempo höchstens 60 m/s (r17-mod `:2721`), Streaming-Bremse wie im alten Trainer (`:2731-2735`), im Fahrzeug dreht die Nase zur Kamera.
Offen für Kevin: Stufe 100 m/s streichen (wird ohnehin auf 60 gedeckelt)?

### 2.7 Fahrzeug-Boost (`veh.boostkey`)
Standard: **L3 / LS-Klick = Hupe/Nitro im Spiel** (QPS Fahrzeug) – inhaltlich passend, aber Spielwirkung (Hupe). Deshalb Vorschlag: **Boost nur über
Steuerkreuz ↓ halten + RB** [Design, gleiche Sicherheitslogik wie die Menü-Kombi: RB wird gesperrt, solange ↓ gehalten]. Tastatur: **Num 1**.
Alternativ wählbar in Einstellungen: L3 (dann hupt es mit).

### 2.8 Button-Symbole je Gerät und Erkennung
| Gerät | Darstellung | Farbe (RGBA) |
|---|---|---|
| PlayStation | ✕ ○ □ △, L1 R1 L2 R2, Pfeil-Symbole ▲▼◀▶ fürs Steuerkreuz | ✕ 124,178,232 · ○ 255,107,107 · □ 229,143,198 · △ 61,219,176 |
| Xbox | A B X Y, LB RB LT RT | A 93,194,30 · B 229,56,59 · X 46,139,255 · Y 244,196,48 |
| Tastatur | Tastenkappe: heller Rand, dunkle Fläche, Text „F4“, „Num 5“ | Rand 200,204,214 · Fläche 34,37,48 |

- **Erkennung [eigene Lösung]:** (1) letzte Eingabe über den Tastatur-Rückruf des Hosts (`keyboard_register`, shvi.h:96-131) → Tastatur-Symbole;
  letzte Eingabe über Spiel-Controls → Pad-Symbole. (2) PS oder Xbox: einmal pro 5 s die angeschlossenen HID-Geräte **nur auflisten** (nicht öffnen):
  Hersteller **0x054C (Sony)** → PS, **0x045E (Microsoft)** → Xbox [Beleg IDs: Linux `drivers/hid/hid-ids.h` USB_VENDOR_ID_SONY/MICROSOFT,
  <https://github.com/torvalds/linux/blob/master/drivers/hid/hid-ids.h>; Baustein SetupDi/HidD wie im alten trainer.asi, shvi.log:311 „pspad: DualSense (USB) opened“].
  (3) Einstellung `ui.glyphs = auto|ps|xbox` – Standard auto, bei beiden Geräten gewinnt PS.
- **Zeichen-Risiko:** Unser Kern lädt Segoe UI / Segoe UI Bold / Bahnschrift [Beleg Strings in `D:\VIctory-scripthook\shvi\shvi_core.dll`]. Ob ✕○□△ gezeichnet werden,
  hängt vom ImGui-Glyphbereich ab → **[Vermutung]**, Prüfung T4: Einstellungen > „Symbol-Test“ zeigt die vier Zeichen; Kevin sagt Ja/Nein →
  bei Nein `ui.psglyphs=0`: farbiges Kästchen mit Wort **„Kreuz / Kreis / Quadrat / Dreieck“** (nie „X“ für Kreuz – das wäre auf Xbox Quadrat!).

---

## 3. Aussehen – „Leonida Nacht“

### 3.1 Technische Grenze
Unser Kern (02.12., ABI 1.7) kennt nur **UI_DRAW_RECT** und **UI_DRAW_TEXT** [Beleg: Strings in `shvi_core.dll`: nur diese zwei UI_DRAW_*]. Auch modpapi
bfb9a3e (bauplan K1) beschreibt nur RECT/TEXT (`S\modpapi__scripthook-vi\sdk\include\shvi\vi_ui.hpp:11-15`); runde Ecken/Verlauf/Bilder (`UI_DRAW_RECT_EX`, `UI_DRAW_IMAGE`)
gibt es nur im Chiev-Kern (`S\Lechefdev__chiev-vi\sdk\include\shvi\vi_ui.hpp:16, 36-41`). → **Design nutzt nur Rechtecke + Text**, scharfe Kanten, flach.
Wenn später RECT_EX da ist (Abfrage `native_exists` wie CH `vi_ui.hpp:81-90`): Ecken 0,006 H runden – sonst nichts ändern.
Textgröße: Zeilenhöhe = `scale × 0,06 × Bildhöhe` (`ui.hpp:90-92`, Overlay `kTextScale`, `overlay_d3d12.cpp:477`). Schriften: 0 Segoe UI, 1 Segoe UI Bold, 2 Bahnschrift.

### 3.2 Maße (alles relativ → 4K und 1080p gleich proportioniert)
**H** = Bildschirmhöhe, **W** = Bildschirmbreite. Breiten in H werden mit `÷ (W/H)` umgerechnet (16:9 → ×0,5625), damit nichts gestreckt wird.
| Element | Wert | 4K (3840×2160) | 1080p |
|---|---|---|---|
| Panel links/oben | x = 0,028 W, y = 0,105 H (unter larps FPS-Zeile oben links, CH `trainer_main.cpp:546`) | 108 / 227 px | 54 / 113 px |
| Panel-Breite | 0,430 H (= 0,242 W bei 16:9) | 929 px | 464 px |
| Kopf | 0,058 H | 125 px | 63 px |
| Reiterleiste | 0,032 H | 69 px | 35 px |
| Zeile | 0,036 H, **max. 11 sichtbar** | 78 px | 39 px |
| Beschreibung (2 Zeilen) | 0,048 H | 104 px | 52 px |
| Hilfezeile | 0,036 H | 78 px | 39 px |
| Panel gesamt | ≤ 0,610 H → endet bei y ≤ 0,715 H (Minikarte unten links bleibt frei [Vermutung Lage, T5]) | | |
| Innenabstand | 0,016 H | 35 px | 17 px |
| Fokus-Balken links | 0,005 H breit | 11 px | 5 px |
| Akzentlinie unter Kopf | 0,003 H | 6 px | 3 px |
| Titel | Bahnschrift, scale 0,48 → 0,029 H | 62 px | 31 px |
| Zeilentext | Segoe UI (Fokus: Bold), scale 0,31 → 0,0186 H | 40 px | **20 px** |
| Wert rechts | Segoe UI, scale 0,29 | 38 px | 19 px |
| Abzeichen | Segoe UI Bold, scale 0,22 → 0,0132 H, Versalien | 29 px | 14 px |
| Hilfe/Beschreibung | Segoe UI, scale 0,25 → 0,015 H | 32 px | 16 px |
- Kleinste Schrift 0,0132 H (14 px bei 1080p) – darunter nichts.
- Einstellung **Menügröße 80–140 %** (Schritt 10 %, Idee CH `trainer.hpp:3445-3446` 0,6–1,6), Standard 100 %; **Seite links/rechts** (rechts: x = 1 − 0,028 W − Breite).

### 3.3 Farben (RGBA 0–255)
| Rolle | RGBA | Einsatz |
|---|---|---|
| Panel-Grund | 12, 14, 20, 226 | Liste |
| Kopf | 18, 20, 28, 242 | Titelbereich |
| Reiterleiste | 22, 25, 34, 236 | Reiter, aktiver Reiter Text weiß + 0,003 H Akzentstrich unten |
| **Akzent „Koralle“** | 255, 94, 122, 255 | Fokus-Balken, Akzentlinie, aktiver Reiter |
| Fokus-Zeile | 255, 94, 122, 44 | Hintergrund der fokussierten Zeile |
| Text | 236, 238, 244, 255 | normal |
| Text gedimmt | 150, 156, 170, 255 | Werte, Hilfe, Zähler |
| Text gesperrt | 98, 102, 116, 255 | gesperrte Einträge |
| **AN** (Mint) | 64, 214, 160, 255 | Schalter an, Aktiv-Punkt |
| AUS | 74, 78, 92, 255 | Schalter aus |
| **EXP** (Bernstein) | 255, 184, 77, 255 | Abzeichen „EXP“, Text darin 24,20,10 |
| GESPERRT | 120, 124, 138, 255 | Abzeichen, Text darin 18,20,26 |
| Gefahr | 255, 82, 82, 255 | Bestätigungsfrage |
| Info (Toast) | 110, 168, 255, 255 | Info-Streifen |
Kontrast: Text auf Panel ≈ 15:1, gedimmt ≈ 7:1, gesperrt ≈ 3,4:1 (absichtlich leiser, aber lesbar) [berechnet nach WCAG-Formel, Werte gegen 12,14,20].
Zustände nie **nur** über Farbe: AN/AUS steht als Wort im Schalter, EXP/GESPERRT als Wort.

### 3.4 Zustände einer Zeile
| Zustand | Aussehen |
|---|---|
| normal | Text links, Wert rechts gedimmt, Untermenü „›“ rechts |
| **fokussiert** | Fokus-Zeile + Koralle-Balken links, Text **Bold** weiß; änderbarer Wert mit Pfeilen „‹ 25 m/s ›“ |
| Schalter | Kasten 0,040 H × 0,020 H rechts: AN = Mint-Fläche + „AN“ dunkel; AUS = grauer Rahmen + „AUS“ gedimmt |
| aktiv (in Listen) | kleiner Mint-Punkt 0,008 H vor dem Text |
| gesperrt | Text gesperrt-grau, Abzeichen **GESPERRT**; Beschreibung nennt den Grund (z. B. „braucht Kern ABI 1.10“); Wählen → Toast mit Grund, sonst nichts |
| experimentell | Abzeichen **EXP** bernstein; beim **ersten** Einschalten pro Sitzung Bestätigung (§5.1) |
| Favorit | „★“ gedimmt vor dem Wert [Vermutung Glyph ★ in Segoe UI → T4; Ersatz „Fav“] |
| Aktion ausgeführt | Zeile blinkt 120 ms heller (Fokusfarbe Alpha 90) + Toast |

### 3.5 Hilfezeile (unten im Panel)
Zeigt nur, was **jetzt** geht, max. 5 Einträge, mit Symbolen des erkannten Geräts. Beispiel PS: `✕ Wählen  ○ Zurück  ◀▶ Wert  □ Favorit  L1/R1 Reiter`.
In Listen mit Suche (Tastatur): `Num / Suchen`. Bei NumLock aus: Zeile wird bernstein „NumLock ist aus – Numpad steuert sonst das Steuerkreuz im Spiel“.

### 3.6 Toast-Meldungen
- Ort: **oben Mitte**, Breite 0,36 H, Höhe 0,040 H, y = 0,070 H (unter der NoClip-Pille); max. 3 gestapelt, neueste oben.
- Aufbau: Grund 16,18,26,235 + farbiger Streifen links 0,005 H (Info blau · OK Mint · Warnung Bernstein · Fehler Rot), Text 0,0165 H.
- Dauer 2,5 s (Fehler 4 s), Ein-/Ausblenden 150 ms nur über Alpha – **keine Bewegung, kein Blinken** (Kopfschmerz-Regel) [Design].
- Gleiche Meldung innerhalb 2 s → Zähler „×3“ statt neuem Toast.
- Startmeldung (einmal, 6 s): „Ultimate Trainer bereit · Menü: ▼ halten + ✕ · F4“.

### 3.7 NoClip-Statuspille (wenn aktiv)
Oben Mitte, y = 0,022 H, Höhe 0,034 H, Breite passend zum Text; Grund 12,14,20,200, Rand links Mint 0,005 H.
Inhalt: `NOCLIP  ▮▮▮▯▯▯  10 m/s` – 6 Stufen-Kästchen (an = Mint, aus = 74,78,92). Boost gehalten: Rand + Text Koralle, Zusatz „BOOST ×4“.
Beim Tempo-Wechsel 1 s lang darunter klein: `◀ ▶ Tempo` mit Gerätesymbolen. Bei „Sprung gedeckelt“ (bauplan `capped`) ein kleines „⏸“ grau [Vermutung Glyph → T4, Ersatz „max“].
Fahrzeug-Boost: kein Dauerelement, nur Toast beim Umschalten.

### 3.8 Skizze (16:9)
```
+--------------------------------------------------------------------------------------+
| 60 fps (larp)                    [NOCLIP ▮▮▮▯▯▯ 10 m/s]                               |
|  +-------------------------------+   [i] Unverwundbar: AN                              |
|  | ULTIMATE TRAINER        v1.0  |                                                     |
|  |================(Koralle)======|                                                     |
|  | Aktiv | Fav | TP&NoClip | Fz ›|  <- Reiter (L1/R1)                                 |
|  |-------------------------------|                                                     |
|  |▌NoClip          EXP   [ AN ]  |  <- Fokus: Koralle-Balken, Bold                      |
|  |  NoClip-Tempo      ‹ 10 m/s › |                                                     |
|  |  Wegpunkt                  ›  |                                                     |
|  |  Schritt vor 5 m              |                                                     |
|  |  Speicherplätze            ›  |                                                     |
|  |  Koordinaten               ›  |                                                     |
|  |  NoClip zu Fuß  GESPERRT      |                                                     |
|  |-------------------------------|                                                     |
|  | Fliegt durch alles. Im Flug:  |  <- Beschreibung (2 Zeilen)                         |
|  | ◀▶ Tempo, ○ Boost, L2 zurück. |                                                     |
|  |-------------------------------|                                                     |
|  | ✕ Wählen ○ Zurück ◀▶ Wert □ ★ |  <- Hilfezeile                                      |
|  +-------------------------------+                                                     |
|                                                                                      |
|  (Minikarte)                                                                          |
+--------------------------------------------------------------------------------------+
```

---

## 4. Informationsarchitektur

**Tiefe max. 3:** Hauptmenü → Kategorie → Liste/Detail (z. B. Fahrzeug holen → Klasse → Modell). Auf Ebene 2 blättern **LB/RB** direkt zur Nachbarkategorie
(Reiter wie im GTA-Pausenmenü), ohne zurück zu müssen [Design]. Inhalte = bauplan §6 (nur belegte/EXP-Features); Reihenfolge nach Häufigkeit:

| # | Hauptmenü | Kurzinhalt (Reihenfolge innen = Häufigkeit) | Zähler/Hinweis rechts |
|---|---|---|---|
| 1 | **Gerade aktiv** | alle eingeschalteten Optionen, ✕ = aus; „Alles aus“ unten (mit Bestätigung) | „3 an“ |
| 2 | **Favoriten** | per □ markierte Einträge aus allen Kategorien, Reihenfolge änderbar (in Favoriten: ◀▶ verschiebt) | „5“ |
| 3 | **Teleport & NoClip** | NoClip · NoClip-Tempo · Wegpunkt · Speicherplätze (9) · Schritt vor/hoch/runter · Koordinaten · NoClip zu Fuß (GESPERRT bis K2) | |
| 4 | **Fahrzeug** | Boost (an, Tempo, Taste) · Reparieren / Auto-Reparatur · Motorleistung · Höchsttempo · Stopp · ins nächste Fahrzeug · Türen/Schlösser/Reifen · Motor · Licht/Warnblinker (EXP) · Löschen | |
| 5 | **Fahrzeug holen** | Zuletzt (5) · Suche · nach Klasse · Kopie des Blick-Fahrzeugs | GESPERRT bis K1 |
| 6 | **Spieler** | Fahndung löschen · nie gesucht · Fahndungsstufe · Unverwundbar (EXP) · Heilen · Lauftempo · Mini-Launch · Spezialfähigkeit laden · Charakter wechseln · zweiten Charakter holen · Auto-Gehen | |
| 7 | **Waffen** | Munition auffüllen/halten · Magazin füllen · Waffe geben · Loadout · unendl. Magazin (EXP) | |
| 8 | **Welt · Zeit · Wetter** | Uhrzeit · Uhr anhalten · Wetter · Zeitlupe · Pause · Verkehr/Fußgänger · Gebiet räumen | |
| 9 | **Sonstiges** | Freie Kamera · Farbfilter · Position anzeigen | |
| 10 | **Einstellungen** | Tasten · Menügröße · Seite · Symbole (auto/PS/Xbox) · Bewegen bei offenem Menü · Kombi-Zeit · NoClip-Stufen/Deckel · Experimentell-Schalter · Symbol-Test · Tasten-Spion (debug) | |
| (11) | Test/Beta | nur sichtbar mit Experimentell-Schalter | |

Kategorie-Zeilen zeigen rechts Anzahl der aktiven Optionen darin (Idee CH `trainer.hpp:3308` Zähler).

---

## 5. Fehlerfreundlichkeit

### 5.1 Bestätigungen und Rückgängig
- **Zweimal drücken** statt Dialog bei: „Alles aus“, Fahrzeug löschen/explodieren, Gebiet räumen, Peds töten, Loadout ersetzen (ersetzt Inventar, CH TRAINER.md:185).
  Erster Druck: Zeile wird rot „Nochmal ✕ zum Bestätigen“ (3 s), jeder andere Knopf bricht ab (Idee MY README:108 – nur Idee).
- **EXP-Funktionen**: beim ersten Einschalten pro Sitzung Toast bernstein „Experimentell – kann abstürzen. Nochmal ✕“.
- **Rückgängig:** Teleport/NoClip-Ende merken die letzte Position → Teleport-Menü oben „Zurück zum letzten Ort“ (Idee KE FEATURES.md:33). Wetter/Uhrzeit:
  „Zurück auf Spielstand“ als erster Eintrag. Fahndung kann nicht rückgängig gemacht werden → nur Hinweis.
- Werte ändern sich **sofort** (keine Übernehmen-Taste); Einstellungen werden sofort gespeichert (Idee CH `trainer_settings.txt`).

### 5.2 Fehler und Sperren
- Gesperrte Einträge bleiben sichtbar (man weiß, dass es sie gibt), Beschreibung nennt den Grund – nie stilles Nichtstun.
- Fehlgeschlagene Aktion → Toast rot mit Kurzgrund + Logzeile `ut: feat … blocked(<grund>)` (bauplan §7).

### 5.3 Spielstart, Ladebildschirm, Zwischensequenz, Pause
| Lage | Verhalten | Beleg / Prüfung |
|---|---|---|
| Scripts laufen nicht (Laden, Neustart) | Menü verschwindet von selbst, Zustand bleibt gemerkt | Kern leert die Zeichenliste, wenn kein Script tickte (CH `src\engine\draw.h:9-11`) – gilt für den Chiev-Kern; für unseren Kern **[Vermutung] → T5** |
| Bildschirm ausgeblendet (`IS_SCREEN_FADED_OUT`, corroborated) | Menü **versteckt** (nicht geschlossen), Eingabesperre aus, NoClip-Gesten werden nicht gezählt | NativeDB CAM 0x20D007B80AB8D37F |
| Figurenwechsel (`IS_PLAYER_SWITCH_IN_PROGRESS`, corroborated) | versteckt | STREAMING 0xAD6886E212DF34E0 |
| Spieler tot (`IS_PLAYER_DEAD`, corroborated) | versteckt, NoClip aus | PLAYER 0x98670C68D163C034 |
| Zwischensequenz | kein benanntes Native in VI → **offen**. Ersatz: Script-Kamera aktiv (CH nutzt `IS_CAM_RENDERING`, `trainer.hpp:4462-4495`) [Vermutung] | T5 |
| Pausenmenü / Karte | Options/Touchpad (bzw. Esc/Tab) schließt unser Menü beim Druck | §2.4 |
| Spielfenster nicht vorn | Menü versteckt, keine Eingaben (Idee KE `ui.cpp:576-608`) | |
| larp baut Pipelines (Ladehalt) | larp gibt dem Spiel dann Pads in Ruhe (LARP `gameinput.rs:325-333`) → unser Menü bekommt auch nichts; nichts zu tun | Beleg |
- Nach dem Wiederauftauchen ist die Eingabesperre **sofort** wieder da, bevor das Menü gezeichnet wird (kein Ein-Bild-Leck).
- NoClip vor Ladebild/Zwischensequenz: wird sauber ausgeschaltet (Landung nach bauplan §5.2), Toast „NoClip aus (Zwischensequenz)“.

---

## 6. Testlauf-Punkte für die Annahmen (Kevin spielt normal, Beweis über Log-Zähler; Testlauf-Muster)
| # | Prüft | Ablauf | Ja, wenn |
|---|---|---|---|
| T0 | welche INPUT_* zu welcher Taste gehören | bauplan §4.3 Tasten-Spion: jede Pad-Taste einmal zu Fuß **und** im Auto | jede Taste ↔ mind. ein Hash; ↓, A, B, LB, RB eingetragen |
| T1 | Kombi ↓+A springt nicht / zieht keine Handbremse | 10× zu Fuß, 10× im fahrenden Auto öffnen/schließen | Log `menu open by=combo` 20×, Kevin: kein Sprung, keine Handbremse |
| T2 | Schnellnavigation stört nicht | ↓ unterschiedlich lang halten; Log `dpad_down hold_ms`, Kevin meldet ab wann Schnellnavigation aufgeht | Schwelle > `ui.combo_ms` (400) |
| T3 | Tastatur erreicht Spiel nicht | Pad benutzt, dann Numpad/F4/Pfeile bei geschlossenem Menü | im Spiel nichts (kein Blinker) |
| T4 | Glyphen ✕○□△★ | Einstellungen > Symbol-Test | Kevin sieht die Zeichen (sonst `ui.psglyphs=0`) |
| T5 | Verstecken bei Laden/Zwischensequenz, Minikarten-Lage | Mission mit Zwischensequenz starten, Menü offen lassen | Log `ui hidden reason=…`, kein Menü über Sequenz |
| T6 | 4× ↓ ohne Nebenwirkung | 5× NoClip an/aus im Auto und beim Zielen | `noclip tap n=4` 10×, Kevin: nur 1× HUD-Anzeige je Geste |

---

## 7. Offene Fragen an Kevin
1. **Öffnen-Kombi ↓ halten + ✕** ok? (Ersatz ↓ + □, falls ✕ trotz Sperre springt.)
2. **Bewegen bei offenem Menü** (Sticks + Trigger frei, z. B. weiterfahren): an (Vorschlag) oder alles sperren?
3. NoClip: **RT = vor** und **R1/L1 = hoch/runter** dazu ok? Boost **halten** oder **umschalten**?
4. Fahrzeug-Boost-Taste: **↓ halten + R1** (ohne Hupe) oder **L3** (hupt mit)?
5. Menü **links** (Vorschlag) oder rechts?
6. Welches Steuerschema nutzt du im Spiel: Default, Classic oder Left-Handed? (Tabelle gilt für Default.)
7. Akzentfarbe Koralle ok, oder lieber Türkis (64,200,220)?
