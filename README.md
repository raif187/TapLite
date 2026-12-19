# TapLite v1.3

Portable Win32-Anwendung (C++, x64) zur Simulation logischer Klickfolgen für **autorisierte lokale UI-Tests**.
Release: `Release\TapLite.exe` – keine Installation, keine Adminrechte, keine Netzwerk-/Telemetriefunktionen, keine Konfigurationsdateien.

## Download
Die fertige `TapLite.exe` (Windows 10/11, 64 Bit) liegt unter [Releases](../../releases/latest). Keine Installation nötig. Die Datei ist nicht signiert: Meldet Windows „Der Computer wurde durch Windows geschützt“, geht es über **Weitere Informationen → Trotzdem ausführen**. Nur auf eigenen oder ausdrücklich freigegebenen Oberflächen verwenden.

Lizenz: [MIT](LICENSE)

## Bedienung
- Beim Start Testbereich mit gedrückter Maustaste aufziehen (Esc = abbrechen). „Neu wählen“ wiederholt die Auswahl (Simulation pausiert/stoppt dabei).
- Finger-Modus 1–4 = 1–4 **logische Klickfolgen**, gleichmäßig verschachtelt. Es wird **kein echtes Multi-Touch** erzeugt (ein Cursor, Linksklicks via `SendInput`).
- Tempo 1–30 Klicks/s **je Folge** (Gesamtrate = Folgen × Tempo, max. 120/s).
- Profile: **Manuell** (festes Tempo), **Zufall** (Tempo schwankt), **Empfohlen** und **Maximum** (nur im Browser-Testmodus).
- **Zufall:** Min und Max (1–30 /s je Folge) mit den zwei Griffen am Regler setzen. Ein zufälliges Tempo aus dem Bereich gilt 5–10 s, dann wird neu gewürfelt (auch sofort bei Start oder Bereichsänderung). F5/F6 und Pfeiltasten verschieben den ganzen Bereich um 1.
- **Klickpause** (Schalter, Standard aus): nach X Klicks (alle Folgen zusammen, 1–100000) X Sekunden Pause (1–3600), wiederholt bis zum Stopp. Status zeigt „Pause“ mit Countdown; F8/F9, Mausbewegung und Zielfenster-Prüfung wirken auch in der Pause. Die Felder sind im Lauf gesperrt.
- F8 Start/Stopp · F9 Not-Aus (global). Nur während des Betriebs zusätzlich global: F5/F6 Tempo −/+, F7 Modus weiter.
- Tasten 1–4 / Pfeile im TapLite-Fenster: Modus/Tempo (wenn TapLite den Fokus hat).

## Sicherheitsmerkmale
- Klicks nur an zufälligen Punkten **innerhalb** des Bereichs; vor jedem Klick wird geprüft: Zielfenster existiert, sichtbar, nicht minimiert, Position/Größe unverändert, Klickpunkt gehört (Root-Fenster) zum Zielfenster.
- Start verweigert bei: Desktop/Taskleiste, eigenem Fenster, Bereich nicht vollständig im Zielfenster, Ecken verdeckt.
- Stopp bei: Zielverlust/-änderung/-verdeckung, Anzeigeänderung (`WM_DISPLAYCHANGE`), manueller Mausbewegung (>4 px vom letzten simulierten Punkt), F9, Schließen. Cursor wird danach zurückgesetzt.
- Keine Funktionen zur Umgehung von Bot-Erkennung oder Manipulation externer Metriken.

## Build
Voraussetzung: llvm-mingw (UCRT, x86_64) unter `toolchain\llvm-mingw-20261202-ucrt-x86_64` (Download: github.com/mstorsjo/llvm-mingw/releases, entpacken, keine Installation).

```
build.cmd
```
Ausgabe: `Release\TapLite.exe`. Flags: `-Os -flto -static -mwindows -municode -fno-exceptions -fno-rtti -s`. Quellen: `src\taplite.cpp`, `src\zufall.h` (Zufallstempo), `taplite.rc`, `taplite.manifest` (PerMonitorV2-DPI, asInvoker).
Tests: `tests\testsurface.cpp` (lokale Testfläche) und `tests\run-tests.ps1`, `tests\run-tests2.ps1` (PowerShell, steuern Maus/Tastatur real – während des Laufs Maus nicht bewegen).

## Kurz-Audit v1.3 (19.12.2026, oberflächlich)
- Standalone: eine einzelne EXE (34.816 Byte, x64); kopiert in einen leeren Ordner gestartet, Fenster erschien, keine Zusatzdateien. Importiert nur Windows-Bibliotheken (user32, gdi32, dwmapi, kernel32, UCRT).
- Importtabelle ohne Netzwerk-, Registry- oder Datei-Funktionen; läuft ohne Adminrechte (`asInvoker`); ASLR und DEP aktiv.
- Nicht signiert: Beim Empfänger kann Windows SmartScreen oder ein Virenscanner warnen.
- Nicht geprüft: Windows 10, ARM, anderer PC, externe Sicherheitsprüfung.
- SHA-256: `AACB4F9894C8399EB79EEA54737B8D862B9776DD93A9F70EB3C59396988BB13E`

## Stand v1.3 (19.12.2026)
- Klickpause: `tests\ui_test.cpp` (Schalter, Felder, Wartedauer, Stopp in der Pause) und `tests\zufall_test.cpp` bestanden, Build ohne Warnungen (EXE 34.816 Byte), Fensterbild geprüft. **Nicht geprüft:** echter Klicklauf mit Pause, Eintippen in die Felder von Hand.

## Stand v1.2 (19.12.2026)
- `tests\zufall_test.cpp` (Zufallslogik) und `tests\ui_test.cpp` (Regler, F5/F6, Profile, Würfeln im Worker; ohne Maus und Klicks) bestanden; Build ohne Warnungen; Fensterbild offscreen geprüft.
- **Nicht geprüft:** echter Klicklauf mit Zufallstempo, Bedienung per Maus am sichtbaren Fenster, andere DPI-Stufen. Messwerte und Testbericht unten stammen von v1.0.

## Messwerte v1.0 (gemessen am 15.12.2026, Windows 11 Pro, 24 logische Kerne)
| Größe | Wert | Ziel |
|---|---|---|
| EXE-Größe | 29.184 Byte (28,5 KB) | < 500 KB ✔ |
| Programmstart bis Fenster sichtbar | 37–56 ms (3 Läufe: 37/40/56) | < 1 s ✔ |
| CPU im Leerlauf (10 s) | 0,000 % | minimal ✔ |
| CPU bei 120 Klicks/s (8 s) | 0,07 % (Gesamt-CPU) | – |
| RAM Working Set | 13,1–13,2 MB (davon privat 2,0 MB) | < 15 MB ✔ |
| DLL-Abhängigkeiten | nur Windows-Systemdateien (user32, gdi32, dwmapi, kernel32, UCRT api-sets) | keine Zusatz-Runtime ✔ |

## Testbericht (automatisiert, gegen lokale Testfläche `build\testsurface.exe`)
Bestanden:
- Bereichsauswahl per Maus-Drag und sichere Bereichsbegrenzung: 571 Klicks, Testflächen-Koordinaten x 101–398, y 100–299 bei Bereich 100–400 / 100–300 (DPI-unaware-Fehler der ersten Testfläche behoben, danach mit Manifest).
- Finger-Modi 1/2/3/4 bei 10/s je Folge, live umgeschaltet per F7: gemessen 10,0 / 20,0 / 29,9 / 39,9 Klicks/s (Soll 10/20/30/40).
- Frequenzgenauigkeit und Live-Änderung 10→20/s (F6): 19,9/s. Maximalrate 4×30: 120,0/s.
- F9 Not-Aus: 0 Klicks nach Auslösung. F8 Start/Stopp.
- Zielfenster verschoben → automatischer Stopp (0 Klicks danach).
- Manuelle Mausbewegung → Stopp.
- Schließen während des Betriebs: Prozess nach 13 ms beendet, 0 Klicks danach (Thread sauber beendet).
- Leerlauf-/Betriebs-CPU, RAM, Startzeit, EXE-Größe (siehe oben).

Nicht durchgeführt / nicht verifiziert:
- **Multi-Monitor und gemischte DPI**: nur ein Testsystem/ein Monitor; Code verwendet virtuelle Desktop-Koordinaten und PerMonitorV2, aber nicht praktisch geprüft.
- Neu-Auswahl **während** laufender Simulation (Code stoppt vor der Auswahl; nicht automatisiert getestet, da die Maus während des Betriebs belegt ist).
- Verdeckungs-Stopp (anderes Fenster über dem Ziel) und Anzeigewechsel-Stopp nur per Code-Review, nicht getestet.
- Tests mit Windows-Skalierungen ≠ Testsystem, Windows 10 (nur Windows 11 verfügbar).
- Eine formale externe Sicherheitsprüfung (Security-Guidance-Plugin / Subagenten) wurde nicht durchgeführt; es erfolgte nur eigene Durchsicht.

## Einschränkungen
- Kein echtes Multi-Touch; ein einziger Mauszeiger.
- Während des Betriebs ist die Maus belegt: Stoppen/Ändern per Maus nur nach Mausbewegung (löst Stopp aus) – im Betrieb F8/F9/F5–F7 nutzen. F5–F7 sind nur während des Betriebs global belegt (Konflikt z. B. mit F5-Reload im Zielbrowser).
- Popups/Menüs des Zielfensters (eigene Root-Fenster) lösen den Sicherheitsstopp aus.
- Erhöhte (Admin-)Zielfenster erhalten wegen UIPI keine simulierten Eingaben.
- Der Rahmen ist ein 2-px-Mint-Overlay knapp außerhalb des Bereichs (Win32/GDI, keine Anti-Aliasing-Rundung).
- Auswahl wird nicht gespeichert; nach der Neu-Auswahl ist die Simulation gestoppt (START/F8 nötig).
- `toolchain\` (ca. 717 MB entpackt) wird für den Build benötigt, nicht zur Ausführung.

