/*
 * ExeFsDumper.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include <core/nxdt_utils.h>
#include <core/pfs.h>

#include <cstdint>
#include <functional>
#include <string>

namespace nxextract::dump {

struct StreamProgressCallbacks {
    std::function<void(const std::string& relPath)> onFileStart;
    std::function<void(uint64_t deltaBytes)> onBytesWritten;
    std::function<bool()> isCancelled;
};

struct AreaExtractionOutcome {
    bool succeeded = false;
    bool cancelled = false;
    uint64_t filesWritten = 0;
    uint64_t bytesWritten = 0;
    uint64_t expectedBytes = 0;
    std::string errorMessage;
};

class ExeFsDumper {
  public:
    /// Extracts all files from an initialized ExeFS PartitionFileSystemContext into targetDir.
    /// Verifies exact file and byte counts and checks cancellation between every chunk.
    static AreaExtractionOutcome extract(PartitionFileSystemContext* pfsCtx,
                                         const std::string& targetDir,
                                         const StreamProgressCallbacks& cb);
};

} // namespace nxextract::dump

