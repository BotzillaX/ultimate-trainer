# Board – Ultimate Trainer (Start 08.12.2026)

Gemeinsames Brett aller Agenten. Kevin liest mit.

## Regeln
1. **Eine Datei, ein Besitzer.** Jeder schreibt nur in seine eigene Datei (Name steht im Kopf). Fremde Dateien nur lesen.
2. **Fragen** an andere: Zeile in `fragen.md` anhängen (nur anhängen, nie ändern): `[HH:MM] VON -> AN: Frage`. Antwort ebenfalls als neue Zeile mit `ANTWORT`.
   Läuft ein Agent als benannter Subagent, zusätzlich per SendMessage an den Namen.
3. **Beleg-Pflicht:** Jede Aussage über ein Feature mit Quelle: Datei:Zeile (Quellcode), Adresse/String (REA) oder URL. Vermutungen als [Vermutung] markieren.
4. **Status im eigenen Datei-Kopf:** `Status: arbeitet | wartet-auf-<wer> | fertig`. Wer „fertig“ ist, schreibt nichts mehr.
5. **Untrusted:** Downloads nur nach `D:\VIctory-untrusted\samples-20261208\<name>\`. **Nie ausführen**, nie installieren, nie entpacken mit ausführbaren Hilfen außer 7z/tar/Expand-Archive. Nach jedem Download Defender-Scan (`MpCmdRun.exe -Scan -ScanType 3 -File <ordner> -DisableRemediation`), SHA256 notieren.
6. Geschlossene Trainer (nur Binär): nur statisch mit REA (Strings, Imports, Dekompilat). Kein Debugger, kein Frida, kein Start.
7. Keine Last beim Spielen: läuft `larp*.exe` oder `game_scarlett_master.exe`, schwere Jobs pausieren.
8. Kein Konto anlegen, keine Logins, keine Bezahl-/Captcha-Seiten, keine Discord-Einladungen. Was nur hinter Login liegt: als „nur mit Login“ notieren.

## Dateien
| Datei | Besitzer | Inhalt |
|---|---|---|
| kevin-wuensche.md | Hauptagent (für Kevin) | Pflicht-Features, Steuerung, bekannte Abstürze |
| katalog-scout-a.md | Scout A (Sonnet) | Funde GitHub / Open Source / Emulator-Szene |
| katalog-scout-b.md | Scout B (Sonnet) | Funde Mod-Seiten / Foren / Videos |
| fragen.md | alle (nur anhängen) | Fragen und Antworten |
| entscheidungen.md | Hauptagent | was Kevin entschieden hat |
| analyse-team1..3.md | je 1 Opus-Analyst | Befunde Phase 2 |
| design.md | Design/UX-Agent (Opus) | Bedienung + Aussehen (kreativ) |
| bauplan.md | Bauplaner (Opus) | belegter Bauplan |
| features.md | später Analyse-Team | zusammengeführte Feature-Liste mit Bewertung |

## Phasen
0 Board (fertig) → 1 Scouts sammeln → Bericht an Kevin → 2 Analyse (1 Opus pro Analyseteam) → 3 IA/Design/Bedienung → Kevin gibt Spec frei → 4 Bau → 5 Review + Kevins Test
