/*
 * RomFsDumper.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "dump/ExeFsDumper.hpp"

#include <core/nxdt_utils.h>
#include <core/romfs.h>

#include <string>

namespace nxextract::dump {

class RomFsDumper {
  public:
    /// Extracts all files from an initialized RomFileSystemContext (Base, PatchRomFS, or DLC)
    /// into targetDir, with chunked streaming, cancellation, FAT32 >4GiB handling, and verification.
    static AreaExtractionOutcome extract(RomFileSystemContext* romfsCtx,
                                         const std::string& targetDir,
                                         const StreamProgressCallbacks& cb);
};

} // namespace nxextract::dump

