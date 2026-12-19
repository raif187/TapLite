# Zufallstempo (freigegeben am 19.12.2026)

**Ziel:** Das Klicktempo schwankt innerhalb eines vom Nutzer angegebenen Bereichs.
Vorbild: `zufall/zufallspunkte.html`.

**Verhalten**
- Neues Profil „Zufall“, ohne Browser-Testmodus nutzbar. Reihenfolge: Manuell, Zufall, Empfohlen, Maximum.
- Min/Max je Folge, 1–30 /s, Regler mit zwei Griffen; Min ist nie größer als Max.
- Ganzzahliges Tempo, gleichverteilt, 5–10 s gehalten; beim Start und bei Bereichsänderung sofort neu.
- „Theoretisch“ zeigt das aktuelle Gesamttempo.
- F5/F6 verschieben im Zufallsmodus den ganzen Bereich um 1 (Breite bleibt erhalten).
- Alle Stopp-Bedingungen bleiben unverändert.

**Ansätze**
1. Tempo 5–10 s halten (gewählt): ablesbar, einfach, wie in der HTML-Vorlage.
2. Neues Tempo je Klick: zittrig, kaum ablesbar.
3. Gleitender Übergang: weicher, mehr Code, schwerer prüfbar.

**Nicht-Ziele:** Keine Änderung an Zielprüfung, Klickposition oder Maximalrate; keine Speicherung.
