# TableIO

Sitzplatz- und Tischvergabe für eine Abendveranstaltung im Hotel (z. B. Silvester) –
als Desktop-Anwendung mit **C++20** und **Qt 6** für Windows und macOS.

Die Rezeption sieht Gästeliste, Tischplan und Details in einem Fenster. Ein zweites
Fenster für den Fernseher im Gästebereich zeigt denselben Plan, aber nur
„frei / nicht verfügbar“ – ohne Namen und Notizen.

![Mitarbeiteransicht](docs/screenshots/mainwindow-guest.png)

> Alle Daten in den Screenshots und in `samples/` sind erfunden.

## Funktionen

- **Gästeliste** mit Suche, Filtern (Platzierungsstatus, Bundesland, Tisch) und Sortierung
  nach jeder Spalte – auch nach Anzeigename, Gruppe und Bundesland (das Bundesland trägt das
  Personal von Hand im Gast-Dialog ein; Gäste ohne Angabe stehen beim Sortieren am Ende)
- **Tischplan** zum Anklicken; er passt sich der Fenstergröße an
- **Platzvergabe** in beide Richtungen:
  - Platz anklicken → „Gast zuweisen …“ → Gast wählen (mit Vorschlag für Nachbarplätze)
  - Gast wählen → „Plätze zuweisen …“ → für jede offene Person einen freien Stuhl anklicken;
    ein Klick auf einen eigenen Stuhl gibt ihn wieder frei, Esc beendet
- **Tischplan-Editor** („Tischplan bearbeiten“) mit Palette „Tischplan-Elemente“:
  - runde und eckige Tische, Tafeln sowie Räume, Raumnamen, Tanzflächen, Terrassen, Buffets,
    Tresen, Trennwände und Beschriftungen aus der Palette in den Plan ziehen
  - alles im Plan verschieben und löschen (Entf) – auch den mitgelieferten Plan;
    „Tischplan leeren …“ startet mit einem leeren Plan für ganz andere Räume
  - Raumelemente an der Ecke in der Größe ändern, per Doppelklick beschriften
  - Tische und Stühle umnummerieren, Tische drehen, Stühle hinzufügen
  - der Plan wird mit der Veranstaltung gespeichert; zusätzlich als Vorlage `.tableplan`
- **Platzhalter** mit interner Notiz („für Nachzügler freihalten“)
- **Import** der Protel-Liste „Im Haus“ (PDF) mit Vorschau, Korrektur und Gegenprobe über die Summenzeile
- **Serviceliste als PDF** (Strg+P): alle Gäste mit Tisch, Plätzen und dem Text fürs Namensschild,
  sortiert nach Tisch – wer noch keinen Platz hat, steht unten unter „Ohne Tisch“. Kopf, Spalten
  und Summenzeile sind wie bei der Protel-Liste aufgebaut (Beispiel: `samples/serviceliste-beispiel.pdf`)
- **TV-Ansicht** (Strg+T, Vollbild mit F11)
- **Speichern** als `.tableio`-Datei samt eigenem Tischplan, danach automatisches Speichern
  nach jeder Änderung

## Bauen

Voraussetzungen: CMake ≥ 3.25, Ninja, ein C++20-Compiler und [vcpkg](https://vcpkg.io).
Die Abhängigkeiten (Qt, Poppler) stehen in `vcpkg.json` und werden beim
ersten Konfigurieren automatisch gebaut – das dauert beim ersten Mal lange.

```bash
cmake --preset windows-mingw-debug
```

```bash
cmake --build --preset windows-mingw-debug
```

Die Presets erwarten die Umgebungsvariable `VCPKG_ROOT`. Rechnerspezifische Pfade
gehören in eine eigene `CMakeUserPresets.json` (wird nicht eingecheckt). In CLion
wählt man das Preset unter *Settings → Build, Execution, Deployment → CMake*.

## Tests

```bash
ctest --test-dir build/windows-mingw-debug --output-on-failure
```

Oder direkt `build/<preset>/tableio_tests` starten; ein Argument filtert nach
Testnamen (`tableio_tests parser`). Die Tests decken Modell, Speichern, PDF-Import,
Export, die Qt-Modelle, alle Dialoge und das Hauptfenster ab.

Drei Tests laufen nur, wenn eine Umgebungsvariable gesetzt ist:

| Variable | Wirkung |
| --- | --- |
| `TABLEIO_REAL_PDF` | prüft eine eigene Protel-Liste und gibt nur Kennzahlen aus (keine Namen) |
| `TABLEIO_SCREENSHOT_DIR` | schreibt Bilder aller Fenster mit Beispieldaten |
| `TABLEIO_DEMO_DIR` | schreibt eine Beispielveranstaltung samt Serviceliste und Tischplan-Vorlage |

## Aufbau

```
src/
  main.cpp            Einstiegspunkt
  model/              Fachlogik ohne Oberfläche
    Guest             ein Zimmer mit N Personen
    FloorPlan         Räume, Tische und Stühle mit Position und Nummer (Layout)
    Event             Veranstaltung: Gäste + Tischplan + Belegung + alle Regeln
    ElementTemplate   die Bausteine der Editor-Palette
  io/                 Dateien lesen und schreiben
    FloorPlanStorage  Tischplan ↔ JSON (.tableplan, eingebauter Standardplan)
    EventStorage      .tableio (JSON)
    PdfTextExtractor  PDF → Textzeilen (einzige Stelle mit Poppler)
    InhouseListParser Textzeilen → Protel-Einträge
    ServiceList       Inhalt der Serviceliste (nach Tisch sortiert)
    ServiceListPdf    Serviceliste → PDF im Stil der Protel-Listen (QPdfWriter)
  ui/                 Fenster, Dialoge, Qt-Modelle und die .ui-Dateien
    FloorPlanScene    Tischplan als QGraphicsScene (Mitarbeiter- und TV-Modus, Editor)
    FloorPlanItems    Grafikelemente für Räume, Tische und Stühle
    FloorPlanPalette  Palette des Editors (Drag & Drop in die FloorPlanView)
resources/            Standard-Tischplan (wird einkompiliert)
tests/                Tests mit eigenem Mini-Framework (TestFramework.h)
tools/                Generatoren für Standard-Tischplan und Beispiel-PDF
samples/              erfundene Protel-Liste zum Ausprobieren
```

Die Abhängigkeiten zeigen nur in eine Richtung: `ui` → `io` → `model`.

- **`Event` ist die einzige Stelle, an der sich Daten ändern.** Es setzt die Regeln durch
  (ein Platz hat höchstens einen Gast, ein Zimmer höchstens so viele Plätze wie Personen,
  ein umnummerierter Tisch nimmt seine Gäste mit) und meldet Änderungen über Signale.
  Beide Fenster hören darauf und können deshalb nie unterschiedliche Stände zeigen.
- **Dialoge ändern nichts selbst.** Sie prüfen Eingaben und geben ein Ergebnis zurück;
  das Hauptfenster wendet es auf `Event` an. Dadurch sind sie einzeln testbar.
- **Der Tischplan sind Daten, keine Oberfläche.** `FloorPlanScene` baut die Grafik aus dem
  `FloorPlan`-Modell; Änderungen im Editor gehen über `Event` und werden mit der
  Veranstaltung gespeichert.

### Standard-Tischplan neu erzeugen

Der Plan, mit dem eine neue Veranstaltung startet, ist ein erfundenes Beispiel. Tische und
Stuhlnummern stehen in `tools/gen_default_floorplan.py`:

```bash
python tools/gen_default_floorplan.py resources/default-floorplan.json
```

Für einzelne Veranstaltungen ist das nicht nötig – dafür gibt es den Editor in der App.

### Beispiel-PDF neu erzeugen

```bash
build/<preset>/make_sample_pdf samples/inhouse-sample.pdf
```

## Datenschutz

Die Anwendung verarbeitet Namen von Hotelgästen. Echte Listen, Exporte und gespeicherte
Veranstaltungen gehören nicht ins Repository – `.gitignore` schließt `*.pdf`, `*.xlsx`
und `*.tableio` außerhalb von `samples/` aus – also auch exportierte Servicelisten. Gespeichert wird nur lokal, es gibt keine
Netzwerkverbindung.

## Lizenz

MIT, siehe [LICENSE](LICENSE). Qt wird dynamisch gelinkt und steht unter der LGPLv3.
