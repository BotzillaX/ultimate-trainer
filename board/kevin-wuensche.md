# Kevins Wünsche (Besitzer: Hauptagent) – Status: fertig

## Pflicht
- **NoClip** bleibt: Aktivierung **4× Steuerkreuz unten** (Pad). Im Flug: **B / Kreis = Boost**, **LT / L2 halten = rückwärts**, **Steuerkreuz links/rechts = Tempo**.
- **Fahrzeug-Boost** bleibt (Taste einstellbar: `veh.boostkey`, Tempo `veh.boostspeed`).
- Alles nativ bedienbar mit **PS5-Pad, Xbox-Pad und Tastatur**.
- Gute Einteilung (Kategorien), gutes Design.
- **Unseren alten Code NICHT übernehmen** – NoClip/Boost auf Basis besserer, belegter Umsetzungen neu.

## Bekannte Fehler des alten Trainers (trainer.asi, 06.12., 1 055 232 Byte)
- NoClip stürzt öfter ab; **höheres NoClip-Tempo → Absturz** (Kevin 08.12.).
- NoClip zu Fuß: 4 Abstürze am 01.12. (Zugriffsverletzung in Spielcode, Ursache unbewiesen, [Vermutung] HEAP_TWIN) → im alten Trainer zu Fuß gesperrt.
- Quellcode des alten Trainers nicht gefunden (Commit e817506 in keinem lokalen Repo). Basis vermutlich VIctoryTrainer auf ScriptHook VI (`D:\VIctory-untrusted\mods-20261129\VIctoryTrainer`, `scripthook-vi`).

## Vorhandenes Wissen
- `D:\VIctory-analysis\trainer-rea\befunde.md` (55 Natives), `el1xr-abgleich.md` (El1xr: nur 7/69 Features im Spiel bestätigt).
- Weitere bekannte Quellen: El1xr, vMenu (NoClip), Menyoo.
- Alte Einstellungsnamen: tp.noclip, tp.noclipspeed, veh.boost, veh.boostkey, veh.boostspeed, settings.noclipfoot.

## Plattform
GTA VI (Xbox-Series-Build) auf PC über larp (larpcity/larp) + ScriptHook VI (hosted start). Trainer = .asi in `D:\VIctory-scripthook\shvi\plugins\`.

## Kevins Erfahrungen mit dem alten Trainer (08.12., aus der Erinnerung)
- Fahrzeug-Boost: lief immer, keine Abstürze → Verfahren beibehalten.
- Abstürze: Uhrzeit einfrieren, NoClip zu Fuß, NoClip bei hohem Tempo.
- Waffen spawnen klappte schlecht, die Waffenauswahl war schlecht → im neuen Trainer verbessern (Chiev TRAINER.md: Waffe geben braucht den Task-Aufruf des Hosts, ABI 1.9).
- Das meiste andere ist ungetestet.
