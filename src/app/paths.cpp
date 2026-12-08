// Project Walker - the player's folders (see paths.hpp). Kept apart from raylib: Windows' headers clash with its names.
#include "paths.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
std::string documentsFolder() {
    if (std::getenv("WALKER_PORTABLE")) return "";
    wchar_t w[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, w))) return "";
    return fs::path(w).u8string();
}
void openFolder(const std::string& dir) {
    std::error_code ec; fs::create_directories(fs::u8path(dir), ec);
    ShellExecuteW(nullptr, L"open", fs::u8path(dir).wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
#else
#include <unistd.h>
void openFolder(const std::string& dir) {
    std::error_code ec; fs::create_directories(dir, ec);
    if (fork() == 0) { setsid(); execlp("xdg-open", "xdg-open", dir.c_str(), (char*)nullptr); _exit(1); }
}
std::string documentsFolder() {
    if (std::getenv("WALKER_PORTABLE")) return "";
    const char* home = std::getenv("HOME");
    if (!home || !*home) return "";
    std::string h = home;
    const char* cfg = std::getenv("XDG_CONFIG_HOME");
    std::ifstream in((cfg && *cfg ? std::string(cfg) : h + "/.config") + "/user-dirs.dirs");
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("XDG_DOCUMENTS_DIR=", 0) != 0) continue;
        std::string v = line.substr(18);
        if (v.size() >= 2 && v.front() == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
        if (v.rfind("$HOME", 0) == 0) v = h + v.substr(5);
        if (!v.empty() && v != h && v != h + "/") return v;   // (a desktop with no Documents folder points it at home)
    }
    return h + "/Documents";
}
#endif

namespace {
std::string gApp, gDesigns = "designs";
}

void initAppFolder() {
    std::string doc = documentsFolder();
    std::error_code ec;
    gApp = doc.empty() ? "" : doc + "/OAB Foundry/Project Walker";
    if (!gApp.empty()) fs::create_directories(fs::u8path(gApp + "/Designs"), ec);
    if (ec) gApp.clear();   // (can't write there: everything stays in the game folder)
    gDesigns = gApp.empty() ? "designs" : gApp + "/Designs";
    if (!gApp.empty() && fs::is_directory("designs", ec)) {   // the first prototypes saved next to the game: moved over
        for (auto& e : fs::directory_iterator("designs", ec)) {
            if (!e.is_regular_file(ec)) continue;
            fs::path dst = fs::u8path(gDesigns) / e.path().filename();
            if (fs::exists(dst, ec)) continue;
            fs::copy_file(e.path(), dst, ec);
            if (!ec) fs::remove(e.path(), ec);
        }
        if (fs::is_empty("designs", ec)) fs::remove("designs", ec);
    }
}
std::string appFolder() { return gApp; }
std::string designsFolder() { return gDesigns; }
std::string campaignsFolder() { return gApp.empty() ? "campaigns" : gApp + "/Campaigns"; }
