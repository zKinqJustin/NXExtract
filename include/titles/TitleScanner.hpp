#pragma once

#include "titles/TitleInfo.hpp"

#include <string>
#include <vector>

namespace nxextract::titles {

class TitleScanner {
  public:
    static bool scanInstalledUserGames(std::vector<GameEntry>& outGames, std::string* outError = nullptr);

    static void probeGameContentSections(GameEntry& game);

    static bool isGameCardStateUpdated();
};

}
