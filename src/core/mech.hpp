#pragma once
#include <string>
#include <vector>
#include "factions.hpp"
#include "rng.hpp"
#include "vec.hpp"
#include "hull.hpp"

// ---------------------------------------------------------------- frames: leg layout x size
// A walker's frame is two separate choices: how many legs (2, 3, 4, 6, 8) and how big (light .. super-heavy).
// Size sets the tonnage, armour, reactor and hardpoints; legs trade speed and agility against carrying capacity
// and how steady a gun platform the mech is. Any combination is allowed: a super-heavy biped, a light octopod.
enum class ChassisId { Biped = 0, Tripod, Quad, Hexapod, Octopod, COUNT };   // leg layouts
constexpr int CHASSIS_COUNT = (int)ChassisId::COUNT;
enum class SizeId { Light = 0, Medium, Heavy, SuperHeavy, COUNT };
constexpr int SIZE_COUNT = (int)SizeId::COUNT;

struct Hardpoint {
    std::string label;
    float x, y, z;   // hull-local metres: x is the mech's left, y up, z forward, from the hull centre
    int size;        // 0 small, 1 medium, 2 large: the biggest weapon that fits
};

struct LegType {
    const char* name; const char* desc;
    int legs;
    float load, speed, turn, stability, mass, cost;   // multipliers against a quadruped of the same size
    float hullL, hullH, height;                       // body proportions
    int extraHardpoints;
};
struct SizeClass {
    const char* name; const char* desc;
    float hullW, hullH, hullL, hullY, legLen, stride, radius;
    float mass, maxMass, armorMass, armor, structure, speed, turn, torsoTurn, power, cooling, cost;
};
const LegType& legType(int i);
const SizeClass& sizeClass(int i);

// The resolved frame: everything the rest of the game needs to know.
struct Chassis {
    int legType, size;
    std::string name;            // e.g. "Heavy Biped"
    int legs;
    float hullW, hullH, hullL;   // hull box, metres
    float hullY;                 // hull centre height above the ground, standing
    float legLen;                // hip to foot, total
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
    float stability;             // steadiness as a gun platform: divides weapon spread
    float power;                 // reactor output, MW, standard reactor
    float cooling;               // base heat dissipation / s
    float cost;                  // requisition, thousands
    std::vector<Hardpoint> hardpoints;
};
const Chassis& chassis(int legType, int size);
struct MechDesign;
const Chassis& chassisOf(const MechDesign& d);
int defaultSize(int legType);    // the size a leg layout came in before sizes were separate (old save files)

// ---------------------------------------------------------------- weapons
// The equipment categories of the owner's design workbook (Equipment and Progression sheets). Each weapon has the
// research tier where it first appears and which factions can build it in the campaign; the sandbox has everything.
// Damage, costs and timings are placeholders (the workbook leaves the numbers open).
enum class FireKind { Bullet = 0, Beam, Rail, Rocket, Missile, Artillery, Grenade, Melee, Plasma, Sam, Flak };

constexpr unsigned FAC(FactionId f) { return 1u << (int)f; }
constexpr unsigned ALL_FACTIONS = (1u << FACTION_COUNT) - 1;

struct WeaponDef {
    const char* id;
    const char* name;
    const char* category;    // the workbook's category: "Autocannons", "Tank cannons", ...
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
    int   tier;              // research tier where it first appears (1..4)
    bool  starter;           // part of every faction's starting kit (if the faction has it at all)
    unsigned access;         // factions that build it in the campaign (FAC bits)
    float fire;              // incendiary: strength of the fire it leaves (0 = none)
    float color[3];
    float seeker = 0;        // anti-air: its own radar finds stealth aircraft this close (m), sensors or not
};
const std::vector<WeaponDef>& weaponList();
const WeaponDef* findWeapon(const std::string& id);   // also takes the ids of older versions
bool factionBuilds(const WeaponDef& w, FactionId f);
// faction damage multiplier for a weapon: cannon (guns, rails, artillery), energy (lasers, plasma) or missile
float damageMul(const TechProfile& t, FireKind k);
// how well a weapon type does against shields and against armour
float vsShield(FireKind k);
float vsArmor(FireKind k);
bool isGuided(FireKind k);      // missiles and SAMs
bool isLobbed(FireKind k);      // artillery, mortars, grenades
bool isAntiAir(FireKind k);     // SAMs and flak: can engage aircraft
bool isAirOnly(FireKind k);     // SAMs: nothing but aircraft (flak is dual-purpose)
constexpr float FLAK_GROUND_MUL = 0.65f;   // flak's armour-piercing shells against walkers and tanks, per shell
const char* kindName(FireKind k);

// What a player (or an enemy) may use: everything in the sandbox, what has been researched in the campaign.
constexpr int MAX_SHIELD = 4;   // shield generators: 0 none .. 4 the Kagami mirror array
struct Unlocks {
    bool all = true;
    std::vector<std::string> weapons;   // weapon ids
    unsigned legs = 0x1F;               // ChassisId bits
    int maxShield = MAX_SHIELD;         // highest shield generator (0 none .. 4 Kagami array)
    bool weapon(const WeaponDef& w) const;
    bool legOk(int legType) const { return all || (legs >> legType & 1); }
    bool shieldOk(int tier) const { return all || tier <= maxShield; }
};

// ---------------------------------------------------------------- a design: everything the player makes
enum Detail { D_SKIRTS = 1, D_SHOULDER = 2, D_ANTENNA = 4, D_EXHAUST = 8, D_MAST = 16, D_VENTS = 32,
              D_TOES = 64, D_SPIKES = 128, D_FLOODLIGHT = 256, D_CAGE = 512 };

struct Mount { int hardpoint = 0; std::string weapon; int group = 1; };   // group 1 = left click, 2 = right click
struct HpPlace { bool set = false; float x = 0, y = 0, z = 0; };          // a hardpoint the player moved (hull-local)

struct MechDesign {
    std::string name = "Unnamed";
    int faction = 0;
    int legType = 2;          // ChassisId: 2, 3, 4, 6 or 8 legs
    int size = 1;             // SizeId: light, medium, heavy, super-heavy
    // build
    int armorTier = 1;        // 0 light, 1 standard, 2 heavy, 3 bulwark
    int reactorTier = 1;      // 0 compact, 1 standard, 2 overdriven
    int shieldTier = 0;       // 0 none, 1 standard, 2 heavy, 3 Bulwark array, 4 Kagami mirror array (both the Empire's)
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
    // the Sprocket-style designer: the hull as shaped (empty: the frame's own, drawn in hullStyle with armorTier plates)
    HullShape hull;
    std::vector<HpPlace> hpPlace;   // by hardpoint: where the player put it (unset: the frame's place)
};
constexpr float TIER_MM[4] = {25, 45, 70, 100};   // plate thickness of light, standard, heavy and Bulwark plating
HullShape hullOf(const MechDesign& d);              // the shaped hull, or the frame's in its style (armorTier plates)
Hardpoint hardpointOf(const MechDesign& d, int i);  // a hardpoint where the player put it
void fitHullToFrame(MechDesign& d, const Chassis& from);   // after a frame change: the shaped hull and hardpoints scaled

struct MechStats {
    float mass = 0, maxMass = 0, loadRatio = 0;
    float armor = 0, structure = 0;
    float shield = 0, shieldRegen = 0, shieldDelay = 3;   // points, points/s, seconds without hits before it recharges
    float shieldPower = 0;
    bool shieldMirror = false;   // the Kagami array: lasers and plasma glance off it like bullets
    float speed = 0, turn = 0, torsoTurn = 0, stability = 1;
    float power = 0, powerUse = 0, powerFactor = 1;
    float heatCap = 0, cooling = 0, heatPerSec = 0;
    float dps = 0, alpha = 0, avgRange = 0, maxRange = 0;
    float cost = 0;
    float armorMass = 0, hullVolume = 0, plateMM = 0;   // (plateMM, hullVolume: shaped hulls only)
    int   weapons = 0;
    std::vector<std::string> warnings;
};

MechStats computeStats(const MechDesign& d);
const WeaponDef* mountWeapon(const MechDesign& d, int hardpoint);   // nullptr if empty
void setMount(MechDesign& d, int hardpoint, const std::string& weaponId);   // "" clears
void applyLivery(MechDesign& d, FactionId f);
MechDesign starterDesign(int faction);                              // the workshop's first walker: a light tripod                       // default colours of a faction
MechDesign autoDesign(FactionId f, ChassisId legs, SizeId size, Rng& rng, int quality /*0..2*/, const Unlocks& u = Unlocks());
const char* shieldName(int tier);
// the parts of a design this player hasn't got (campaign): empty when it may deploy
std::vector<std::string> lockedParts(const MechDesign& d, const Unlocks& u);

// saving
std::string designToJson(const MechDesign& d);
bool designFromJson(const std::string& text, MechDesign& out);
