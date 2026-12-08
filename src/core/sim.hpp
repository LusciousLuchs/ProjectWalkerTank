#pragma once
#include <vector>
#include <cmath>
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
    float revealT = 0;            // seconds a Tianxia jammer stays visible after firing
    unsigned seenBy = 0;          // teams whose sensors see this walker right now (bit per team)
    float lastX = 0, lastZ = 0, lastT = -99;   // AI: where it last saw an enemy, and when
    float heat = 0; bool overheated = false;
    float hitFlash = 0, damageDealt = 0; int kills = 0, unitKills = 0;
    float walkDist = 0;           // metres walked: drives the gait animation
    std::vector<WeaponState> weapons;
    // AI
    int target = -1; int faction = 0; float strafeDir = 1, strafeTimer = 0, thinkTimer = 0, wantRange = 100;
    float aimErrYaw = 0, aimErrPitch = 0, errTimer = 0;
    int aiMode = 0;                // tactical AI: 0 fight, 1 take cover, 2 fall back
    float modeT = 0, coverX = 0, coverZ = 0, blockedT = 0;
    float slow = 1;               // leg damage slowdown
    int   stage = 0;              // structure damage stages passed
};

enum class ProjKind { Bullet, Beam, Rail, Rocket, Missile, Shell, Plasma };
struct Projectile {
    V3 pos, vel, prev;
    int owner = 0, team = 0, target = -1;   // owner: a walker's index, or -2 - i for support unit i
    int targetUnit = -1;               // guided at a support unit (SAMs: an aircraft)
    int seekerTier = 1;                // anti-air: the missile's tier (better seekers ignore flares more)
    bool decoyChecked = false;
    float damage = 0, splash = 0, life = 0, homing = 0, gravity = 0;
    float fire = 0;                    // incendiary: leaves a fire where it bursts
    bool antiAir = false;              // SAMs and flak: hunt aircraft, pass walkers and ground units by
    bool lobbed = false;               // arcing over cover: doesn't hit aircraft
    ProjKind kind = ProjKind::Bullet;
    FireKind src = FireKind::Bullet;   // the weapon type, for shield/armour effects
    float color[3] = {1, 1, 1};
    bool dead = false;
};

struct Obstacle { float x, z, r, h; };

enum class FxKind { Muzzle, Spark, Explosion, Smoke, Wreck, Orbital, ShieldHit, Melee };

// ground set alight by incendiaries (Sankofa): walkers of other teams inside burn and heat up
struct Fire { V3 pos; float r = 5, t = 6, strength = 1; int owner = 0, team = 0; };
// Support units: NPCs (only walkers are player-controlled). They fight on the enemy's side and go for the nearest
// walker they can see. Older main battle tanks and infantry squads on the ground; stealth attack helicopters with
// ATGMs and stealth fighter jets in the air. Stealth aircraft only show on sensors close in or just after they fire,
// unless an anti-air weapon's own seeker finds them (better at higher tiers). Numbers are placeholders.
enum class UnitKind { Tank = 0, Infantry, Heli, Jet };
constexpr int UNIT_KINDS = 4;
struct UnitDef {
    const char* name;
    float hp, speed, alt, radius, height;
    float stealth;      // stealth aircraft: seen only this close (m) or just after firing; 0 = normal sensors
    float range, cooldown, damage;
};
const UnitDef& unitDef(UnitKind k);
inline bool isAir(UnitKind k) { return k == UnitKind::Heli || k == UnitKind::Jet; }
struct Unit {
    UnitKind kind = UnitKind::Tank;
    V3 pos, vel;
    int team = 1, faction = 0;
    float hp = 0, hpMax = 0, cd = 2, cd2 = 0, yaw = 0, turret = 0, orbit = 1, hitFlash = 0, revealT = 0;
    bool alive = true, atgm = false;   // infantry: the squad carries an ATGM team
    unsigned seenBy = 0;               // teams whose sensors see it (bit per team)
    int men() const { return isAir(kind) || kind == UnitKind::Tank ? 1 : std::max(0, (int)std::ceil(hp / std::max(1.0f, hpMax) * 6.0f - 1e-4f)); }
};
// Each faction's infantry (placeholders, like every number): its own look (app/game.cpp) and heavy weapon, carried by
// every other squad. Heavy weapons: 0 an ATGM, 1 an incendiary rocket (leaves a fire), 2 an anti-materiel rifle.
struct InfantryKit {
    const char* name; const char* heavy;
    float hpMul, speedMul;
    float seenAt;        // enemies see the squad within this (metres; firing gives it away for 2.5 s)
    float spot;          // how far the squad itself spots walkers (Pact drones see further)
    int weapon; float range, damage, cooldown, speed, homing, splash, fire;
};
const InfantryKit& infantryKit(int faction);
constexpr float INFANTRY_SENSOR = 220;   // squads in the grass are hard to spot
constexpr float FLARE_RANGE = 80;        // an aircraft pops flares at a missile this close
constexpr float CRUSH_DPS = 250;         // a walker stepping on infantry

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
    int enemyFaction2 = -1, enemyCount2 = 0;   // a second enemy (team 2), hostile to everyone: a three-way battle
    Unlocks enemyUnlocks, enemyUnlocks2;       // what the enemies may build (sandbox: everything their faction has)
    int tanks = 0, infantry = 0, helis = 0, jets = 0;   // enemy (team 1) support units: tanks, squads, aircraft
    bool hold = false;      // objective: hold the zone in the middle for holdSeconds (or destroy everyone)
    float holdSeconds = 90, holdRadius = 45;
    bool budget = true;     // scale the enemy count by faction cost
    int difficulty = 1;     // 0 easy (the basic AI), 1 normal, 2 hard (the tactical AI)
    unsigned basicAiTeams = 0;   // (tests, walker_balance ai) teams that use the basic AI whatever the difficulty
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
    std::vector<Fire> fires;
    std::vector<Unit> units;       // support units (NPCs)
    float holdTime = 0; bool contested = false;   // the hold objective
    std::vector<Fx> fx;            // spawned this step; the app drains it
    std::vector<std::string> log;  // kill feed
    bool autopilot = false;        // the player's mech fights by AI (demos, screenshots, tests)
    float time = 0;
    int winner = -1;               // -1 running, 0 player won, 1 player lost
    int teamFaction[3] = {0, 0, 0};
    float spawnX[3] = {0, 0, 0}, spawnZ[3] = {0, 0, 0};
    Rng rng;

    void init(const BattleConfig& c);
    void step(float dt, const PlayerInput& in);
    Mech* player() { return mechs.empty() ? nullptr : &mechs[0]; }
    int liveEnemies() const;       // enemy walkers (support units don't count toward victory)
    int liveUnits(int kind = -1) const;   // enemy support units still fighting (of one kind, or all)
    // geometry shared with the renderer
    V3 muzzleWorld(const Mech& m, int hardpoint) const;
    bool callOrbital(Mech& m, V3 target);
    bool callAir(Mech& m, V3 target);
    // sensors: does `team` see this walker? (range, Tianxia jamming, the Pact's opening reveal)
    bool sees(int team, const Mech& t) const;
    float reconLeft(int team) const;   // seconds of the Pact's opening map reveal still running
    bool seesUnit(int team, const Unit& u) const;
    // can this walker's weapon fire at that aircraft? (its side's sensors see it, or the weapon's own seeker does)
    bool canLock(const Mech& m, const WeaponDef& w, const Unit& u) const;
    std::string ownerName(int owner) const;   // for the kill feed
};

int fieldedCount(int baseCount, int faction, bool budget);

// Solve a launch direction for an arcing shell. Returns false when out of range.
bool solveArc(float speed, float g, float dist, float dh, float& pitch, bool low = false);
