# TableIO

Sitzplatz- und Tischvergabe für eine Abendveranstaltung im Hotel (z. B. Silvester) –
als Desktop-Anwendung mit **C++20** und **Qt 6** für Windows und macOS.

Die Rezeption sieht Gästeliste, Tischplan und Details in einem Fenster. Ein zweites
Fenster für den Fernseher im Gästebereich zeigt denselben Plan, aber nur
„frei / nicht verfügbar“ – ohne Namen und Notizen.

![Mitarbeiteransicht](docs/screenshots/mainwindow-guest.png)

> Alle Daten in den Screenshots sind erfunden.

## Funktionen

- **Gästeliste** mit Suche, Filtern (Platzierungsstatus, Bundesland, Tisch) und Sortierung
  nach jeder Spalte – auch nach Anzeigename, Gruppe und Bundesland (das Bundesland trägt das
  Personal von Hand im Gast-Dialog ein; Gäste ohne Angabe stehen beim Sortieren am Ende)
- **Symbole anheften** wie die Tags auf dem Mac, z. B. einen gelben Stern für VIPs: Rechtsklick auf
  den Gast, im Detailbereich oder im Gast-Dialog. Zehn Symbole in sieben Farben, auch mehrere pro
  Gast; nach der Spalte „Symbole“ lässt sich sortieren. Die Symbole sind nur für das Personal – in
  der TV-Ansicht und auf der Serviceliste erscheinen sie nicht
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
  sortiert nach Zimmernummer, also Haus für Haus – wer noch keinen Platz hat, steht unten unter
  „Ohne Tisch“. Kopf, Spalten und Summenzeile sind wie bei der Protel-Liste aufgebaut
- **TV-Ansicht** (Strg+T, Vollbild mit F11)
- **Hinweis auf neue Versionen** unten rechts im Fenster: Ein Klick auf „Version … herunterladen“ lädt
  den Installer bzw. das DMG im Browser. Kein Dialog, der bei der Arbeit stört
- **Speichern** als `.tableio`-Datei samt eigenem Tischplan, danach automatisches Speichern
  nach jeder Änderung. Dateien älterer Versionen lassen sich weiterhin öffnen

![Hinweis auf eine neue Version](docs/screenshots/update-available.png)

## Herunterladen

Bei jedem Push baut GitHub Actions ([`.github/workflows/build.yml`](.github/workflows/build.yml))
TableIO für **Windows (x64)** und **macOS (Apple Silicon)**, lässt alle Tests laufen und stellt
diese Dateien bereit:

| Datei | Wofür |
| --- | --- |
| `TableIO-1.1.0-Windows-x64-Setup.exe` | Windows: Installer mit Startmenü-Eintrag und Deinstallation |
| `TableIO-1.1.0-Windows-x64.zip` | Windows ohne Installation: entpacken und `TableIO.exe` starten |
| `TableIO-1.1.0-macOS-arm64.dmg` | macOS mit Apple Silicon |

- nach jedem Lauf auf seiner Seite unter *Actions* → *Artifacts*
- bei einem Tag wie `v1.1.0` zusätzlich als [Release](https://github.com/Lunoro/TableIO/releases/latest)

Windows: Setup starten. Es installiert nur für den angemeldeten Benutzer und braucht keine
Administratorrechte. Ein neueres Setup ersetzt die vorhandene Version. Der Installer ist nicht
signiert; Windows warnt deshalb („Weitere Informationen“ → „Trotzdem ausführen“).
macOS: DMG öffnen und TableIO in den Programme-Ordner ziehen. Die App ist nicht von Apple
beglaubigt; beim ersten Start deshalb per Rechtsklick → „Öffnen“ zulassen.

### Eine neue Version veröffentlichen

1. Versionsnummer in `CMakeLists.txt` (`VERSION`) und `vcpkg.json` erhöhen, auf `master` pushen
2. Einen Tag mit derselben Nummer pushen: `git tag v1.2.0`, dann `git push origin v1.2.0`

GitHub Actions baut daraus das Release. Installierte Programme fragen beim Start und danach alle
sechs Stunden nach dem neuesten Release und bieten es unten rechts an. Passen Tag und
Versionsnummer nicht zusammen, bricht der Lauf ab.

## Bauen

Voraussetzungen: CMake ≥ 3.25 und Ninja. Alles Weitere steckt in den Presets
([`CMakePresets.json`](CMakePresets.json)); ein Workflow-Preset konfiguriert, baut, testet und
packt in einem Schritt.

| Plattform | Qt und Poppler kommen von | Ein Befehl für alles |
| --- | --- | --- |
| Windows, MinGW (z. B. aus CLion) | vcpkg | `cmake --workflow --preset windows-mingw-release` |
| Windows, Visual Studio | vcpkg | `cmake --workflow --preset windows-msvc-release` |
| macOS, Apple Silicon | Homebrew | `cmake --workflow --preset macos-release` |
| macOS, Apple Silicon | vcpkg | `cmake --workflow --preset macos-vcpkg-release` |

**vcpkg:** Die Umgebungsvariable `VCPKG_ROOT` muss auf vcpkg zeigen. Qt und Poppler werden beim
ersten Konfigurieren gebaut (siehe `vcpkg.json`) – das dauert beim ersten Mal lange.
Rechnerspezifische Pfade gehören in eine eigene `CMakeUserPresets.json` (wird nicht eingecheckt).

**macOS mit Homebrew:**

```bash
brew install qt poppler pkgconf ninja
```

```bash
cmake --workflow --preset macos-release
```

**Visual Studio:** in der „x64 Native Tools Command Prompt“ bauen, damit der Compiler gefunden wird.

**CLion:** unter *Settings → Build, Execution, Deployment → CMake* das passende Preset-Profil
aktivieren (unter Windows z. B. `windows-mingw-debug`) und das Profil „Debug“ deaktivieren.

Die Programme liegen danach in `build/<preset>/bin/` (auf dem Mac als `TableIO.app`) und starten
von dort auch per Doppelklick. `cmake --install build/<preset>` stellt eine eigenständige Version in
`build/<preset>/install/` zusammen, `cpack --preset <preset>` das ZIP bzw. DMG in
`build/<preset>/package/`. Den Windows-Installer erzeugt `cpack` nur, wenn beim Konfigurieren
[Inno Setup](https://jrsoftware.org/isinfo.php) (ab 6.3) gefunden wurde.

## Tests

```bash
ctest --preset windows-mingw-debug
```

Oder direkt `build/<preset>/bin/tableio_tests` starten; ein Argument filtert nach
Testnamen (`tableio_tests parser`). Die Tests decken Modell, Speichern, PDF-Import,
Serviceliste, die Qt-Modelle, alle Dialoge, den Editor und das Hauptfenster ab. Ihre
Eingabe – eine erfundene Protel-Liste – erzeugt der Build selbst mit `tools/make_sample_pdf`
(unter `build/<preset>/tests/samples/`); das Repository braucht keine Testdateien.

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
    Badge             Symbole und Farben, die man an Gäste heften kann
    FloorPlan         Räume, Tische und Stühle mit Position und Nummer (Layout)
    Event             Veranstaltung: Gäste + Tischplan + Belegung + alle Regeln
    ElementTemplate   die Bausteine der Editor-Palette
  io/                 Dateien lesen und schreiben
    FloorPlanStorage  Tischplan ↔ JSON (.tableplan, eingebauter Standardplan)
    EventStorage      .tableio (JSON)
    PdfTextExtractor  PDF → Textzeilen (einzige Stelle mit Poppler)
    InhouseListParser Textzeilen → Protel-Einträge
    ServiceList       Inhalt der Serviceliste (nach Zimmer sortiert)
    ServiceListPdf    Serviceliste → PDF im Stil der Protel-Listen (QPdfWriter)
    UpdateChecker     fragt GitHub nach dem neuesten Release
  ui/                 Fenster, Dialoge, Qt-Modelle und die .ui-Dateien
    FloorPlanScene    Tischplan als QGraphicsScene (Mitarbeiter- und TV-Modus, Editor)
    FloorPlanItems    Grafikelemente für Räume, Tische und Stühle
    FloorPlanPalette  Palette des Editors (Drag & Drop in die FloorPlanView)
    BadgeMenu         Auswahl der Symbole; BadgeButton öffnet sie, BadgeIcon zeichnet sie
    SelectedRowDelegate  markierte Zeile in Tabellen und Listen als durchgehender Balken
resources/            Standard-Tischplan (wird einkompiliert)
tests/                Tests mit eigenem Mini-Framework (TestFramework.h)
tools/                Generatoren für Standard-Tischplan und Beispiel-PDF
cmake/                CMake-Module
  TableIODependencies     Qt und Poppler finden (vcpkg oder Homebrew/pkg-config)
  TableIOCompilerOptions  Warnungen und UTF-8 für den eigenen Code
  TableIORuntime          Qt-Plugins neben die Programme im Build-Ordner kopieren
  TableIOPackaging        Installation, macdeployqt, Installer/ZIP/DMG mit CPack
.github/workflows/    GitHub Action: Windows- und macOS-Version bauen, testen, bereitstellen
```

Jeder Ordner mit Code hat eine eigene, kurze `CMakeLists.txt`; die oberste bindet sie nur
noch zusammen.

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

### Beispiel-PDF zum Ausprobieren

Eine erfundene Protel-Liste für den Import liegt nach dem Bauen unter
`build/<preset>/tests/samples/inhouse-sample.pdf`. Von Hand erzeugen:

```bash
build/<preset>/bin/make_sample_pdf inhouse-sample.pdf
```

## Datenschutz

Die Anwendung verarbeitet Namen von Hotelgästen. Echte Listen, Exporte und gespeicherte
Veranstaltungen gehören nicht ins Repository – `.gitignore` schließt `*.pdf`, `*.tableio`
und den Ordner `samples/` aus, also auch exportierte Servicelisten. Gespeichert wird nur lokal.

Die einzige Netzwerkverbindung ist die Frage nach dem neuesten Release an `api.github.com`. Dabei
werden keine Daten aus dem Programm übertragen; GitHub sieht wie bei jedem Seitenaufruf die IP-Adresse.

## Lizenz

Der Quellcode von TableIO steht unter der MIT-Lizenz, siehe [LICENSE](LICENSE).

Die fertigen Programme enthalten außerdem Bibliotheken mit eigenen Lizenzen: Qt wird dynamisch
gelinkt und steht unter der LGPLv3, [Poppler](https://poppler.freedesktop.org) (PDF-Import) unter
der GPL. Installer, ZIP und DMG dürfen deshalb nur zu den Bedingungen der GPL weitergegeben
werden; der Quellcode dazu ist dieses Repository.
