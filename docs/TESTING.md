# Tests & Kompatibilitätsstatus – NXExtract

Dieses Dokument trennt transparent zwischen:
1. **Automatisierten Host-Unit-Tests** (plattformunabhängige Logik)
2. **Cross-Compile-Verifikation gegen `devkitA64` / `libnx`** (Switch-1-NRO-Build)
3. **Verifikation auf echter Nintendo-Switch-1-Hardware** (manuelle Prüfcheckliste)

> **Wichtig:** Ein erfolgreicher Compile und bestandene Host-Unit-Tests beweisen **keine** Laufzeitkompatibilität auf echter Hardware. NXExtract darf erst dann als auf Atmosphère **1.12.3** (oder neuer) hardware-verifiziert beworben werden, wenn die Checkliste in Abschnitt 4 auf echter Konsole erfolgreich durchlaufen und hier protokolliert wurde.

---

## 1. Atmosphère-Kompatibilitätsziel (Momentaufnahme)

- **Geprüfte offizielle Release-Quelle:** https://github.com/Atmosphere-NX/Atmosphere/releases
- **Aktuellste stabile Version zum Erstellungszeitpunkt (2026-12-13):** **Atmosphère 1.12.3**
  - Unterstützte Switch-Systemversionen laut offiziellen Release Notes: bis **Horizon OS 23.6.0**
  - Gebündelte Homebrew-Umgebung: `hbl` 2.4.5, `hbmenu` 3.6.1
- **Quellcode-Konformität:**
  - Keine fest codierten Atmosphère-Versionsnummern in der Anwendungslogik.
  - `keys.c` wurde um den `NcaKeyGeneration_Since2300NUP`-Eintrag (HOS 23.0.0+) in `g_hosMasterKeyIndexTable` ergänzt.
  - Vollständige libnx-Service-Initialisierung und geordnete Exit-Sequenz über `ON_SCOPE_EXIT { utilsCloseResources(); }`.
  - Laufzeitdiagnose bei Startfehlern und im Einstellungsbildschirm (erkanntes Horizon OS, Atmosphère-Version, emuMMC/sysMMC, Applet-/Title-Override-Modus).

---

## 2. Automatisierte Host-Unit-Tests (`tests/test_main.cpp`)

Geprüfte Bereiche:
- **Pfadbereinigung (`PathUtils`)**: Illegale FAT/SD-Zeichen, Steuerzeichen, `.`/`..`, reservierte Gerätenamen (`CON`, `NUL`), UTF-8-sichere Kürzung ohne Codepoint-Zerstörung, Path-Traversal-Abwehr (`isSafeRelativePath`), Pfad-Join, Größen-/Zeitformatierung.
- **Ordnernamenskonflikte**: Kollisionserkennung gleicher bereinigter Spielnamen (`gameFolderNameCollides`), Titel-ID-Ergänzung (`makeGameFolderName`), eindeutige Konfliktauflösung (`resolveUniquePath` → `(2)`, `(3)`).
- **Metadaten-Erstellung (`MetadataWriter`)**: JSON-Escaping, vollständige Feldstruktur, Dateischreiben & Rücklesen, Ausschluss sensibler Schlüssel-/Ticketdaten.
- **Auswahl- & Joblogik (`DumpJob`)**: `BaseOnly`, `UpdateOnly`, `DlcSelection`, `CompleteDump` (strikte Reihenfolge Base → Update → sortierte DLCs), saubere Verzeichnistrennung (`Base/`, `Update/`, `DLC/<DLC>/`).
- **Fehlende Inhalte**: Fehlende Updates/DLCs im `CompleteDump` werden als `preSkipped` (nicht als Fehler) geführt; `UpdateOnly` ohne Update wird sauber abgelehnt.
- **Ergebnisaggregation & Abbruchzustände (`aggregateDumpSummary`)**: Fehler bei einem einzelnen DLC bricht übrige DLCs nicht ab; Zähler für `Succeeded`, `Skipped`, `Failed`, `Cancelled` sowie Gesamtdateien/-bytes.
- **Bibliotheksfilter & -sortierung (`TitleInfo`)**: Suche nach Name, Publisher und Titel-ID (case-insensitive) sowie alle 4 Sortiermodi.

**Ergebnis (CI-Verifikation – Run `#49169200415`, Commit `c8ab9f3`):**
- Compiler: `g++ 15.2.0` (`-std=c++20 -Wall -Wextra -Werror`) auf `ubuntu-latest`
- Ergebnis: **100 % bestanden** (`1/1 Test #1: nxextract_unit_tests`, 91 Assertions bestanden, 0 fehlgeschlagen)

---

## 3. Switch-1-NRO Cross-Compile (`devkitpro/devkita64`)

- **Build-Status:** **BESTANDEN** (CI-Run `#49169200415`, Commit `c8ab9f3`, `-Wall -Werror -O2 -flto`)
- **Erzeugtes Artefakt:** `NXExtract.nro` (7.949.464 Bytes / 7,58 MiB; verifizierte Header: `NRO0` + `ASET` inkl. NACP, 256×256-Icon & RomFS) sowie `NXExtract.elf` (28.418.464 Bytes)
- **Verwendete Toolchain-Versionen:**
  - `aarch64-none-elf-gcc (devkitA64) 15.2.0`
  - `libnx`: `switchbrew/libnx` (aktueller `master`-Stand für HOS-21+/23+-`NacpStruct::lang_data`-Support in `libnxtc`; Basis-Container enthielt `libnx 4.12.0-1`)
  - `switch-glfw 3.3.4-2`
  - `switch-mesa 20.1.0-5`
  - `switch-mbedtls 2.28.10-1`
  - `switch-zlib 1.3.1-1`
  - Submodule: `borealis` (`a4eaaf45`), `libnxtc` (`aa0a375f`)

---

## 4. Hardware-Testplan (Echte Nintendo Switch 1)

**Status:** **NICHT GETESTET** (keine physische Switch-Hardware in der Entwicklungsumgebung verbunden).

Vor einem offiziellen Release auf echter Nintendo-Switch-1-Hardware mit **eigenen, rechtmäßig installierten Titeln** unter der aktuellsten stabilen Atmosphère-Version prüfen und dokumentieren:

### Testumgebung (auszufüllen beim Hardware-Test)
- [ ] **Konsole:** Switch 1 (Erista / Mariko / OLED) – ___________________
- [ ] **Atmosphère-Version:** (aktuell stabil, z. B. 1.12.3) – ___________________
- [ ] **Horizon OS Firmware:** (z. B. 23.6.0) – ___________________
- [ ] **Speicher-Setup:** sysMMC / emuMMC, SD-Dateisystem (FAT32 / exFAT) – ___________________
- [ ] **Startmodus:** hbmenu via Title Override (und Gegenprobe Applet-Modus) – ___________________

### Funktionale Prüfcheckliste
- [ ] App startet über hbmenu direkt in die Spielebibliothek (ohne vorgeschaltetes Menü).
- [ ] Footer `Made by zKinqJustin` ist unten links auf allen 6 Screens dauerhaft sichtbar und nicht abgeschnitten.
- [ ] Alle installierten User-Spiele werden erkannt; Cover, Name, Version, Base/Update/DLC-Badges sind korrekt.
- [ ] Titel ohne Cover zeigen das NXExtract-Standardcover ohne Absturz.
- [ ] Suche (`Y`), Sortierung (`X`), Aktualisieren (`L`), Einstellungen (`R`) und Navigation per Joy-Con & Pro Controller funktionieren fehlerfrei.
- [ ] **Base Game Dump:** Nur RomFS, nur ExeFS, RomFS + ExeFS → Dateien unter `/NXExtract/<Spiel>/Base/{RomFS,ExeFS}/` + `dump-info.json` vollständig & lesbar.
- [ ] **Update Dump:** Update-RomFS (inkl. PatchRomFS) & Update-ExeFS landen sauber in `/NXExtract/<Spiel>/Update/`, ohne `Base/` zu verändern.
- [ ] **DLC Dump:** Einzelner DLC und mehrere DLCs landen in getrennten Ordnern unter `/NXExtract/<Spiel>/DLC/<DLC>/`; fehlendes ExeFS erzeugt keinen leeren Ordner.
- [ ] **Komplett-Dump:** Verarbeitet Base → Update → alle DLCs nacheinander und zeigt Ergebnisübersicht (inkl. nicht installierter Inhalte als „Übersprungen“).
- [ ] **Konfliktdialog:** Vorhandener Zielordner fragt vor dem Start nach (Neuen Ordner / Überschreiben mit Bestätigung / Abbrechen) und überschreibt niemals stillschweigend.
- [ ] **Abbruch:** Druck auf `B` während laufendem Dump zeigt Sicherheitsabfrage, stoppt kontrolliert, bereinigt nur `.nxextract_tmp` und lässt ältere Dumps unversehrt.
- [ ] **Randfälle:** Spiel ohne Update, Spiel mit vielen DLCs, Spiel mit Multi-Program-NCA, Spiel mit Datei > 4 GiB auf FAT32, knapper SD-Speicherplatz, Handheld (720p) & Docked (1080p).
- [ ] **Sauberes Beenden:** Rückkehr ins hbmenu ohne Freeze, Absturz oder hängende Services.

