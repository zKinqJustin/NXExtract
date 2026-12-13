/*
 * test_main.cpp
 *
 * Host C++20 unit test suite for platform-independent NXExtract components.
 * Copyright (c) 2026, zKinqJustin. Licensed under GPL-3.0.
 */

#include "dump/DumpJob.hpp"
#include "storage/MetadataWriter.hpp"
#include "storage/PathUtils.hpp"
#include "titles/TitleInfo.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>

using namespace nxextract::storage;
using namespace nxextract::titles;
using namespace nxextract::dump;

namespace {

int g_failed = 0;
int g_passed = 0;

void check(bool cond, const char* expr, const char* file, int line) {
    if (cond) {
        ++g_passed;
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << file << ":" << line << " -> " << expr << "\n";
    }
}

#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)

GameEntry makeSampleGame(uint64_t appId, const std::string& name, bool hasBase, bool hasUpd, int dlcCount) {
    GameEntry g;
    g.appId = appId;
    g.name = name;
    g.publisher = "Nintendo";
    g.displayVersion = "3.0.3";

    if (hasBase) {
        g.base.available = true;
        g.base.titleId = appId;
        g.base.versionValue = 0;
        g.base.hasRomFs = true;
        g.base.hasExeFs = true;
    }

    if (hasUpd) {
        g.update.available = true;
        g.update.titleId = appId + 0x800;
        g.update.versionValue = 196608;
        g.update.hasRomFs = true;
        g.update.hasExeFs = true;
    }

    for (int i = dlcCount; i >= 1; --i) { // intentionally reverse order to verify deterministic sorting
        DlcEntry d;
        d.index = static_cast<uint32_t>(i);
        d.titleId = (appId & 0xFFFFFFFFFFFFF000ULL) + 0x1000ULL + static_cast<uint64_t>(i);
        d.versionValue = 0;
        d.hasRomFs = true;
        d.hasExeFs = false;
        d.displayName = "DLC " + std::to_string(i);
        d.folderName = makeDlcFolderName(d.index, d.titleId);
        g.dlcs.push_back(std::move(d));
    }

    return g;
}

void testPathSanitization() {
    CHECK(sanitizeSegment("Mario Kart 8 Deluxe") == "Mario Kart 8 Deluxe");
    CHECK(sanitizeSegment("Zelda: Tears / Kingdom? *<>|\"") == "Zelda_ Tears _ Kingdom");
    CHECK(sanitizeSegment("...") == "Untitled");
    CHECK(sanitizeSegment("..") == "Untitled");
    CHECK(sanitizeSegment(".") == "Untitled");
    CHECK(sanitizeSegment("   ") == "Untitled");
    CHECK(sanitizeSegment("CON") == "_CON");
    CHECK(sanitizeSegment("nul.txt") == "_nul.txt");
    CHECK(sanitizeSegment("  ..Leading & Trailing..  ") == "Leading & Trailing");

    // UTF-8 safe truncation (multi-byte Japanese characters: 3 bytes each)
    std::string jp = "\xE3\x83\x9E\xE3\x83\xAA\xE3\x82\xAA\xE3\x82\xAB\xE3\x83\xBC\xE3\x83\x88"; // 6 chars = 18 bytes
    std::string trunc = sanitizeSegment(jp, 10);
    CHECK(trunc.size() == 9); // Must not split a 3-byte codepoint

    // Path traversal checks
    CHECK(isSafeRelativePath("Base/RomFS/data/stage.bin"));
    CHECK(!isSafeRelativePath(""));
    CHECK(!isSafeRelativePath("/etc/passwd"));
    CHECK(!isSafeRelativePath("../escape"));
    CHECK(!isSafeRelativePath("a/../../b"));
    CHECK(!isSafeRelativePath("a/./b"));
    CHECK(!isSafeRelativePath("a\\b"));
    CHECK(!isSafeRelativePath("C:/Windows"));

    // Path joining
    CHECK(joinPath("sdmc:/NXExtract", "Game") == "sdmc:/NXExtract/Game");
    CHECK(joinPath("sdmc:/NXExtract/", "/Game") == "sdmc:/NXExtract/Game");
    CHECK(joinPath("sdmc:/", "NXExtract") == "sdmc:/NXExtract");

    // Formatting
    CHECK(formatTitleId(0x0100152000022000ULL) == "0100152000022000");
    CHECK(formatByteSize(0) == "0 B");
    CHECK(formatByteSize(512) == "512 B");
    CHECK(formatByteSize(1024) == "1.00 KiB");
    CHECK(formatByteSize(1024ULL * 1024ULL * 1024ULL) == "1.00 GiB");
    CHECK(formatDuration(65) == "01:05");
    CHECK(formatDuration(3661) == "1:01:01");
}

void testFolderConflicts() {
    std::set<std::string> existing = {
        "sdmc:/NXExtract/Mario Kart 8 Deluxe",
        "sdmc:/NXExtract/Mario Kart 8 Deluxe (2)"
    };
    auto existsFn = [&](const std::string& p) { return existing.count(p) > 0; };

    CHECK(resolveUniquePath("sdmc:/NXExtract/New Game", existsFn) == "sdmc:/NXExtract/New Game");
    CHECK(resolveUniquePath("sdmc:/NXExtract/Mario Kart 8 Deluxe", existsFn) ==
          "sdmc:/NXExtract/Mario Kart 8 Deluxe (3)");

    std::vector<GameEntry> games = {
        makeSampleGame(0x0100152000022000ULL, "Super Game: Edition", true, false, 0),
        makeSampleGame(0x0100999000022000ULL, "Super Game/ Edition", true, false, 0),
        makeSampleGame(0x0100AAAA00022000ULL, "Unique Game", true, false, 0)
    };
    CHECK(gameFolderNameCollides(games, 0x0100152000022000ULL));
    CHECK(gameFolderNameCollides(games, 0x0100999000022000ULL));
    CHECK(!gameFolderNameCollides(games, 0x0100AAAA00022000ULL));

    CHECK(makeGameFolderName("Super Game", 0x0100152000022000ULL, true) == "Super Game [0100152000022000]");
    CHECK(makeGameFolderName("Pok\xC3\xA9mon\xE2\x84\xA2 Schild", 0x01008DB008C2C000ULL, false) == "Pokemon Schild");
    CHECK(makeGameFolderName("Pok\xC3\xA9mon Feuerrote Edition", 0x01007F8023416000ULL, false) == "Pokemon Feuerrote Edition");
    CHECK(makeGameFolderName("\xE3\x83\x9E\xE3\x83\xAA\xE3\x82\xAA", 0x0100152000022000ULL, false) == "Title 0100152000022000");
    CHECK(makeDlcFolderName(1, 0x0100152000023001ULL) == "DLC 001 [0100152000023001]");
}

void testMetadataSerialization() {
    DumpMetadataRecord rec;
    rec.appName = "NXExtract";
    rec.appVersion = "1.0.0";
    rec.gameName = "Mario \"Kart\" 8\nDeluxe";
    rec.titleId = 0x0100152000022000ULL;
    rec.contentType = "Base";
    rec.contentVersion = 0;
    rec.displayVersion = "3.0.3";
    rec.timestampUtc = "2026-12-13T21:00:00Z";
    rec.status = "completed";
    rec.extractedAreas = {"RomFS", "ExeFS"};
    rec.skippedAreas = {};
    rec.failedAreas = {};
    rec.totalFilesWritten = 42;
    rec.totalBytesWritten = 123456789;
    rec.verificationNote = "verified_file_and_byte_counts";

    std::string json = serializeDumpInfoJson(rec);
    CHECK(json.find("\"app_name\": \"NXExtract\"") != std::string::npos);
    CHECK(json.find("\"title_id\": \"0100152000022000\"") != std::string::npos);
    CHECK(json.find("Mario \\\"Kart\\\" 8\\nDeluxe") != std::string::npos);
    CHECK(json.find("\"extracted_areas\": [\"RomFS\", \"ExeFS\"]") != std::string::npos);
    CHECK(json.find("titlekey") == std::string::npos);
    CHECK(json.find("master_key") == std::string::npos);

    // File write round-trip
    auto tmpPath = std::filesystem::temp_directory_path() / "nxextract_test_dump_info.json";
    std::string err;
    CHECK(writeDumpInfoJsonFile(tmpPath.string(), rec, &err));
    std::ifstream ifs(tmpPath);
    std::ostringstream oss;
    oss << ifs.rdbuf();
    CHECK(oss.str() == json);
    std::filesystem::remove(tmpPath);
}

void testDumpJobPlanningAndSeparation() {
    GameEntry fullGame = makeSampleGame(0x0100152000022000ULL, "Mario Kart 8 Deluxe", true, true, 2);

    // 1. Complete Dump ordering: Base -> Update -> DLC 1 -> DLC 2
    DumpPlan fullPlan = buildDumpPlan(fullGame, DumpMode::CompleteDump, {true, true});
    CHECK(fullPlan.valid);
    CHECK(fullPlan.gameRootDir == "sdmc:/NXExtract/Mario Kart 8 Deluxe");
    CHECK(fullPlan.items.size() == 4);
    CHECK(fullPlan.items[0].kind == ContentKind::Base);
    CHECK(fullPlan.items[0].relativeSubdir == "Base");
    CHECK(fullPlan.items[1].kind == ContentKind::Update);
    CHECK(fullPlan.items[1].relativeSubdir == "Update");
    CHECK(fullPlan.items[2].kind == ContentKind::Dlc);
    CHECK(fullPlan.items[2].dlcIndex == 1);
    CHECK(fullPlan.items[2].relativeSubdir == "DLC/DLC 001 [0100152000023001]");
    CHECK(fullPlan.items[3].kind == ContentKind::Dlc);
    CHECK(fullPlan.items[3].dlcIndex == 2);
    CHECK(fullPlan.items[3].relativeSubdir == "DLC/DLC 002 [0100152000023002]");
    CHECK(fullPlan.preSkipped.empty());

    // 2. Empty area selection rejected
    DumpPlan noArea = buildDumpPlan(fullGame, DumpMode::BaseOnly, {false, false});
    CHECK(!noArea.valid);

    // 3. Single DLC selection
    DumpPlan oneDlc = buildDumpPlan(fullGame, DumpMode::DlcSelection, {true, false}, {0x0100152000023002ULL});
    CHECK(oneDlc.valid);
    CHECK(oneDlc.items.size() == 1);
    CHECK(oneDlc.items[0].dlcIndex == 2);
    CHECK(oneDlc.items[0].wantRomFs && !oneDlc.items[0].wantExeFs);

    // 4. Missing update/DLC in CompleteDump -> preSkipped, NOT error!
    GameEntry baseOnlyGame = makeSampleGame(0x0100222000010000ULL, "Indie Game", true, false, 0);
    DumpPlan missingPlan = buildDumpPlan(baseOnlyGame, DumpMode::CompleteDump, {true, true});
    CHECK(missingPlan.valid);
    CHECK(missingPlan.items.size() == 1);
    CHECK(missingPlan.preSkipped.size() == 2); // Update + DLCs recorded as skipped

    // 5. UpdateOnly when Update is missing -> validation error
    DumpPlan noUpdatePlan = buildDumpPlan(baseOnlyGame, DumpMode::UpdateOnly, {true, true});
    CHECK(!noUpdatePlan.valid);
}

void testResultAggregationAndCancelStates() {
    GameEntry g = makeSampleGame(0x0100152000022000ULL, "Mario Kart 8 Deluxe", true, true, 2);
    DumpPlan plan = buildDumpPlan(g, DumpMode::CompleteDump, {true, true});
    CHECK(plan.valid);

    // Simulate Base OK, Update OK, DLC 1 Failed (must NOT abort DLC 2), DLC 2 OK
    std::vector<DumpItemResult> results(4);
    results[0].item = plan.items[0];
    results[0].overallStatus = DumpStageStatus::Succeeded;
    results[0].filesWritten = 100;
    results[0].bytesWritten = 10000;

    results[1].item = plan.items[1];
    results[1].overallStatus = DumpStageStatus::Succeeded;
    results[1].filesWritten = 50;
    results[1].bytesWritten = 5000;

    results[2].item = plan.items[2];
    results[2].overallStatus = DumpStageStatus::Failed;
    results[2].errorMessage = "Fehlender Ticket-Schlüssel";

    results[3].item = plan.items[3];
    results[3].overallStatus = DumpStageStatus::Succeeded;
    results[3].filesWritten = 25;
    results[3].bytesWritten = 2500;

    DumpSummary summary = aggregateDumpSummary(plan, results, 120, false);
    CHECK(!summary.wasCancelled);
    CHECK(summary.succeededCount == 3);
    CHECK(summary.failedCount == 1);
    CHECK(summary.skippedCount == 0);
    CHECK(summary.dlcSucceeded == 1);
    CHECK(summary.dlcFailed == 1);
    CHECK(summary.totalFilesWritten == 175);
    CHECK(summary.totalBytesWritten == 17500);
    CHECK(summary.baseSummaryStatus == DumpStageStatus::Succeeded);
    CHECK(summary.updateSummaryStatus == DumpStageStatus::Succeeded);

    // Simulate cancellation mid-dump
    results[3].overallStatus = DumpStageStatus::Cancelled;
    results[3].filesWritten = 0;
    results[3].bytesWritten = 0;
    DumpSummary cancelled = aggregateDumpSummary(plan, results, 45, true);
    CHECK(cancelled.wasCancelled);
    CHECK(cancelled.cancelledCount == 1);
    CHECK(cancelled.dlcCancelled == 1);
}

void testLibraryFilterAndSort() {
    std::vector<GameEntry> games = {
        makeSampleGame(0x0100300000000000ULL, "Zelda", true, true, 2),
        makeSampleGame(0x0100100000000000ULL, "Animal Crossing", true, false, 0),
        makeSampleGame(0x0100200000000000ULL, "Mario Kart 8", true, true, 1)
    };

    auto asc = filterAndSortGames(games, "", LibrarySortMode::NameAsc);
    CHECK(asc.size() == 3);
    CHECK(games[asc[0]].name == "Animal Crossing");
    CHECK(games[asc[1]].name == "Mario Kart 8");
    CHECK(games[asc[2]].name == "Zelda");

    auto desc = filterAndSortGames(games, "", LibrarySortMode::NameDesc);
    CHECK(games[desc[0]].name == "Zelda");

    auto tid = filterAndSortGames(games, "", LibrarySortMode::TitleIdAsc);
    CHECK(games[tid[0]].appId == 0x0100100000000000ULL);
    CHECK(games[tid[2]].appId == 0x0100300000000000ULL);

    auto byContent = filterAndSortGames(games, "", LibrarySortMode::ContentCountDesc);
    CHECK(games[byContent[0]].name == "Zelda"); // 4 contents
    CHECK(games[byContent[2]].name == "Animal Crossing"); // 1 content

    // Case-insensitive search by name and Title ID
    auto searchName = filterAndSortGames(games, "kart", LibrarySortMode::NameAsc);
    CHECK(searchName.size() == 1 && games[searchName[0]].name == "Mario Kart 8");

    auto searchTid = filterAndSortGames(games, "01003000", LibrarySortMode::NameAsc);
    CHECK(searchTid.size() == 1 && games[searchTid[0]].name == "Zelda");
}

} // namespace

int main() {
    testPathSanitization();
    testFolderConflicts();
    testMetadataSerialization();
    testDumpJobPlanningAndSeparation();
    testResultAggregationAndCancelStates();
    testLibraryFilterAndSort();

    std::cout << "NXExtract Host Unit Tests: " << g_passed << " passed, " << g_failed << " failed.\n";
    return g_failed == 0 ? 0 : 1;
}

