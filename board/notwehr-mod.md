# Notwehr-Mod – Vorbereitung (10.12.2026)

Stand 10.12. mittags: Code in src/f_notwehr.cpp (Toggle player.notwehr, Status E, Standard aus), einzeln kompiliert.
Nicht gelinkt, nicht installiert, Spiel nicht angefasst.

## Kevins Regeln (10.12.)

| Situation | Ergebnis |
|---|---|
| Passant schubst/schlägt **zuerst** (auch Schubsen ohne Schaden) | Notwehr: kein Stern |
| Kevin schlägt zuerst, Passant wehrt sich | normaler Stern (keine Änderung) |
| Provozieren mit Worten | egal, zählt nicht als Angriff |
| Angreifer nur Fäuste oder rammt mit Auto | Kevin darf Fäuste/Nahkampfwaffe (z. B. Schlagstock); Schusswaffe → normaler Stern |
| Angreifer zieht **irgendeine Waffe** (auch Messer) | Kevin darf auch schießen/töten |
| Polizei beteiligt | keine Änderung |
| Angreifer flieht | später |

## Vorbild

- GTA V „Self-defense 1.2“ (https://vi.gta5-mods.com/scripts/self-defence): Gegenwehr ohne Stern, nicht bei Polizei,
  nicht gegen Fliehende. Für GTA VI gibt es nichts Fertiges (GitHub-Suche 10.12.).
- Die Logik „wer zuerst“ ist darum **[eigene Lösung]**, zusammengesetzt aus belegten Bausteinen unten.

## Bausteine (alle im SHVI-SDK bfb9a3e vorhanden: sdk/include/shvi/natives_full.hpp)

| Zweck | Spielbefehl | Beleg |
|---|---|---|
| Stern lesen/löschen | GET_PLAYER_WANTED_LEVEL, CLEAR_PLAYER_WANTED_LEVEL | **im Spiel bestätigt** bei uns (f_player.cpp:186-260, Status B) |
| Fahndung sicher beenden | SET_MAX_WANTED_LEVEL(0) + CLEAR, danach Cap zurück | im Spiel: unser player.neverwanted (B); VCPDFR game.cpp:623; Kerosene KNOWN-LIMITS: „Clear während Verfolgung nimmt evtl. nur einen Stern, Never Wanted beendet es“ |
| Leute in der Nähe | GET_PED_NEARBY_PEDS | Kerosene game.cpp:24/695/745, VCPDFR game.cpp:42/554 |
| Kämpft Passant gegen mich | IS_PED_IN_COMBAT(ped, ich) | Kerosene selftest.cpp:96 („A fights B“), visuals.cpp:338 – **flackert**, Kerosene hält 4 s nach |
| Wer hat wen verletzt | HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(opfer, täter, TRUE, FALSE) + CLEAR_ENTITY_LAST_DAMAGE_ENTITY | Kerosene engine_vicehook.cpp:125-126, VCPDFR game.cpp:388 |
| Nahkampf-Ziel | GET_MELEE_TARGET_FOR_PED, IS_PED_IN_MELEE_COMBAT | NativeDB modpapi „corroborated“, von keinem Mod im Spiel genutzt → **erst messen** |
| Schubsen erkennen | IS_PED_RAGDOLL(ich) + Nahkampf-Ziel | Kerosene nutzt IS_PED_RAGDOLL (player.cpp:135); ob Schubsen Ragdoll/Melee auslöst: **unbekannt, messen** |
| Waffe des Angreifers / meine | GET_CURRENT_PED_WEAPON, IS_PED_ARMED(ped, flags) | Kerosene weapons.cpp:124; El1xr nutzt IS_PED_ARMED. Flag-Werte (V: 1 Nahkampf, 4 Schusswaffe) für VI **unbestätigt** |
| Polizist erkennen | GET_PED_RELATIONSHIP_GROUP_HASH == 0xA49E591C (COP) | Kerosene research/bodyguards/POLICE.md: im Spiel gelesen (SWAT in COP-Gruppe, 06.12.) |
| Woher der Stern kam (nur Log) | IS_LAW_INCIDENT_ACTIVE, _GET_CRIME_DISPATCH_TYPE_FOR_PLAYER | Kerosene research/relationships/NOTES.md: die Spiel-Skripte rufen sie ständig |

**Nicht benutzen:**
- IS_PED_DEAD_OR_DYING / IS_PED_FATALLY_INJURED pro Bild auf alle Passanten (hängte bei Kerosene das Spiel, engine_vicehook.cpp:140-141).
- SUPPRESS_CRIME_THIS_FRAME (Verbrechens-IDs in VI unbekannt, Signatur anders als V).
- Wanted-Speicher-Flag direkt (El1xr r33: Spiel setzt es zurück).

## Ablauf (Entwurf)

Alle 250 ms, nur Passanten im Umkreis ~25 m, Polizei (COP-Gruppe) übersprungen:
1. **Erster Angriff je Paar merken:** für jeden Passanten den Zeitpunkt, an dem er zuerst feindlich wurde
   (in Kampf gegen mich / Nahkampf-Ziel = ich / hat mich verletzt / ich ragdoll neben ihm), und den Zeitpunkt,
   an dem *ich* ihn zuerst verletzt/angegriffen habe. Wer früher war, ist der Angreifer.
2. **Notwehr offen**, wenn der Passant zuerst war. Waffenstufe merken: Fäuste/Auto → nur Nahkampf erlaubt;
   irgendeine Waffe gezogen → alles erlaubt.
3. **Stern kommt** (Level 0 → >0) während Notwehr offen ist und meine Waffe zur Stufe passt
   → SET_MAX_WANTED_LEVEL(0) + CLEAR, nach Kampfende Cap zurück (Muster wie neverwanted).
4. Ist Polizei schon beteiligt oder hatte ich vorher schon Sterne → nichts tun.
5. Notwehr schließt: Angreifer tot/weg/> 40 m oder 10 s ohne Kampf. (Fliehen-Regel später.)

Schalter: eigener Trainer-Punkt „Notwehr“, Standard **aus**, Status E (experimentell).

## Testplan (Kevin spielt normal, Beweis über Log)

Log-Zeilen pro Ereignis, z. B. `ut: notwehr ped=… zuerst=passant grund=melee|ragdoll|schaden waffe=faust stern 0->1 geloescht=ja`.

| Test | Erwartet | Ja/Nein |
|---|---|---|
| Passant pöbeln lassen, er schubst, ich schlage zurück | kein Stern | |
| Passant schlägt, ich schlage zurück | kein Stern | |
| Ich schlage zuerst | Stern bleibt | |
| Passant schlägt, ich schieße | Stern bleibt | |
| Passant zieht Messer/Waffe, ich schieße | kein Stern | |
| Polizist greift an | keine Änderung | |

Offene Messfragen (vor dem Bauen per Log klären): löst Schubsen Ragdoll oder Nahkampf-Ziel aus? Flackert
IS_PED_IN_COMBAT auch bei Faustkampf? Zählt Auto-Rammen als Schaden „durch den Fahrer“?

## Konflikt-Hinweis

Am 10.12. 10:43 hat eine andere Sitzung f_misc.cpp geändert. Code für die Notwehr erst nach Absprache mit dem
Hauptagenten, als neue Datei (z. B. f_notwehr.cpp), keine bestehenden IDs anfassen.
