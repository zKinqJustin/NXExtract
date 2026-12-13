# NXExtract

**Moderne Nintendo-Switch-1-Homebrew-Anwendung zum Extrahieren von RomFS und ExeFS aus deinen eigenen installierten Spielen.**

> **Hinweis:** NXExtract ist ein eigenständiges Open-Source-Projekt (GPL-3.0) und **kein** offizielles `nxdumptool`-Release. Es nutzt bewährte Switch-Dateisystem-, NCA-, RomFS- und ExeFS-Komponenten aus `nxdumptool` (DarkMatterCore) mit einer komplett neuen, fokussierten Oberfläche.

---

## Features

- **Direkter Start in die Spielebibliothek:** Kein vorgeschaltetes Hauptmenü – installierte Spiele erscheinen unmittelbar als moderne Kacheln mit Cover, Titelname, Version sowie `BASE`-, `UPD`- und `DLC`-Badges.
- **Unterstützte Inhaltsarten:**
  - **Base Game** (Basisversion)
  - **Update** (Patch / Spielupdate inkl. Patch-RomFS-Auflösung)
  - **DLCs** (einzelne Add-on-Inhalte inkl. optionaler DLC-Updates/`DataPatch` – einzeln oder mehrfach auswählbar)
  - **Komplett-Dump** (automatisch nacheinander: Base Game → Update → alle DLCs)
- **Flexible Dateisystem-Auswahl:** Nur RomFS, nur ExeFS oder RomFS & ExeFS gemeinsam.
- **Saubere, getrennte SD-Karten-Struktur unter `/NXExtract/`** inkl. `dump-info.json` pro extrahiertem Inhalt (ohne Schlüssel oder sensible Daten).
- **Sicher & robust:**
  - Vorab-Prüfung auf freien SD-Speicherplatz & Schreibfähigkeit
  - Atomares Staging (`.nxextract_tmp`) – bestehende Dumps werden niemals stillschweigend überschrieben oder bei Abbruch beschädigt
  - Bestätigungsdialog bei existierendem Zielordner (Neuen eindeutigen Ordner erstellen / Überschreiben / Abbrechen)
  - Kontrollierter Abbruch während laufender Extraktionen
  - Unterstützung für Dateien > 4 GiB auf FAT32-SD-Karten (Horizon ConcatenationFiles)
  - Unterstützung für Multi-Program-NCAs, LZ4-/ZBIC-komprimierte und Sparse-/Indirect-NCA-Layer
- **Moderne, voll Controller-bedienbare UI:** Dunkles Anthrazit-Design mit Indigo-Violett-Akzent, Suche per Switch-Tastatur (`Y`), Sortierung (`X`), Refresh (`L`), Einstellungen (`R`) und dauerhaftem Footer **Made by zKinqJustin**.

---

## Voraussetzungen

- **Konsole:** Nintendo Switch 1 mit aktueller stabiler **Atmosphère**-CFW (primäres Kompatibilitätsziel zum Release-Zeitpunkt: **Atmosphère 1.12.3** / Horizon OS bis 23.6.0; siehe [docs/TESTING.md](docs/TESTING.md) zum aktuellen Verifikationsstatus).
- **Konsolen-Keys:** Deine eigenen, rechtmäßig von deiner Konsole gedumpten Keys unter `sdmc:/switch/prod.keys`.
- **Homebrew-Startmodus:** **Title Override** (halte die `R`-Taste beim Starten eines beliebigen Spiels gedrückt) wird für große Dumps dringend empfohlen (voller RAM-Zugriff).
- **Ausreichend freier Speicherplatz** auf der microSD-Karte.

---

## Installation auf der SD-Karte

1. Lade `NXExtract.nro` aus den Builds / Releases herunter (oder baue sie selbst gemäß [docs/BUILD.md](docs/BUILD.md)).
2. Kopiere die Datei auf deine microSD-Karte nach:
   ```text
   sdmc:/switch/NXExtract/NXExtract.nro
   ```
3. Stelle sicher, dass deine Konsolen-Keys unter `sdmc:/switch/prod.keys` liegen.

---

## Start & Bedienung

1. Öffne das **Homebrew Menu (hbmenu)** im **Title-Override-Modus** (`R` gedrückt halten beim Start eines Spiels).
2. Starte **NXExtract**.
3. Die Spielebibliothek lädt automatisch deine installierten User-Spiele.

| Taste | Funktion |
|---|---|
| **D-Pad / Linker Stick** | Navigation im Spiel-Grid & in Menüs |
| **A** | Spiel öffnen / Option auswählen / umschalten |
| **B** | Zurück / Suchfilter löschen / laufenden Dump abbrechen |
| **Y** | Spielsuche öffnen (Switch-Bildschirmtastatur) |
| **X** | Sortierung wechseln (Bibliothek) / Alle DLCs umschalten (DLC-Auswahl) |
| **L** | Spielebibliothek neu einlesen |
| **R** oder **+** | Einstellungen & Systemdiagnose öffnen |

---

## Dump-Ordnerstruktur

Alle Extraktionen werden im festen Root-Ordner `sdmc:/NXExtract/` getrennt nach Spiel, Inhaltstyp und Dateisystembereich gespeichert:

```text
sdmc:/
└── NXExtract/
    └── Mario Kart 8 Deluxe/
        ├── Base/
        │   ├── dump-info.json
        │   ├── RomFS/
        │   │   └── ...
        │   └── ExeFS/
        │       └── ...
        ├── Update/
        │   ├── dump-info.json
        │   ├── RomFS/
        │   │   └── ...
        │   └── ExeFS/
        │       └── ...
        └── DLC/
            ├── DLC 001 [0100152000023001]/
            │   ├── dump-info.json
            │   └── RomFS/
            │       └── ...
            └── DLC 002 [0100152000023002]/
                ├── dump-info.json
                └── RomFS/
                    └── ...
```

- Fehlt ein Bereich (z. B. ExeFS bei einem typischen Data-DLC), wird **kein leerer Ordner** angelegt und der Grund im Ergebnisbericht sowie in `dump-info.json` dokumentiert.
- Bei Namenskonflikten zwischen Spielen wird automatisch die Titel-ID ergänzt (`Spielname [0100XXXXXXXXXXXX]`).

---

## Bekannte Einschränkungen

- **Reiner RomFS-/ExeFS-Fokus:** Keine XCI-, NSP-, Ticket-, Systemtitel-, USB- oder eMMC-Dump-Funktionen.
- **DLC-Namen:** Nintendo Switch speichert für einzelne DLCs keine eigenen NACP-Klartextnamen auf dem System; DLCs werden daher eindeutig über Index (`DLC 001`, `DLC 002`, ...) und ihre 16-stellige Titel-ID identifiziert.
- **Sparse Base NCAs:** Manche digitalen Spiele (z. B. Free-to-Play-Titel) nutzen Sparse-Basis-NCAs, die ohne Update kein eigenständiges vollständiges RomFS enthalten; in diesen Fällen muss das Update gedumpt werden.
- **Hardware-Teststatus:** Siehe [docs/TESTING.md](docs/TESTING.md) – ein erfolgreicher Cross-Compile ersetzt keinen Test auf echter Switch-Hardware.

---

## Build-Anleitung & Dokumentation

- **Build-Anleitung (Docker / devkitPro / CI):** [docs/BUILD.md](docs/BUILD.md)
- **Architektur & nxdumptool-Analyse:** [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- **Tests, Atmosphère-Kompatibilität & Hardware-Prüfplan:** [docs/TESTING.md](docs/TESTING.md)

---

## Lizenz & Drittanbieter

NXExtract steht unter der **GNU General Public License v3.0 (GPL-3.0)** – siehe [LICENSE](LICENSE).

Eine vollständige Übersicht aller verwendeten Open-Source-Projekte (`nxdumptool`, `Borealis`, `libnxtc`, `FatFs`, `LZ4`, `Zstandard`, `Material Icons`, `libnx`/devkitPro) und deren Lizenzen befindet sich in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

---

*Made by zKinqJustin*
