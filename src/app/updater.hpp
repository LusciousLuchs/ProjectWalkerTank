// Project Walker - updates itself from the GitHub releases (Windows: the zip, WinHTTP; Linux: ProjectWalker-Linux.tar.gz,
// curl and tar). Ported from PolyGun's updater.
// At start, a background thread asks GitHub for the newest release. If it's newer than this build, it downloads it,
// unpacks it and puts the new files in the game folder: the running .exe is renamed out of the way (Windows lets a
// running program be renamed, not overwritten) and the new one copied in. The player's own files (Documents/OAB
// Foundry/Project Walker) are never touched. The menu then restarts into the new version.
// The release itself is made by .github/workflows/release.yml when the version goes up.
#pragma once
#include <string>

namespace update {
enum class State { Off, Checking, UpToDate, Downloading, Installing, Installed, Failed };
struct Status {
    State state = State::Off;
    std::string latest;   // the newest release's version ("0.1.1-alpha")
    std::string note;     // what went wrong, in plain words
};
constexpr const char* REPO = "LusciousLuchs/ProjectWalkerTank";   // where releases are published (public)
void start();             // check (and if newer, download and install) in the background
Status status();
void checkNow();          // Check for updates (a button): ask again now
bool restart();           // start the new version (then quit this one)
void cleanup();           // remove the old .exe left by the last update (call at start)
// a.b.c[-stage] newer than b? (numbers only; the stage doesn't count)
bool newer(const std::string& a, const std::string& b);
}  // namespace update
