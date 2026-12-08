// Project Walker (Godot) - WalkerBattle: a whole battle. The rules (core/sim) run at 120 Hz; the world is drawn by the
// game's own model code into meshes each frame; GDScript gives it the player's controls and reads `hud()` to draw the
// HUD. It owns the chase camera (the world's look and its lights it leaves to the scene, through `look()`).
#pragma once
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include "sim.hpp"
#include "mechgfx.hpp"
#include "draw3d.hpp"
#include "rng.hpp"

namespace walker {
class WalkerBattle : public godot::Node3D {
    GDCLASS(WalkerBattle, godot::Node3D)
public:
    struct Particle { V3 pos, vel; float life = 0, maxLife = 1, size = 1, grow = 0; Col c; bool glow = false; float drag = 0; };
    struct Wreck { float x, z, r, t; };
    struct Decal { float x, z, r, yaw, life, maxLife; int kind; };   // 0 scorch mark, 1 footprint
    struct Beam { float x, z, r, t; };
private:
    Battle battle;
    std::vector<MechVis> vis;
    std::vector<Particle> parts;
    std::vector<Wreck> wrecks;
    std::vector<Decal> decals;
    std::vector<Beam> beams;
    std::vector<std::string> feed; std::vector<float> feedAge;
    PlayerInput input;
    Rng fxRng{12345};
    float time = 0, rest = 0, shake = 0;
    float camYaw = 0, camPitch = 0.3f, fov = 55;
    bool paused = false, started = false;
    godot::Ref<godot::ArrayMesh> worldMesh, liveMesh, glowMesh, spriteMesh;
    godot::MeshInstance3D *worldNode = nullptr, *liveNode = nullptr, *glowNode = nullptr, *spriteNode = nullptr;
    godot::Camera3D* cam = nullptr;
    std::vector<godot::OmniLight3D*> lights;
    godot::Ref<godot::Material> matSolid, matSee, matAdd, matSmoke, matSpark, matDecal;
    void buildWorld();
    void spawnFx(float dt);
    void emit(V3 p, V3 v, float life, float size, float grow, Col c, bool glow, float drag = 0);
    float frand(float a, float b) { return fxRng.range(a, b); }
    void placeCamera();
    void drawLive();
    void drawSprites();
    void placeLights();
    V3 aimFromCamera(bool& hit);
protected:
    static void _bind_methods();
public:
    WalkerBattle();
    void _ready() override;
    void _process(double delta) override;
    void start(const godot::Dictionary& cfg);
    void set_controls(float move, float strafe, bool fire1, bool fire2, bool orbital, bool air);
    void turn_camera(float dyaw, float dpitch);
    void set_paused(bool p) { paused = p; }
    bool get_paused() const { return paused; }
    void set_fov(float f) { fov = f; }
    float get_fov() const { return fov; }
    float get_cam_yaw() const { return camYaw; }
    godot::Dictionary look() const;
    godot::Dictionary hud() const;
    int winner() const { return battle.winner; }
};
}
