#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "raylib.h"
#include "rlImGui.h"
#include "imgui.h"
#include "game.hpp"
#include "ui.hpp"
#include "paths.hpp"
#include "updater.hpp"
#include "hulledit.hpp"
#include "uisound.hpp"
#include "version.hpp"
#include "settings.hpp"
#ifdef WALKER_BGFX
extern "C" void rlBgfxPrefer(int renderer);
#endif

// Command line (for screenshots and tests):
//   --shot out.png --frames N --scene menu|settings|hangar|battle --faction F --legs L --size S --enemy F --seed S --window WxH
//   --scene lineup (one of each support unit parked in front of the walker); --scene squads (one squad per faction)
//   --scene camppick | camphub | research | operation (a campaign, with --faction F; --op N; --tier T researches
//           everything up to tier T first)
//   --tanks N --infantry N --helis N --jets N --hold --three F   (sandbox battle options)
//   --weapon ID   put that weapon on the first two hardpoints (hangar and battle scenes)
//   --demo   the player's mech fights by AI
//   --hull N  (hangar) the hull editor open on a shaped hull: 0 a plate picked, 1 thickness colours, 2 corners, 3 weapons
int main(int argc, char** argv) {
    const char* shot = nullptr; const char* weapon = nullptr; int frames = 0; const char* scene = "menu";
    int fac = 0, ch = -1, sz = -1, enemy = 1, seed = 3, W = 1440, H = 810, tabArg = 0, count = 3;
    float pitch = -99; bool demo = false, hold = false, windowArg = false; int hullDemo = -1, op = 0, tier = 0, three = -1, tanks = 0, infantry = 0, helis = 0, jets = 0;
    for (int i = 1; i < argc; i++) {
        auto is = [&](const char* s) { return !strcmp(argv[i], s) && i + 1 < argc; };
        if (is("--shot")) shot = argv[++i];
        else if (is("--frames")) frames = atoi(argv[++i]);
        else if (is("--scene")) scene = argv[++i];
        else if (is("--faction")) fac = atoi(argv[++i]);
        else if (is("--chassis") || is("--legs")) ch = atoi(argv[++i]);
        else if (is("--size")) sz = atoi(argv[++i]);
        else if (is("--enemy")) enemy = atoi(argv[++i]);
        else if (is("--seed")) seed = atoi(argv[++i]);
        else if (is("--count")) count = atoi(argv[++i]);
        else if (is("--tab")) tabArg = atoi(argv[++i]);
        else if (is("--window")) { sscanf(argv[++i], "%dx%d", &W, &H); windowArg = true; }
        else if (is("--op")) op = atoi(argv[++i]);
        else if (is("--pitch")) pitch = (float)atof(argv[++i]);
        else if (is("--tier")) tier = atoi(argv[++i]);
        else if (is("--tanks")) tanks = atoi(argv[++i]);
        else if (is("--infantry")) infantry = atoi(argv[++i]);
        else if (is("--helis") || is("--gunships")) helis = atoi(argv[++i]);
        else if (is("--jets")) jets = atoi(argv[++i]);
        else if (is("--three")) three = atoi(argv[++i]);
        else if (is("--weapon")) weapon = argv[++i];
        else if (is("--hull")) hullDemo = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--hold")) hold = true;
        else if (!strcmp(argv[i], "--demo")) demo = true;
    }
    initAppFolder();
    update::cleanup();   // the program file the last update moved aside
    // (always: updates aren't optional; not for screenshot runs, unless testing the updater)
    if (!shot || std::getenv("WALKER_UPDATE_API")) update::start();
    if (!shot) loadSettings();   // (screenshots use the defaults, so they come out the same everywhere)
    if (!windowArg && CFG.windowMode == WindowMode::Windowed) { W = CFG.resW; H = CFG.resH; }
#ifdef WALKER_BGFX
    rlBgfxPrefer(CFG.renderer);
#endif
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | (CFG.vsync ? FLAG_VSYNC_HINT : 0));
    InitWindow(W, H, (std::string("Project Walker ") + version::text()).c_str());
    SetWindowMinSize(960, 600);
    SetExitKey(KEY_NULL);
    SetTargetFPS(CFG.fpsCap);
    if (!shot && CFG.windowMode != WindowMode::Windowed) applyDisplay();
    if (!std::getenv("WALKER_GFX")) applyGraphics();
    if (!shot) uisound::init();   // (screenshot runs are silent)
    rlImGuiSetup(true);
    ImGui::GetIO().IniFilename = nullptr;
    uiSetup();
    G.init(); G.demo = demo;
    G.bcfg.enemyFaction = enemy; G.bcfg.seed = seed; G.bcfg.enemyCount = count;
    G.bcfg.tanks = tanks; G.bcfg.infantry = infantry; G.bcfg.helis = helis; G.bcfg.jets = jets; G.bcfg.hold = hold; G.bcfg.enemyFaction2 = three; G.bcfg.enemyCount2 = three >= 0 ? 2 : 0;
    (void)tabArg;
    if (!strcmp(scene, "settings")) uiOpenSettings();
    else if (!strcmp(scene, "camppick")) G.mode = Mode::CampPick;
    else if (!strcmp(scene, "camphub") || !strcmp(scene, "research") || !strcmp(scene, "operation")) {
        G.startCampaign(fac, true);
        if (tier > 0) {   // research everything up to that tier, and give the walker a frame from it
            G.camp.rp = 1000;
            for (int t = 1; t <= tier; t++) for (auto& it : researchTree((FactionId)fac)) if (it.tier == t) G.camp.research(it.id);
            G.camp.rp = 7;
            Rng r(5); int legs = std::min(tier, 4);
            MechDesign d = autoDesign((FactionId)fac, (ChassisId)legs, SizeId::Medium, r, 1, G.camp.unlocks());
            d.name = G.design.name; G.design = G.camp.design = d;
        }
        for (int i = 0; i < op; i++) G.camp.win(i);
        G.op = op;
        if (!strcmp(scene, "research")) G.hubTab = 1;
        if (!strcmp(scene, "operation")) G.startOperation(op);
    }
    else if (!strcmp(scene, "codex")) G.mode = Mode::Codex;
    else if (!strcmp(scene, "hangar") || !strcmp(scene, "battle") || !strcmp(scene, "setup")) {
        G.enterHangar(fac);
        if (ch >= 0 || sz >= 0) {   // fill the new frame with something sensible
            if (ch < 0) ch = G.design.legType;
            if (sz < 0) sz = defaultSize(ch);
            G.design.legType = ch; G.design.size = sz; G.design.mounts.clear();
            Rng r(11); MechDesign d = autoDesign((FactionId)fac, (ChassisId)ch, (SizeId)sz, r, 1);
            G.design.mounts = d.mounts; G.design.hullStyle = d.hullStyle; G.design.cockpit = d.cockpit; G.design.legStyle = d.legStyle;
            G.design.details = d.details; G.design.plating = d.plating; G.design.pattern = d.pattern; G.design.emblem = d.emblem; G.design.number = d.number;
        }
        if (weapon) { setMount(G.design, 0, weapon); setMount(G.design, 1, weapon); }
        if (!strcmp(scene, "setup")) G.mode = Mode::Setup;
        if (hullDemo >= 0) { hulledit::demo(G.design, hullDemo); uiOpenTab(1); }
        if (!strcmp(scene, "battle")) G.startBattle();
    }
    else if (!strcmp(scene, "lineup")) {   // one of each support unit parked in front of the camera
        G.enterHangar(fac);
        G.bcfg.enemyCount = 1; G.bcfg.tanks = 1; G.bcfg.infantry = 2; G.bcfg.helis = 1; G.bcfg.jets = 1;
        G.startBattle();
    }
    else if (!strcmp(scene, "squads")) {   // one infantry squad of each faction in a row in front of the camera
        G.enterHangar(fac);
        G.bcfg.enemyCount = 1; G.bcfg.infantry = 6;
        G.startBattle();
    }
    if (pitch > -90) G.camPitch = pitch;
    int frame = 0;
    while (!WindowShouldClose() && !G.quit) {
        if (IsKeyPressed(KEY_F11)) {   // full screen and back
            CFG.windowMode = CFG.windowMode == WindowMode::Windowed ? WindowMode::Borderless : WindowMode::Windowed;
            applyDisplay(); saveSettings();
        }
        float dt = GetFrameTime();
        if (shot) dt = 1.0f / 60.0f;   // fixed step so screenshots are reproducible
        G.update(dt);
        if (!strcmp(scene, "lineup") && G.mode == Mode::Battle) {
            Battle& b = G.battle; const Mech& p = b.mechs[0];
            b.mechs[1].x = p.x + 400; b.mechs[1].z = p.z + 400;
            float fx = std::sin(p.legYaw), fz = std::cos(p.legYaw), rx = fz, rz = -fx;   // forward and to the side
            const float place[5][3] = {{-22, 55, 0}, {12, 40, 0}, {22, 48, 0}, {-12, 85, 18}, {8, 62, 13}};   // side, ahead, up
            for (size_t i = 0; i < b.units.size() && i < 5; i++) {
                Unit& u = b.units[i];
                u.pos = {p.x + fx * place[i][1] + rx * place[i][0], place[i][2], p.z + fz * place[i][1] + rz * place[i][0]};
                u.yaw = u.turret = p.legYaw + 3.1416f + (i == 4 ? 0.9f : 0.3f); u.cd = u.cd2 = 5; u.hp = u.hpMax;
                u.vel = {std::sin(u.yaw) * (i == 4 ? 30.0f : 0.0f), 0, std::cos(u.yaw) * (i == 4 ? 30.0f : 0.0f)};
            }
        }
        if (!strcmp(scene, "squads") && G.mode == Mode::Battle) {
            Battle& b = G.battle; const Mech& p = b.mechs[0];
            b.mechs[1].x = p.x + 400; b.mechs[1].z = p.z + 400;
            float fx = std::sin(p.legYaw), fz = std::cos(p.legYaw), rx = fz, rz = -fx;
            for (size_t i = 0; i < b.units.size() && i < 6; i++) {
                Unit& u = b.units[i];
                float side = ((int)i - 2.5f) * 9.0f, ahead = 34 + (i % 2) * 6;
                u.pos = {p.x + fx * ahead + rx * side, 0, p.z + fz * ahead + rz * side};
                u.faction = (int)i; u.atgm = true; u.hp = u.hpMax; u.cd = u.cd2 = 5; u.vel = {0, 0, 0};
                u.yaw = p.legYaw + 3.1416f + 0.5f;
            }
        }
        BeginDrawing();
        G.draw3D();
        rlImGuiBegin();
        rlImGuiSetContentScale(uiScaleNow());   // the whole interface, bigger on bigger screens
        uiFrame();
        uisound::frame();
        rlImGuiEnd();
        EndDrawing();
        frame++;
        if (shot && frame >= frames) { TakeScreenshot(shot); break; }
    }
    if (!shot && CFG.windowMode == WindowMode::Windowed && !IsWindowMaximized()) {   // the window's size for next time
        CFG.resW = GetScreenWidth(); CFG.resH = GetScreenHeight(); saveSettings();
    }
    uisound::shutdown();
    rlImGuiShutdown();
    CloseWindow();
    return 0;
}
