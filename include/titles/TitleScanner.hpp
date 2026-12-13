/*
 * TitleScanner.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "titles/TitleInfo.hpp"

#include <string>
#include <vector>

namespace nxextract::titles {

class TitleScanner {
  public:
    /// Enumerates all installed user games (SD card, built-in user eMMC, inserted GameCard)
    /// along with their Base Game, Update, and DLC metadata.
    static bool scanInstalledUserGames(std::vector<GameEntry>& outGames, std::string* outError = nullptr);

    /// Probes the actual NCA filesystem sections (RomFS / ExeFS / Sparse) and display version
    /// for a specific game's Base Game, Update, and DLCs so the detail/DLC views show exact availability.
    static void probeGameContentSections(GameEntry& game);

    /// Returns true if a GameCard insertion/removal event updated the underlying title list.
    static bool isGameCardStateUpdated();
};

} // namespace nxextract::titles
