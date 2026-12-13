# NXExtract – Architektur & Bestandsaufnahme

Dieses Dokument fasst die technische Analyse der `nxdumptool`-Codebasis (`rewrite`-Branch, archiviert) zusammen und definiert die Architektur von **NXExtract** für die Nintendo Switch 1.

---

## 1. Bestandsaufnahme von `nxdumptool` (`rewrite`)

### 1.1 Wiederverwendbare Kernfunktionen (`source/core/`, `include/core/`)
Folgende bewährte Module werden direkt übernommen und weitergepflegt:

| Modul | Zweck in NXExtract |
|---|---|
| `title.c/.h`, `libnxtc` | Auflistung aller installierten User-Titel (eMMC User, SD-Karte, eingelegte Gamecard), Metadaten-Caching (`TitleApplicationMetadata`: Name, Publisher, Icon-JPEG), Zuordnung von Base (`Application`), Updates (`Patch`), DLCs (`AddOnContent`) und DLC-Updates (`DataPatch`) über `TitleUserApplicationData`. |
| `nca.c/.h`, `nca_storage.c/.h`, `bktr.c/.h` | Vollständiges Lesen und Entschlüsseln von NCA0/NCA2/NCA3-Containern inkl. `Regular`-, `Sparse`-, `Indirect`- (Patch-Overlay), `AesCtrEx`- und `Compressed`-BucketTree-Layern. |
| `lz4.c/.h`, `zbic.c/.h`, `zstd.inc` | Dekompression von LZ4- und ZBIC-komprimierten NCA-Dateisystembereichen (relevant auch für aktuelle HOS-23.x-Titel). |
| `romfs.c/.h` | Initialisierung und Traversal von RomFS und Patch-RomFS (`romfsInitializeContext`, `romfsGetTotalDataSize`, `romfsGeneratePathFromFileEntry`, `romfsReadFileEntryData`). |
| `pfs.c/.h` | Initialisierung und Extraktion von PartitionFS / ExeFS (`pfsInitializeContext`, `pfs_ctx.is_exefs`, `pfsGetEntryCount`, `pfsReadEntryData`). |
| `keys.c/.h`, `tik.c/.h`, `es.c/.h`, `smc.c/.h`, `aes.c/.h`, `rsa.c/.h`, `sha3.c/.h`, `cert.c/.h`, `save.c/.h`, `bis_storage.c/.h`, `core/devoptab/*` | Rechtmäßiges Auslesen des eigenen Konsolen-Keysets (`prod.keys`/`dev.keys`) sowie der installierten digitalen Tickets auf derselben Konsole zur Verarbeitung eigener digitaler eShop-Titel, Updates und DLCs. |
| `gamecard.c/.h`, `hfs.c/.h`, `cnmt.c/.h`, `nacp.c/.h`, `npdm.c/.h`, `nso.c/.h`, `program_info.c/.h`, `mem.c/.h`, `fs_ext.c/.h` | Vollständige Unterstützung für Titelmetadaten, NACP-Anzeigeversionen und eingelegte Gamecards als Datenquelle für eigene Spiele. |
| `bfttf.c/.h` | Dekodierung der Nintendo-Switch-Systemschriftarten (inkl. CJK und Controller-Symbole) für Borealis. |
| `services.c/.h`, `nxdt_utils.c/.h`, `nxdt_log.c/.h`, `nxdt_json.c/.h`, `config.c/.h` | Sichere Service-Initialisierung/-Beendigung, Atmosphère/Exosphère-Erkennung, SD-Karten-Hilfsfunktionen, JSON-Konfiguration und Logging. |

### 1.2 Entfernte / ausgeblendete Funktionen
Nicht benötigte Teilsysteme und UI-Elemente werden vollständig entfernt, damit NXExtract schlank, fokussiert und wartbar bleibt:
- **Entfernte Module:** `usb.c/.h` (USB-Host-ABI), `ums.c/.h` + `libs/libusbhsfs` (USB-Massenspeicher, NTFS/EXT), `http.c/.h` + `libcurl` (Online-Updater/Checksum-Lookup), `system_update.c/.h`, `legal_info.c/.h`, `nxdt_bfsar.c/.h`, `-lxml2`, `code_templates/`, `host/`.
- **Entfernte Funktionsbereiche:** Kein XCI-Dump, kein NSP-Dump, kein Ticket-Export, kein Gamecard-Zertifikat/LAFW-Dump, kein System-Titel-Tab, kein eMMC-Browser, kein HFS-Browser.
- **Ergebnis:** Reduzierte Linker-Abhängigkeiten (`-lmbedtls -lmbedx509 -lmbedcrypto -ljson-c -lz -lnxtc -lnx` + Borealis GL/EGL/NanoVG) und eine vollständig auf **RomFS & ExeFS für Base Game, Update und DLC** fokussierte Oberfläche.

### 1.3 Anpassungen für Base Game, Update und DLC
1. **Base Game (`NcmContentMetaType_Application`):**
   - Scannt alle `NcmContentType_Program`-NCAs (`id_offset` 0..N).
   - Prüft zuverlässig auf `PartitionFs` mit `is_exefs == true` (ExeFS) und `RomFs`/`Nca0RomFs` (RomFS).
   - Erkennt Sparse-Base-NCAs (`has_sparse_layer == true`), bei denen Basis-RomFS ohne Update nicht vollständig vorliegt, und meldet dies verständlich statt leerer Ordner oder Abstürze.
   - Bei mehreren Program-NCAs (z. B. Kompilationen) werden separate Unterordner `Program_<id_offset>` verwendet; bei regulären Ein-Program-Titeln wird direkt in `Base/RomFS/` und `Base/ExeFS/` geschrieben.
2. **Update (`NcmContentMetaType_Patch`):**
   - Wählt den neuesten installierten Patch-Eintrag.
   - **ExeFS:** Wird direkt aus der Program-NCA des Updates extrahiert (`Update/ExeFS/`).
   - **RomFS:** Kombiniert bei `NcaFsSectionType_PatchRomFs` die zugehörige Base-Program-NCA (`id_offset`-Match) und die Patch-Program-NCA über `romfsInitializeContext(ctx, base_fs, patch_fs)` und schreibt das aufgelöste Update-RomFS nach `Update/RomFS/`, ohne `Base/RomFS/` zu verändern.
3. **DLC (`NcmContentMetaType_AddOnContent` + optional `NcmContentMetaType_DataPatch`):**
   - Listet jeden einzelnen installierten DLC als eigenes `DlcEntry` mit eindeutigem Index, Title-ID, Version, Speicherort, Größe und erkannter RomFS/ExeFS-Verfügbarkeit auf.
   - Berücksichtigt DLC-Updates (`NcmContentMetaType_DataPatch`) über `titleGetAddOnContentBaseOrPatchList`, falls für einen DLC ein DataPatch installiert ist.
   - Jeder DLC erhält einen eigenen bereinigten Ordner unter `/NXExtract/<Spielname>/DLC/<DLC-Ordner>/`.
   - Da DLCs regulär `NcmContentType_Data` (nur RomFS, kein ExeFS) enthalten, wird ein fehlendes ExeFS sauber als „nicht vorhanden / übersprungen“ gemeldet und es wird kein leerer `ExeFS/`-Ordner angelegt.

### 1.4 Technische Ermittlung der Spielebibliothek
1. Nach dem App-Start öffnet NXExtract unmittelbar `GameLibraryScreen` (kein vorgeschaltetes Hauptmenü).
2. Ein Hintergrund-Scan (`TitleScanner`) fragt über `titleGetApplicationMetadataEntries(false, &count)` alle installierten User-Titel (SD-Karte, eMMC User, Gamecard) ab.
3. Für jeden Titel werden über `titleGetUserApplicationData(app_id, &data)` die zugehörigen `app_info` (Base), `patch_info` (Update), `aoc_info` (DLCs) und `aoc_patch_info` (DLC-Updates) ausgewertet, inkl. Display-Version (aus NACP/Cache), Vorhandenseins-Flags und DLC-Anzahl.
4. Fehlende Cover-Bilder führen niemals zum Absturz; `GameCard` rendert ein einheitliches, modernes NXExtract-Standardcover über NanoVG.

### 1.5 UI-Bibliothek
- **Gewählt:** DarkMatterCores `borealis`-Fork (bereits als Submodul `libs/borealis` eingebunden, NanoVG + GLFW3 + OpenGL/EGL).
- **Begründung:** Native Nintendo-Switch-1-Hardwarebeschleunigung (720p Handheld & 1080p Docked), vollständige Controller-Navigation (Joy-Con, Pro Controller, D-Pad, Analogstick) + Touch-Unterstützung, natives Switch-Software-Keyboard (`brls::Swkbd`) für die Spielsuche, Switch-Systemfonts inkl. CJK & Button-Glyphen (`bfttf`) sowie volle Freiheit für custom NanoVG-Rendering (abgerundete Kacheln, Schatten, Fokus-Glow, Fortschrittsbalken, Status-Badges).
- **Custom Theme:** Eigenes dunkles Anthrazit-Theme (`NXExtractTheme`) mit modernem Blau-Violett-Akzent (`#6C7BFF` / `#8B5CF6`), das für Light- und Dark-Systemvarianten konsistent gesetzt wird.
- **Persistenter Footer:** Dauerhafte Anzeige von `Made by zKinqJustin` am unteren linken Bildschirmrand auf jedem Screen.

### 1.6 Technische Risiken bei RomFS- und ExeFS-Dumps & Gegenmaßnahmen
| Risiko | Gegenmaßnahme |
|---|---|
| **FAT32-Dateigrößenlimit (> 4 GiB)** | Automatische Erkennung und Anlage von Horizon-ConcatenationFiles (`utilsCreateConcatenationFile`) bei Einzeldateien > `FAT32_FILESIZE_LIMIT` auf der SD-Karte. |
| **Unzureichender SD-Speicherplatz** | Vorab-Prüfung über `utilsGetFileSystemStatsByPath("sdmc:/", ...)` gegen die vorab ermittelte exakte Gesamtgröße (`romfsGetTotalDataSize` / `pfsGetTotalDataSize`) mit Sicherheitsreserve. |
| **Abbruch / Schreibfehler / korrupte Dumps** | Schreiben in ein temporäres Staging-Verzeichnis (`<ziel>.nxextract_tmp`). Erst nach vollständigem Schreiben, `fclose` + `fsFsCommit` und Verifikation von Dateianzahl und geschriebener Byte-Menge erfolgt das finale Umbenennen. Bei Abbruch oder Fehler wird nur das eigene `.nxextract_tmp` bereinigt; bestehende Dumps bleiben unversehrt. |
| **Überschreiben vorhandener Dumps** | Vor Dump-Start erkennt `DumpManager` existierende Zielordner und zeigt einen Bestätigungsdialog (Neuen eindeutigen Ordner anlegen / Überschreiben mit expliziter Bestätigung / Abbrechen). |
| **Pfad-Traversal & ungültige Zeichen** | Plattformunabhängige, unit-getestete `PathUtils`: entfernt/ersetzt illegale FAT/SD-Zeichen, blockiert `..`, absolute Pfade und Steuerzeichen, begrenzt Segmentlängen UTF-8-sicher. |
| **HOS-23.x / Atmosphère-Kompatibilität** | Korrektur der `g_hosMasterKeyIndexTable` in `keys.c` für `NcaKeyGeneration_Since2300NUP` (HOS 23.0.0+), keine fest codierte Atmosphère-Versionsprüfung, saubere Laufzeitdiagnose (HOS, Atmosphère, emuMMC, Applet-Modus) und geordnete libnx-Exit-Sequenz. |
| **Applet-Modus (begrenzter RAM)** | Erkennung über `utilsIsAppletMode()` mit deutlicher Warnung und Empfehlung zum Title-Override-Start. |

### 1.7 Build-Abhängigkeiten
- **Switch-Target:** `devkitPro` (`devkitA64`, `libnx`, `switch-portlibs`: `switch-mbedtls`, `switch-json-c`, `switch-zlib`, `switch-glfw`, `switch-mesa`, `switch-glad`, `switch-libdrm_nouveau`). Reproduzierbar über das offizielle Container-Image `devkitpro/devkita64`.
- **Git-Submodule:** `libs/borealis` und `libs/libnxtc` (gepinnte Commits).
- **Host-Unit-Tests:** Standard-C++20-Compiler (`g++` / `clang++`) und `cmake` / `ctest` ohne Switch-Abhängigkeiten.

---

## 2. Modulare NXExtract-Architektur

```text
source/
├── main.cpp                          # Einstiegspunkt, Scope-Guard, Borealis + NXExtract App-Start
├── core/                             # Übernommene, bereinigte nxdumptool-Switch-Engine (C23)
├── app/
│   ├── App.cpp                       # Lebenszyklus, Umgebungsdiagnose, Screen-Navigation
│   └── AppSettings.cpp               # Persistente Einstellungen (sdmc:/switch/NXExtract/NXExtract_config.json)
├── storage/
│   ├── PathUtils.cpp                 # Plattformunabhängig: Pfadbereinigung, Traversal-Schutz, Konfliktnamen
│   ├── MetadataWriter.cpp            # Plattformunabhängig: dump-info.json Serialisierung & Dateiexport
│   └── SdStorage.cpp                 # SD-Speicherprüfung, Staging, atomares Finalisieren, sicheres Cleanup
├── titles/
│   ├── TitleInfo.cpp                 # Datenmodell: GameEntry, ContentVariantInfo, DlcEntry, Sortierung/Filter
│   └── TitleScanner.cpp              # Switch-User-Title-Scanner (NCM + libnxtc + NCA-Section-Probe)
├── dump/
│   ├── DumpJob.cpp                   # Plattformunabhängig: Job-Planung (Base/Update/DLC/Komplett) & Ergebnisaggregation
│   ├── ExeFsDumper.cpp               # Echter Switch-ExeFS-(PFS0)-Extraktor mit Chunking, Abbruch & Verifikation
│   ├── RomFsDumper.cpp               # Echter Switch-RomFS-/PatchRomFS-/DLC-Extraktor mit Chunking, Abbruch & Verifikation
│   └── DumpManager.cpp               # Worker-Thread, atomarer Fortschritt, Fehlerfortführung bei Komplett-Dump
└── ui/
    ├── theme/Theme.cpp               # Modernes Dark-Anthrazit-Theme + Borealis-Style
    ├── components/
    │   ├── Footer.cpp                # Persistenter Footer "Made by zKinqJustin" + Controller-Hints
    │   ├── GameCard.cpp              # Moderne abgerundete Spielkarte mit Cover, Badges & Fokus-Glow
    │   └── ProgressPanel.cpp         # Fortschrittsbalken, Datenmenge, Geschwindigkeit, Zeit & Status
    └── screens/
        ├── GameLibraryScreen.cpp     # Direkter Startbildschirm: 4-Spalten-Grid, Suche (Swkbd), Sortierung, Refresh
        ├── GameDetailsScreen.cpp     # Spiel-Banner, Base/Update/DLC-Karten, Modus & RomFS/ExeFS-Auswahl
        ├── DlcSelectionScreen.cpp    # Einzel-/Mehrfachauswahl erkannter DLCs + Alle auswählen
        ├── DumpProgressScreen.cpp    # Live-Fortschritt, Komplett-Dump-Checkliste & Abbruch-Dialog
        ├── DumpResultScreen.cpp      # Ergebnisbericht (Erfolgreich / Übersprungen / Fehlgeschlagen) + Speicherort
        └── SettingsScreen.cpp        # Minimale Einstellungen, Atmosphère/System-Diagnose & Lizenzhinweise
```

---

## 3. Implementierungsplan (Phasen)

1. **Phase 1 – Bestandsaufnahme & Architektur:** Upstream-Analyse, Lizenz/Notices, `docs/ARCHITECTURE.md`, Submodule & Icon. *(Abgeschlossen)*
2. **Phase 2 – Bereinigung der Core-Basis & Build-Konfiguration:** `Makefile`, `defines.h`, `nxdt_includes.h`, `nxdt_utils.c`, `services.c`, `config.c`, `keys.c` (HOS 23.x-Fix), GitHub Actions CI.
3. **Phase 3 – Plattformunabhängige Logik & Unit-Tests:** `PathUtils`, `MetadataWriter`, `DumpTypes`, `DumpJob`, `TitleInfo` (Filter/Sortierung) + umfassende C++20-Testsuite in `tests/`.
4. **Phase 4 – Switch-Backend (Titel-Scanner & Dump-Engine):** `SdStorage`, `TitleScanner`, `ExeFsDumper`, `RomFsDumper`, `DumpManager` (inkl. Staging, Speicherplatzprüfung, Abbruch, Verifikation, `dump-info.json`).
5. **Phase 5 – Moderne UI & Navigation:** `Theme`, `Footer` („Made by zKinqJustin“), `GameCard`, `ProgressPanel`, alle 6 Screens (`GameLibraryScreen`, `GameDetailsScreen`, `DlcSelectionScreen`, `DumpProgressScreen`, `DumpResultScreen`, `SettingsScreen`), `App` & `AppSettings`.
6. **Phase 6 – Integration, CI-Build & Fehlerbehebung:** Push zu GitHub (`zKinqJustin/NXExtract`), Verifikation der Host-Unit-Tests und des echten `devkitpro/devkita64`-NRO-Builds; Behebung aller Compiler-/Linker-Warnungen (`-Wall -Werror`).
7. **Phase 7 – Dokumentation & Hardware-Testplan:** Fertigstellung von `README.md`, `docs/BUILD.md`, `docs/TESTING.md` (mit Atmosphère-1.12.3-Prüfplan) und Verifikation des fertigen `NXExtract.nro`-Artefakts.
