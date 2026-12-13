# Third-Party Notices

NXExtract is a standalone Nintendo Switch 1 homebrew application licensed under the **GNU General Public License v3.0 (GPL-3.0)** (see [LICENSE](LICENSE)).

NXExtract is **not** an official nxdumptool project or release. It builds upon proven, open-source Nintendo Switch filesystem and title-handling components from nxdumptool and other open-source projects listed below. All original copyright notices and license headers are preserved in the corresponding source files.

---

## 1. nxdumptool (DarkMatterCore)
- **Repository:** https://github.com/DarkMatterCore/nxdumptool (branch `rewrite`, archived)
- **Copyright:** Copyright (c) 2020-2026, DarkMatterCore
- **License:** GNU General Public License v3.0 (GPL-3.0)
- **Usage in NXExtract:** Core Switch title enumeration, NCM/NS/ES/SPL service wrappers, NCA header/section parsing, BucketTree (`bktr`) indirect/sparse/compressed/AesCtrEx storage layers, RomFS/PFS0 readers, ticket/keyset loading, FatFs/BIS devoptab helpers, and system font (`bfttf`) loader under `source/core/` and `include/core/`.
- **Modifications:** Stripped non-required subsystems (USB ABI, USB Mass Storage / `libusbhsfs`, HTTP/cURL updater, System Update dumper, BFSAR, LegalInfo XML, legacy PoC/UI views), adapted `defines.h`, `config.c`, `nxdt_utils.c`, `services.c`, and `keys.c` for NXExtract and Horizon OS 23.x key-generation indexing.

## 2. Borealis (natinusala / DarkMatterCore fork)
- **Upstream:** https://github.com/natinusala/borealis
- **Fork (submodule):** https://github.com/DarkMatterCore/borealis (pinned commit `a4eaaf45824f1407b2a85e02d3ab8e47a83378e3`)
- **Copyright:** Copyright (C) 2019-2020 natinusala, p-sam, WerWolv; modifications by DarkMatterCore
- **License:** GNU General Public License v3.0 (GPL-3.0)
- **Bundled dependencies inside Borealis:**
  - **NanoVG** (zlib license, Mikko Mononen)
  - **fmt** (MIT license, Victor Zverovich)
  - **nlohmann/json** (MIT license, Niels Lohmann)
  - **libretro-common** (MIT license)

## 3. libnxtc (DarkMatterCore)
- **Repository (submodule):** https://github.com/DarkMatterCore/libnxtc (pinned commit `aa0a375fdfae77c81cbe97e0b05515b96096a859`)
- **Copyright:** Copyright (c) 2020-2026, DarkMatterCore
- **License:** ISC License
- **Usage in NXExtract:** Caching of Nintendo Switch application metadata (names, publishers, icons) to speed up repeated library scans.

## 4. FatFs (ChaN)
- **Website:** http://elm-chan.org/fsw/ff/00index_e.html
- **License:** FatFs License (permissive BSD-style)
- **Usage in NXExtract:** Read-only BIS partition mounting inside `source/core/devoptab/fatfs/` used by `bis_storage.c` / `tik.c` to access installed title tickets on the console.

## 5. LZ4 & Zstandard (Meta / Yann Collet)
- **LZ4:** https://github.com/lz4/lz4 (BSD 2-Clause License)
- **Zstandard (`zstd.inc` / `zbic.c`):** https://github.com/facebook/zstd (BSD 3-Clause / GPLv2 dual license)
- **Usage in NXExtract:** Decompression of LZ4- and ZBIC-compressed NCA storage sections.

## 6. Material Icons
- **Source:** Google Material Design Icons (`romfs/material/MaterialIcons-Regular.ttf`)
- **License:** Apache License 2.0 (see `romfs/material/LICENSE.txt`)

## 7. devkitPro / devkitA64 / libnx / Switch Portlibs
- **Repository:** https://github.com/switchbrew/libnx
- **License:** ISC / zlib / respective portlib licenses (`mbedtls`, `json-c`, `zlib`, `glfw3`, `mesa`/`glad`, `drm_nouveau`)
- **Usage in NXExtract:** Nintendo Switch 1 toolchain, system IPC bindings, hardware crypto/TLS primitives, JSON serialization, and OpenGL/EGL graphics stack.
