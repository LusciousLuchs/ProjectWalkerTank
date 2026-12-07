#pragma once
#include "draw3d.hpp"
#include "mech.hpp"

// How a mech looks: built from its design, posed from the simulation.
struct Foot { V3 planted, from, to; float t = 0; bool stepping = false; };
struct MechVis {
    std::vector<Foot> feet;
    bool init = false;
    float bob = 0;
};
struct MechPose {
    float x = 0, z = 0, legYaw = 0, torsoYaw = 0, vx = 0, vz = 0, speed = 0, walkDist = 0, time = 0, flash = 0;
    bool wreck = false;
    const std::vector<bool>* hpDestroyed = nullptr;     // indexed by hardpoint
    float heat01 = 0;
};
void updateGait(MechVis& v, const MechDesign& d, const MechPose& p, float dt);
void drawMech(const MechDesign& d, const MechVis& v, const MechPose& p);
void drawWeaponModel(const WeaponDef& w, Col primary, Col secondary, Col dark, float glow);   // at the current transform, facing +z
void drawEmblemPreview(int emblem);   // unused helper kept for UI thumbnails
