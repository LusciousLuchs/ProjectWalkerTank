#include "settings.hpp"
#include <algorithm>
#include <fstream>
#include <string>
#include <json.hpp>
#include "raylib.h"
#include "paths.hpp"
#include "render.hpp"
using nlohmann::json;

Settings CFG;

const char* settingsFile() {
    static std::string f;
    f = appFolder().empty() ? std::string("settings.json") : appFolder() + "/settings.json";
    return f.c_str();
}

void loadSettings() {
    std::ifstream in(settingsFile());
    if (!in) return;
    json j = json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return;
    Settings d;
    auto get = [&](const char* k, auto& v) { if (j.contains(k)) { try { j.at(k).get_to(v); } catch (...) {} } };
    int wm = (int)d.windowMode; get("windowMode", wm); CFG.windowMode = (WindowMode)std::clamp(wm, 0, 2);
    get("resW", CFG.resW); get("resH", CFG.resH);
    get("vsync", CFG.vsync); get("fpsCap", CFG.fpsCap); get("renderer", CFG.renderer);
    get("quality", CFG.quality); get("showFps", CFG.showFps); get("uiScale", CFG.uiScale);
    get("mouseSens", CFG.mouseSens); get("invertY", CFG.invertY); get("fov", CFG.fov);
    get("volMaster", CFG.volMaster); get("volUi", CFG.volUi);
    CFG.volMaster = std::clamp(CFG.volMaster, 0.0f, 1.0f); CFG.volUi = std::clamp(CFG.volUi, 0.0f, 1.0f);
    CFG.resW = std::clamp(CFG.resW, 960, 7680); CFG.resH = std::clamp(CFG.resH, 600, 4320);
    CFG.renderer = std::clamp(CFG.renderer, 0, 3); CFG.quality = std::clamp(CFG.quality, 0, 2);
    CFG.fpsCap = std::clamp(CFG.fpsCap, 0, 360);
    if (CFG.uiScale != 0) CFG.uiScale = std::clamp(CFG.uiScale, 0.75f, 2.0f);
    CFG.mouseSens = std::clamp(CFG.mouseSens, 0.2f, 4.0f); CFG.fov = std::clamp(CFG.fov, 40.0f, 90.0f);
}

void saveSettings() {
    json j;
    j["windowMode"] = (int)CFG.windowMode; j["resW"] = CFG.resW; j["resH"] = CFG.resH;
    j["vsync"] = CFG.vsync; j["fpsCap"] = CFG.fpsCap; j["renderer"] = CFG.renderer;
    j["quality"] = CFG.quality; j["showFps"] = CFG.showFps; j["uiScale"] = CFG.uiScale;
    j["mouseSens"] = CFG.mouseSens; j["invertY"] = CFG.invertY; j["fov"] = CFG.fov;
    j["volMaster"] = CFG.volMaster; j["volUi"] = CFG.volUi;
    std::ofstream(settingsFile()) << j.dump(1);
}

void applyDisplay() {
    int m = GetCurrentMonitor();
    // leave any special mode first, so each mode is entered from a plain window
    if (IsWindowFullscreen()) ToggleFullscreen();
    if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ToggleBorderlessWindowed();
    Vector2 mp = GetMonitorPosition(m);
    int mw = GetMonitorWidth(m), mh = GetMonitorHeight(m);
    int w = mw > 0 ? std::min(CFG.resW, mw) : CFG.resW, h = mh > 0 ? std::min(CFG.resH, mh) : CFG.resH;
    switch (CFG.windowMode) {
    case WindowMode::Windowed:
        SetWindowSize(w, h);
        SetWindowPosition((int)mp.x + std::max(0, (mw - w) / 2), (int)mp.y + std::max(0, (mh - h) / 2));
        break;
    case WindowMode::Borderless:
        ToggleBorderlessWindowed();
        ClearWindowState(FLAG_WINDOW_TOPMOST);   // (raylib keeps it over everything on Alt+Tab otherwise)
        break;
    case WindowMode::Fullscreen:
        SetWindowSize(CFG.resW, CFG.resH);
        ToggleFullscreen();
        break;
    }
    if (CFG.vsync) SetWindowState(FLAG_VSYNC_HINT); else ClearWindowState(FLAG_VSYNC_HINT);
    SetTargetFPS(CFG.fpsCap);
}

void applyGraphics() { rnd::setQualityLevel(CFG.quality); }

float uiScaleNow() {
    if (CFG.uiScale > 0) return CFG.uiScale;
    return std::max(1.0f, GetScreenHeight() / 900.0f);   // the layout is made for 1440 x 810: bigger screens, bigger UI
}
