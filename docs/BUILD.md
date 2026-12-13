# Build-Anleitung – NXExtract

NXExtract kann reproduzierbar als Nintendo-Switch-1-Homebrew (`.nro`) über **devkitPro / devkitA64** gebaut werden. Zusätzlich lassen sich alle plattformunabhängigen Komponenten über CMake/C++20 auf dem Host bauen und testen.

---

## 1. Repository inkl. Submodule klonen

```bash
git clone --recursive https://github.com/zKinqJustin/NXExtract.git
cd NXExtract
```

Falls bereits ohne `--recursive` geklont wurde:

```bash
git submodule update --init --recursive
```

---

## 2. Switch-`.nro` mit Docker bauen (empfohlen & 100 % reproduzierbar)

Mit dem offiziellen devkitPro-Container-Image `devkitpro/devkita64`:

```bash
docker run --rm -v "$(pwd):/src" -w /src devkitpro/devkita64 make -j$(nproc)
```

Das erzeugte Homebrew-Binary liegt anschließend im Projektroot:
- `NXExtract.nro` (installierbare Switch-Anwendung)
- `NXExtract.elf` (Debug-Symbole)
- `NXExtract.nacp` (NACP-Metadaten)

Aufräumen:
```bash
docker run --rm -v "$(pwd):/src" -w /src devkitpro/devkita64 make clean_all
```

---

## 3. Switch-`.nro` lokal mit devkitPro bauen

### Benötigte Pakete (`dkp-pacman`)
```bash
sudo dkp-pacman -S switch-dev switch-glfw switch-mesa switch-glad \
                   switch-libdrm_nouveau switch-mbedtls switch-json-c switch-zlib
```

### Build starten
```bash
export DEVKITPRO=/opt/devkitpro
make -j$(nproc)
```

> **Wichtig zu `libnx`:** `libnxtc` nutzt das aktuelle `NacpStruct::lang_data`-Layout für komprimierte NACP-Titelblöcke (HOS 21+/23+). Falls `dkp-pacman` im Basis-Image noch `libnx 4.12.0` liefert, muss vorab `switchbrew/libnx` aus dem Quellcode installiert werden (`git clone --depth 1 --recursive https://github.com/switchbrew/libnx.git && make -C libnx install`). Der GitHub-Actions-Workflow `.github/workflows/ci.yml` führt diesen Schritt automatisch aus.

---

## 4. Plattformunabhängige Host-Unit-Tests bauen & ausführen

Voraussetzungen: CMake ≥ 3.16 und ein C++20-Compiler (`g++` oder `clang++`).

```bash
cmake -S tests -B tests/build -DCMAKE_BUILD_TYPE=Release
cmake --build tests/build --parallel
ctest --test-dir tests/build --output-on-failure
```

---

## 5. GitHub Actions CI

Jeder Push auf `main` sowie manuelle `workflow_dispatch`-Läufe führen automatisch aus:
1. **`Host C++20 Unit Tests`** (`ubuntu-latest`)
2. **`Build Switch NRO (devkitA64)`** (`devkitpro/devkita64`), inkl. Upload von `NXExtract.nro` und `NXExtract.elf` als Build-Artefakt.

