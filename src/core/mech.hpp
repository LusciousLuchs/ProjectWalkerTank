#pragma once
#include <string>
#include <vector>
#include "factions.hpp"
#include "rng.hpp"

// ---------------------------------------------------------------- chassis (the five walker classes)
enum class ChassisId { Biped = 0, Tripod, Quad, Hexapod, Octopod, COUNT };
constexpr int CHASSIS_COUNT = (int)ChassisId::COUNT;

struct Hardpoint {
    const char* label;
    float x, y, z;   // hull-local metres: x right, y up, z forward, from the hull centre
    int size;        // 0 small, 1 medium, 2 large: the biggest weapon that fits
};

struct Chassis {
    ChassisId id;
    const char* name;
    const char* role;
    const char* desc;
    int legs;
    float hullW, hullH, hullL;   // hull box, metres
    float hullY;                 // hull centre height above the ground, standing
    float legLen;                // hip to foot, total
    float hipRadius;             // legs attach on this ring under the hull
    float stride;                // metres a foot moves per step
    float radius;                // collision radius
    float height;                // total height (hit volume)
    float mass;                  // tonnes, bare
    float maxMass;               // tonnes the legs carry at full speed
    float armorMass;             // tonnes of armour at the "standard" tier
    float armor;                 // armour points at the "standard" tier
    float structure;             // internal structure points
    float speed;                 // m/s at rated load
    float turn;                  // deg/s, legs
    float torsoTurn;             // deg/s, torso
    float power;                 // reactor output, MW, standard reactor
    float cooling;               // base heat dissipation / s
    float cost;                  // requisition, thousands
    std::vector<Hardpoint> hardpoints;
};
const Chassis& chassis(ChassisId id);
const Chassis& chassis(int id);

// ---------------------------------------------------------------- weapons
enum class FireKind { Bullet = 0, Beam, Rail, Rocket, Missile, Artillery };

struct WeaponDef {
    const char* id;
    const char* name;
    const char* desc;
    int size;                // 0 S, 1 M, 2 L
    FireKind kind;
    float mass, power, heat; // tonnes, MW while firing, heat per volley
    float damage;            // per projectile
    int   count;             // projectiles per volley
    float cooldown;          // s between volleys
    float range;             // m
    float speed;             // m/s
    float spread;            // degrees, base
    float splash;            // blast radius m (0 = none)
    int   ammo;              // volleys, -1 = unlimited
    float homing;            // rad/s turn for guided
    float cost;              // thousands
    int   exclusive;         // faction id, or -1 = anyone
    float color[3];
};
const std::vector<WeaponDef>& weaponList();
const WeaponDef* findWeapon(const std::string& id);
bool weaponAllowed(const WeaponDef& w, FactionId f);
// faction damage multiplier for a weapon: cannon (guns, rails, artillery), energy (lasers) or missile (rockets, missiles)
float damageMul(const TechProfile& t, FireKind k);
// how well a weapon type does against shields and against armour
float vsShield(FireKind k);
float vsArmor(FireKind k);

// ---------------------------------------------------------------- a design: everything the player makes
enum Detail { D_SKIRTS = 1, D_SHOULDER = 2, D_ANTENNA = 4, D_EXHAUST = 8, D_MAST = 16, D_VENTS = 32,
              D_TOES = 64, D_SPIKES = 128, D_FLOODLIGHT = 256, D_CAGE = 512 };

struct Mount { int hardpoint = 0; std::string weapon; int group = 1; };   // group 1 = left click, 2 = right click

struct MechDesign {
    std::string name = "Unnamed";
    int faction = 0;
    int chassis = 0;
    // build
    int armorTier = 1;        // 0 light, 1 standard, 2 heavy, 3 bulwark
    int reactorTier = 1;      // 0 compact, 1 standard, 2 overdriven
    int shieldTier = 1;       // 0 none, 1 standard, 2 heavy
    int heatSinks = 2;
    std::vector<Mount> mounts;
    // look
    int hullStyle = 0;        // 0 angular, 1 rounded, 2 slab, 3 wedge
    int cockpit = 0;          // 0 visor, 1 bubble, 2 slit, 3 twin-eye
    int legStyle = 0;         // 0 digitigrade, 1 pillar, 2 spindly
    int pattern = 0;          // 0 solid, 1 split, 2 stripes, 3 camo, 4 hazard trim
    int emblem = 1;           // 0 none, 1 star, 2 crescent, 3 hex, 4 chevrons, 5 circle
    int plating = 1;          // 0..3 extra armour plates drawn on the hull
    int details = D_SHOULDER | D_VENTS;
    float primary[3] = {0.5f, 0.5f, 0.5f}, secondary[3] = {0.2f, 0.2f, 0.2f}, accent[3] = {0.9f, 0.7f, 0.2f};
    std::string number = "01";
};

struct MechStats {
    float mass = 0, maxMass = 0, loadRatio = 0;
    float armor = 0, structure = 0;
    float shield = 0, shieldRegen = 0, shieldDelay = 3;   // points, points/s, seconds without hits before it recharges
    float shieldPower = 0;
    float speed = 0, turn = 0, torsoTurn = 0;
    float power = 0, powerUse = 0, powerFactor = 1;
    float heatCap = 0, cooling = 0, heatPerSec = 0;
    float dps = 0, alpha = 0, avgRange = 0, maxRange = 0;
    float cost = 0;
    int   weapons = 0;
    std::vector<std::string> warnings;
};

MechStats computeStats(const MechDesign& d);
const WeaponDef* mountWeapon(const MechDesign& d, int hardpoint);   // nullptr if empty
void setMount(MechDesign& d, int hardpoint, const std::string& weaponId);   // "" clears
void applyLivery(MechDesign& d, FactionId f);                       // default colours of a faction
MechDesign autoDesign(FactionId f, ChassisId c, Rng& rng, int quality /*0..2*/);

// saving
std::string designToJson(const MechDesign& d);
bool designFromJson(const std::string& text, MechDesign& out);
