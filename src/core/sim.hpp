#pragma once
#include <vector>
#include <string>
#include "mech.hpp"

// The battle, with no graphics. The app draws what this produces; the tests run it headless.
struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float len3(V3 a);
V3 norm3(V3 a);

struct WeaponState {
    int mountIndex = 0;      // index into design.mounts
    const WeaponDef* def = nullptr;
    int hardpoint = 0;
    int group = 1;
    float cooldown = 0;
    int ammo = -1;
    bool destroyed = false;
};

struct Mech {
    int id = 0, team = 0;
    bool player = false, alive = true;
    MechDesign design;
    MechStats stats;
    float x = 0, z = 0;           // ground position
    float legYaw = 0, torsoYaw = 0;   // radians; yaw 0 faces +z, positive turns toward +x
    float vx = 0, vz = 0;         // velocity
    float speedNow = 0;
    float armor = 0, armorMax = 0, structure = 0, structureMax = 0;
    float shield = 0, shieldMax = 0, sinceHit = 99, shieldFlash = 0;
    float orbitalCd = 0, airCd = 0;   // seconds until the support call is ready (factions with tech.orbital / airSupport)
    float heat = 0; bool overheated = false;
    float hitFlash = 0, damageDealt = 0; int kills = 0;
    float walkDist = 0;           // metres walked: drives the gait animation
    std::vector<WeaponState> weapons;
    // AI
    int target = -1; float strafeDir = 1, strafeTimer = 0, thinkTimer = 0, wantRange = 100;
    float aimErrYaw = 0, aimErrPitch = 0, errTimer = 0;
    float slow = 1;               // leg damage slowdown
    int   stage = 0;              // structure damage stages passed
};

enum class ProjKind { Bullet, Beam, Rail, Rocket, Missile, Shell };
struct Projectile {
    V3 pos, vel, prev;
    int owner = 0, team = 0, target = -1;
    float damage = 0, splash = 0, life = 0, homing = 0, gravity = 0;
    ProjKind kind = ProjKind::Bullet;
    FireKind src = FireKind::Bullet;   // the weapon type, for shield/armour effects
    float color[3] = {1, 1, 1};
    bool dead = false;
};

struct Obstacle { float x, z, r, h; };

enum class FxKind { Muzzle, Spark, Explosion, Smoke, Wreck, Orbital, ShieldHit };
struct Fx { FxKind kind; V3 pos; float size; float color[3]; };

// support calls: an orbital strike lands after a warning; an air strike sends bombers over the target
struct Strike { V3 target; float t = 0; int owner = 0, team = 0; };
struct Aircraft { V3 pos, vel, target; int owner = 0, team = 0, bombs = 5; float dropT = 0, life = 12; };
constexpr float ORBITAL_DELAY = 2.8f, ORBITAL_RADIUS = 16, ORBITAL_DAMAGE = 320, ORBITAL_CD = 50, AIR_CD = 30;

struct BattleConfig {
    MechDesign player;
    bool supportForAll = false;   // (tests) everyone may call orbital and air strikes, whatever their faction
    int enemyFaction = 0;
    int enemyCount = 3;     // for a baseline-cost faction; cheaper factions field more (see fieldedCount)
    bool budget = true;     // scale the enemy count by faction cost
    int difficulty = 1;     // 0 easy, 1 normal, 2 hard
    int enemyLegs = -1, enemySize = -1;   // -1: a mix; else every enemy uses this leg layout / size
    int seed = 1;
    float arena = 260;      // half-width, metres
};

struct PlayerInput {
    float move = 0, strafe = 0;      // -1..1, relative to the torso (strafe + is toward local +x: the mech's left)
    float aimYaw = 0;                // radians
    V3 aimPoint;                     // world point under the crosshair
    bool hasAim = false;
    bool fire1 = false, fire2 = false;
    bool orbital = false, airStrike = false;   // call support at aimPoint
};

struct Battle {
    BattleConfig cfg;
    std::vector<Mech> mechs;
    std::vector<Projectile> shots;
    std::vector<Obstacle> obstacles;
    std::vector<Strike> strikes;
    std::vector<Aircraft> aircraft;
    std::vector<Fx> fx;            // spawned this step; the app drains it
    std::vector<std::string> log;  // kill feed
    bool autopilot = false;        // the player's mech fights by AI (demos, screenshots, tests)
    float time = 0;
    int winner = -1;               // -1 running, 0 player won, 1 player lost
    Rng rng;

    void init(const BattleConfig& c);
    void step(float dt, const PlayerInput& in);
    Mech* player() { return mechs.empty() ? nullptr : &mechs[0]; }
    int liveEnemies() const;
    // geometry shared with the renderer
    V3 muzzleWorld(const Mech& m, int hardpoint) const;
    bool callOrbital(Mech& m, V3 target);
    bool callAir(Mech& m, V3 target);
};

int fieldedCount(int baseCount, int faction, bool budget);

// Solve a launch direction for an arcing shell. Returns false when out of range.
bool solveArc(float speed, float g, float dist, float dh, float& pitch);
