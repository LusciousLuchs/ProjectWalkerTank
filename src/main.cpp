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
#include "version.hpp"

// Command line (for screenshots and tests):
//   --shot out.png --frames N --scene menu|pick|hangar|battle --faction F --legs L --size S --enemy F --seed S --window WxH
//   --scene camppick | camphub | research | operation (a campaign, with --faction F; --op N; --tier T researches
//           everything up to tier T first)
//   --gunships N --hold --three F   (sandbox battle options)
//   --demo   the player's mech fights by AI
int main(int argc, char** argv) {
    const char* shot = nullptr; int frames = 0; const char* scene = "menu";
    int fac = 0, ch = -1, sz = -1, enemy = 1, seed = 3, W = 1440, H = 810, tabArg = 0, count = 3;
    float pitch = -99; bool demo = false, hold = false; int op = 0, tier = 0, gunships = 0, three = -1;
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
        else if (is("--window")) sscanf(argv[++i], "%dx%d", &W, &H);
        else if (is("--op")) op = atoi(argv[++i]);
        else if (is("--pitch")) pitch = (float)atof(argv[++i]);
        else if (is("--tier")) tier = atoi(argv[++i]);
        else if (is("--gunships")) gunships = atoi(argv[++i]);
        else if (is("--three")) three = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--hold")) hold = true;
        else if (!strcmp(argv[i], "--demo")) demo = true;
    }
    initAppFolder();
    update::cleanup();   // the program file the last update moved aside
    // (always: updates aren't optional; not for screenshot runs, unless testing the updater)
    if (!shot || std::getenv("WALKER_UPDATE_API")) update::start();
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(W, H, (std::string("Project Walker ") + version::text()).c_str());
    SetWindowMinSize(960, 600);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    rlImGuiSetup(true);
    ImGui::GetIO().IniFilename = nullptr;
    uiSetup();
    G.init(); G.demo = demo;
    G.bcfg.enemyFaction = enemy; G.bcfg.seed = seed; G.bcfg.enemyCount = count;
    G.bcfg.gunships = gunships; G.bcfg.hold = hold; G.bcfg.enemyFaction2 = three; G.bcfg.enemyCount2 = three >= 0 ? 2 : 0;
    (void)tabArg;
    if (!strcmp(scene, "pick")) G.mode = Mode::Pick;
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
        if (!strcmp(scene, "setup")) G.mode = Mode::Setup;
        if (!strcmp(scene, "battle")) G.startBattle();
    }
    if (pitch > -90) G.camPitch = pitch;
    int frame = 0;
    while (!WindowShouldClose() && !G.quit) {
        float dt = GetFrameTime();
        if (shot) dt = 1.0f / 60.0f;   // fixed step so screenshots are reproducible
        G.update(dt);
        BeginDrawing();
        G.draw3D();
        rlImGuiBegin();
        float sc = std::max(1.0f, GetScreenHeight() / 900.0f);
        ImGui::GetIO().FontGlobalScale = sc;
        uiFrame();
        rlImGuiEnd();
        EndDrawing();
        frame++;
        if (shot && frame >= frames) { TakeScreenshot(shot); break; }
    }
    rlImGuiShutdown();
    CloseWindow();
    return 0;
}
