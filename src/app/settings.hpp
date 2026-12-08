// Project Walker - the player's settings: display, graphics, interface size, camera and mouse.
// Saved as settings.json in the player's folder (Documents/OAB Foundry/Project Walker). No setting changes the battle
// rules: they only change how the game is shown and controlled.
#pragma once

enum class WindowMode { Windowed, Borderless, Fullscreen };

struct Settings {
    // display
    WindowMode windowMode = WindowMode::Windowed;
    int resW = 1440, resH = 810;     // the window's size (windowed) or the video mode (fullscreen)
    bool vsync = true;
    int fpsCap = 60;                 // 0: no cap
    int renderer = 0;                // 0 automatic (Vulkan first), 1 Vulkan, 2 DirectX 12, 3 OpenGL (after a restart)
    // graphics
    int quality = 0;                 // 0 high, 1 medium (no ambient occlusion, smaller shadows), 2 low (no shadows or glow)
    bool showFps = false;
    // sound (0..1)
    float volMaster = 0.8f, volUi = 0.7f;
    // interface
    float uiScale = 0;               // 0: automatic (bigger on bigger screens), else 0.75 .. 2
    // battle camera and mouse
    float mouseSens = 1.0f;          // 1 = the default turn rate
    bool invertY = false;
    float fov = 55;                  // vertical field of view in battle, degrees
};
extern Settings CFG;

void loadSettings();
void saveSettings();
void applyDisplay();                 // window mode, size, vsync, frame cap
void applyGraphics();                // graphics quality (after the renderer started)
float uiScaleNow();                  // the interface's size this frame (automatic or the player's)
const char* settingsFile();
