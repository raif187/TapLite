# Zufallstempo – Umsetzungsplan

Spec: `docs/superpowers/specs/2026-12-19-zufallstempo-design.md` (Ausführung direkt in der Sitzung, kein Git)

1. `src/zufall.h`: reine Logik (`TempoRange`, `SetLo/SetHi/Shift`, `TempoRoller::Update`), Test zuerst in `tests/zufall_test.cpp`.
2. `src/taplite.cpp`: Profile Manuell/Zufall/Empfohlen/Maximum, Doppelregler, F5/F6 und Pfeile, Worker würfelt, Anzeige.
3. Test bindet `taplite.cpp` ein: Bedienlogik und Offscreen-Bild des Fensters; `build.cmd`.
4. README aktualisieren.

Randfälle: Min = Max; Griffe übereinander; Verschieben am Rand 1/30; Bereichsänderung im Betrieb; Browser-Testmodus aus bei aktivem Zufall (bleibt aktiv).
