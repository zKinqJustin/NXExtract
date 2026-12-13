#pragma once

#include "dump/DumpTypes.hpp"
#include "titles/TitleInfo.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace nxextract::dump {

DumpPlan buildDumpPlan(const titles::GameEntry& game,
                       DumpMode mode,
                       const FsAreaSelection& areas,
                       const std::vector<uint64_t>& selectedDlcIds = {},
                       std::string_view dumpRoot = "sdmc:/NXExtract",
                       bool disambiguateGameFolder = false);

DumpSummary aggregateDumpSummary(const DumpPlan& plan,
                                 const std::vector<DumpItemResult>& results,
                                 uint64_t elapsedSeconds,
                                 bool wasCancelled);

}
