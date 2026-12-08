#pragma once
#include <string>
#include <vector>
#include "sim.hpp"
#include "campaign.hpp"
#include "mechgfx.hpp"
#include "raylib.h"

enum class Mode { Menu, Hangar, Setup, Battle, Codex, CampPick, CampHub };

struct Particle {
    V3 pos, vel; float life = 0, maxLife = 1, size = 1, grow = 0; Col c; bool glow = false; float drag = 0;
};

struct Game {
    Mode mode = Mode::Menu;
    // the design in the workshop
    MechDesign design;
    int tab = 0;
    std::string saveName = "my_mech";
    std::vector<std::string> saved;
    std::string message;               // short status line in the workshop
    // hangar view
    float hYaw = 0.6f, hPitch = 0.22f, hDist = 0; bool autoRotate = true, walkPreview = true, firstFrame = true;
    MechVis hVis; float hWalkZ = 0, time = 0;
    // battle
    BattleConfig bcfg;
    Battle battle;
    std::vector<MechVis> vis;
    std::vector<Particle> parts;
    struct Wreck { float x, z, r; float t; };
    std::vector<Wreck> wrecks;
    struct Decal { float x, z, r, yaw, life, maxLife; int kind; };   // 0 scorch mark, 1 footprint
    std::vector<Decal> decals;
    struct Beam { float x, z, r, t; };
    std::vector<Beam> beams;
    float camYaw = 0, camPitch = 0.35f; bool paused = false;
    PlayerInput input;
    std::vector<std::string> feed; std::vector<float> feedAge;
    float shake = 0;
    Camera3D cam{};
    int screenW = 1280, screenH = 720;
    bool quit = false;
    bool demo = false;                 // autopilot battles (screenshots)
    // the campaign (when inCampaign, the hangar edits camp.design and only shows what's researched)
    bool inCampaign = false;
    Campaign camp;
    int op = 0;                        // the operation selected / being fought
    int lastReward = -1;               // research points the last battle earned (-1: not a campaign win)
    int hubTab = 0;
    int sandboxFaction = 0;            // whose colours and trait a sandbox walker has (changed in the workshop)

    void init();
    void update(float dt);
    void draw3D();
    void startBattle();
    void enterHangar(int faction);
    void saveDesign(); void refreshSaved(); void loadDesign(const std::string& name);
    Unlocks unlocks() const { return inCampaign ? camp.unlocks() : Unlocks(); }
    // campaign
    void startCampaign(int faction, bool fresh);   // load the faction's save (or begin it) and open the hub
    bool campaignSaved(int faction, Campaign* out = nullptr) const;
    void saveCampaign();
    void startOperation(int i);
    void leaveCampaign();
    V3 aimPoint(bool& hit);
    void spawnFx(float dt);
};
MechDesign starterDesign(int faction);
extern Game G;
