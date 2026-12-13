#pragma once

#include "dump/ExeFsDumper.hpp"

#include <core/nxdt_utils.h>
#include <core/romfs.h>

#include <string>

namespace nxextract::dump {

class RomFsDumper {
  public:
    static AreaExtractionOutcome extract(RomFileSystemContext* romfsCtx,
                                         const std::string& targetDir,
                                         const StreamProgressCallbacks& cb);
};

}
