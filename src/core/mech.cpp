#include "mech.hpp"
#include <algorithm>
#include <cmath>
#include <json.hpp>
using nlohmann::json;

// ====================================================================== frames
static const LegType LEGS[CHASSIS_COUNT] = {
    {"Biped", "Two legs. The fastest gait and quick on its feet, but it carries the least and rocks with every step, "
              "so its guns are the least steady.", 2, 0.85f, 1.22f, 1.15f, 0.85f, 0.92f, 0.92f, 0.80f, 1.10f, 1.06f, 0},
    {"Tripod", "Three legs. Turns on a coin and is hard to flank. A little quicker than four legs, a little less load.",
              3, 0.95f, 1.08f, 1.30f, 0.95f, 0.96f, 0.97f, 0.88f, 1.00f, 1.00f, 0},
    {"Quadruped", "Four legs. The balanced layout: a stable gun platform with no strong weakness.",
              4, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 0},
    {"Hexapod", "Six legs. Carries more and steadies the guns, with room on its long back for an extra hardpoint. "
              "Slower, and slow to turn.", 6, 1.12f, 0.88f, 0.85f, 1.10f, 1.08f, 1.10f, 1.15f, 0.95f, 0.98f, 1},
    {"Octopod", "Eight legs. The heaviest load and the steadiest gun platform, with two extra hardpoints. "
              "Slowest of all, and turns like a ship.", 8, 1.25f, 0.78f, 0.72f, 1.20f, 1.16f, 1.22f, 1.28f, 0.92f, 0.96f, 2},
};
static const SizeClass SIZES[SIZE_COUNT] = {
    {"Light", "Scout and raider frames. Quick, cheap and fragile, with a few medium guns at most.",
      2.8f, 2.1f, 3.8f, 4.8f, 4.4f, 2.6f, 2.4f,   28, 40, 3.0f, 460, 190, 15.0f, 130, 180, 10, 6.5f, 80},
    {"Medium", "Line walkers. Two large hardpoints and solid armour.",
      3.6f, 2.6f, 5.4f, 6.0f, 5.6f, 3.2f, 3.3f,   58, 82, 6.5f, 880, 370, 11.5f, 90, 125, 21, 10.5f, 170},
    {"Heavy", "Moving fortresses. Heavy armour and a battery of guns.",
      4.4f, 3.2f, 7.4f, 7.8f, 7.2f, 3.6f, 4.5f,   110, 152, 14.0f, 1600, 700, 8.2f, 62, 85, 40, 16, 300},
    {"Super-heavy", "Siege engines. Enormous, slow, and carrying the heaviest guns ever bolted to a walker.",
      5.6f, 4.2f, 10.0f, 10.2f, 9.4f, 4.2f, 6.5f, 220, 305, 30.0f, 2800, 1200, 5.8f, 44, 58, 74, 26, 590},
};
const LegType& legType(int i) { return LEGS[std::clamp(i, 0, CHASSIS_COUNT - 1)]; }
const SizeClass& sizeClass(int i) { return SIZES[std::clamp(i, 0, SIZE_COUNT - 1)]; }

// hardpoints by size, as fractions of the hull's half-width, half-height and half-length
struct HpFrac { const char* label; float fx, fy, fz; int size; };
static const std::vector<HpFrac> HP[SIZE_COUNT] = {
    { {"Right arm", -1.20f, 0.10f, 0.50f, 1}, {"Left arm", 1.20f, 0.10f, 0.50f, 1}, {"Shoulder", 0, 1.25f, 0.10f, 0} },
    { {"Right cannon", -1.17f, 0.15f, 0.50f, 2}, {"Left cannon", 1.17f, 0.15f, 0.50f, 2}, {"Roof", 0, 1.23f, 0.07f, 1},
      {"Chin", 0, -0.38f, 1.0f, 0}, {"Rear", 0, 0.69f, -0.87f, 0} },
    { {"Right cannon", -1.18f, 0.19f, 0.50f, 2}, {"Left cannon", 1.18f, 0.19f, 0.50f, 2}, {"Roof right", -0.59f, 1.19f, 0, 1},
      {"Roof left", 0.59f, 1.19f, 0, 1}, {"Chin right", -0.41f, -0.31f, 1.0f, 0}, {"Chin left", 0.41f, -0.31f, 1.0f, 0}, {"Rear", 0, 0.75f, -0.9f, 0} },
    { {"Main gun right", -1.21f, 0.38f, 0.57f, 2}, {"Main gun left", 1.21f, 0.38f, 0.57f, 2}, {"Spine", 0, 1.24f, 0, 2},
      {"Turret right", -0.71f, 1.10f, 0.42f, 1}, {"Turret left", 0.71f, 1.10f, 0.42f, 1}, {"Flank right", -1.21f, 0.29f, -0.42f, 1},
      {"Flank left", 1.21f, 0.29f, -0.42f, 1}, {"Chin", 0, -0.33f, 0.99f, 0}, {"Rear", 0, 0.86f, -0.91f, 0} },
};

static Chassis buildFrame(int l, int sz) {
    const LegType& L = LEGS[l]; const SizeClass& S = SIZES[sz];
    Chassis c;
    c.legType = l; c.size = sz; c.legs = L.legs;
    c.name = std::string(S.name) + " " + L.name;
    c.hullW = S.hullW; c.hullH = S.hullH * L.hullH; c.hullL = S.hullL * L.hullL;
    c.hullY = S.hullY * L.height; c.legLen = S.legLen * L.height; c.stride = S.stride;
    c.radius = S.radius * (0.85f + 0.15f * L.hullL); c.height = c.hullY + c.hullH * 0.5f + S.hullH * 0.35f;
    c.mass = S.mass * L.mass; c.maxMass = S.maxMass * L.load;
    c.armorMass = S.armorMass; c.armor = S.armor; c.structure = S.structure;
    c.speed = S.speed * L.speed; c.turn = S.turn * L.turn; c.torsoTurn = S.torsoTurn * L.turn;
    c.stability = L.stability; c.power = S.power; c.cooling = S.cooling; c.cost = S.cost * L.cost;
    for (auto& h : HP[sz]) c.hardpoints.push_back({h.label, h.fx * c.hullW * 0.5f, h.fy * c.hullH * 0.5f, h.fz * c.hullL * 0.5f, h.size});
    // more legs, a longer back: extra hardpoints there
    int extraSize = sz >= 2 ? 1 : 0;
    if (L.extraHardpoints == 1) c.hardpoints.push_back({"Back deck", 0, c.hullH * 0.55f, -c.hullL * 0.30f, extraSize});
    if (L.extraHardpoints == 2) {
        c.hardpoints.push_back({"Rear flank right", -c.hullW * 0.6f, -c.hullH * 0.05f, -c.hullL * 0.36f, extraSize});
        c.hardpoints.push_back({"Rear flank left", c.hullW * 0.6f, -c.hullH * 0.05f, -c.hullL * 0.36f, extraSize});
    }
    return c;
}
static const std::vector<Chassis>& frames() {
    static std::vector<Chassis> F;
    if (F.empty()) for (int l = 0; l < CHASSIS_COUNT; l++) for (int s = 0; s < SIZE_COUNT; s++) F.push_back(buildFrame(l, s));
    return F;
}
const Chassis& chassis(int l, int s) { return frames()[std::clamp(l, 0, CHASSIS_COUNT - 1) * SIZE_COUNT + std::clamp(s, 0, SIZE_COUNT - 1)]; }
const Chassis& chassisOf(const MechDesign& d) { return chassis(d.legType, d.size); }
int defaultSize(int l) { static const int m[CHASSIS_COUNT] = {0, 0, 1, 2, 3}; return m[std::clamp(l, 0, CHASSIS_COUNT - 1)]; }

// ====================================================================== weapons
// damage is per projectile; a volley is count projectiles. dps = damage*count/cooldown. Placeholder numbers.
static constexpr unsigned F_TX = FAC(FactionId::Tianxia), F_TA = FAC(FactionId::Tahaluf), F_PA = FAC(FactionId::Pact),
                          F_SA = FAC(FactionId::Sankofa), F_GC = FAC(FactionId::GranColombia), F_EM = FAC(FactionId::Empire);
static constexpr unsigned ALL = ALL_FACTIONS;
static const std::vector<WeaponDef> WEAPONS = {
 // id, name, category, desc, size, kind, mass, power, heat, damage, count, cd, range, speed, spread, splash, ammo, homing, cost,
 //   tier, starter, access, fire, colour
 // ---- tier 1
 {"mg","Heavy Machine Gun","Machine guns","Light secondary weapon. Rapid fire, short range; it can also hit aircraft.",
   0,FireKind::Bullet, 0.5f,0.3f,0.6f, 3.5f,1,0.10f,150,480,1.4f,0,-1,0,6, 1,true,ALL,0,{1.0f,0.85f,0.4f}},
 {"ac35","35 mm Autocannon","Autocannons","The basic autocannon: fast shells, reasonable range, never overheats.",
   1,FireKind::Bullet, 2.5f,0.8f,1.8f, 14,1,0.45f,300,540,0.8f,0,-1,0,18, 1,true,F_TX|F_TA|F_SA|F_GC,0,{1.0f,0.9f,0.5f}},
 {"rotary30","R-30 Rotary Cannon","Autocannons","The Brussels Pact's autocannon: a seven-barrel rotary gun that hoses a target with "
   "light shells. Wide spread, huge rate of fire.",
   1,FireKind::Bullet, 3.2f,1.0f,0.35f, 3.2f,1,0.08f,260,600,1.8f,0,-1,0,24, 1,true,F_PA,0,{1.0f,0.85f,0.35f}},
 {"chain25","Type 25 Chain Gun","Autocannons","The Empire's autocannon: a light 25 mm chain gun, accurate at long range.",
   1,FireKind::Bullet, 2.0f,0.6f,1.2f, 8,1,0.24f,340,620,0.5f,0,-1,0,18, 1,true,F_EM,0,{1.0f,0.9f,0.6f}},
 {"rockets","Rocket Pod","Unguided rockets","Twelve unguided explosive rockets. Splash helps against fast targets.",
   0,FireKind::Rocket, 1.0f,0.2f,3.0f, 4.5f,12,3.5f,230,200,5.0f,2.5f,40,0,8, 1,true,ALL & ~F_SA,0,{1.0f,0.7f,0.3f}},
 {"ember","Ember Incendiary Pod","Unguided rockets","Sankofa's rockets: ten incendiaries that leave the ground burning. "
   "Walkers in the fire take damage and heat up.",
   0,FireKind::Rocket, 1.0f,0.2f,3.0f, 3.5f,10,3.5f,220,190,5.0f,3.0f,40,0,9, 1,true,F_SA,1.0f,{1.0f,0.45f,0.15f}},
 {"sam","SAM Launcher","Anti-air","Two short-range surface-to-air missiles that hunt aircraft. Slow to turn: jets and flares "
   "beat them often. Useless against walkers.",
   0,FireKind::Sam, 0.8f,0.2f,1.0f, 45,2,6.0f,450,220,2.0f,3.0f,10,3.5f,14, 1,true,ALL,0,{0.9f,0.95f,1.0f}},
 {"flak","35 mm Flak Cannon","Anti-air","Dual-purpose twin guns. At aircraft, radar-laid shells burst at "
   "their range: no missile to decoy with flares, deadly to helicopters, hard work against jets. At walkers and tanks "
   "they fire armour-piercing shells.",
   1,FireKind::Flak, 3.2f,0.8f,2.0f, 12,2,0.45f,600,1000,1.2f,8.0f,-1,0,30, 2,false,ALL,0,{1.0f,0.85f,0.5f}, 250},
 {"sam2","Advanced SAM Launcher","Anti-air","Faster, longer-ranged missiles with better seekers: harder to decoy, and their "
   "own radar finds stealth aircraft out to 350 m.",
   0,FireKind::Sam, 1.2f,0.3f,1.5f, 75,2,5.0f,650,340,1.5f,4.0f,12,6.0f,30, 3,false,ALL,0,{0.85f,0.95f,1.0f}, 350},
 {"sam3","Long-Range SAM Battery","Anti-air","Area air defence: big, fast missiles that reach out 900 m, see stealth "
   "aircraft out to 500 m and are rarely fooled by flares.",
   1,FireKind::Sam, 3.0f,0.6f,2.5f, 75,2,7.0f,900,450,1.0f,5.0f,10,9.0f,55, 4,false,ALL,0,{0.8f,0.95f,1.0f}, 500},
 {"atgm","ATGM Launcher","ATGM","A guided anti-tank missile. Slow to arrive, but it hits hard and follows its target.",
   1,FireKind::Missile, 2.2f,0.4f,3.0f, 70,1,5.0f,520,150,1.0f,0,14,1.4f,26, 1,true,ALL & ~F_TA,0,{0.9f,0.9f,0.9f}},
 {"saqr","Saqr ATGM","ATGM","The Falcon: Tahaluf's own guided missile. Faster, harder-hitting and more agile than any other ATGM.",
   1,FireKind::Missile, 2.2f,0.4f,3.0f, 100,1,3.8f,600,200,0.8f,0,20,2.2f,32, 1,true,F_TA,0,{0.95f,0.95f,0.8f}},
 {"gl40","40 mm Grenade Launcher","Grenade launchers","Lobs explosive grenades in a low arc over cover. Short range, area damage.",
   0,FireKind::Grenade, 1.2f,0.2f,1.2f, 12,1,0.7f,180,85,2.0f,4.0f,60,0,10, 1,false,ALL,0,{1.0f,0.75f,0.35f}},
 {"ram","Hydraulic Ram","Melee","A piston-driven ram for close quarters. Enormous damage, if you can get within ten metres.",
   1,FireKind::Melee, 3.0f,0.5f,1.0f, 75,1,1.6f,10,0,0,0,-1,0,16, 1,false,ALL,0,{0.8f,0.8f,0.8f}},
 // ---- tier 2
 {"mortar","120 mm Mortar","Mortars","Indirect fire: drops a shell on the target from a steep arc. Cannot hit anything closer than 60 m.",
   1,FireKind::Artillery, 2.5f,0.3f,2.0f, 40,1,3.2f,480,110,1.2f,6.0f,30,0,24, 2,false,ALL,0,{1.0f,0.6f,0.25f}},
 {"c60","60 mm High-Velocity Gun","Tank cannons","Gran Colombia's tank cannon: a fast-firing 60 mm gun with a very flat, fast shot.",
   1,FireKind::Bullet, 3.5f,1.0f,2.5f, 30,1,0.85f,420,900,0.4f,0,-1,0,30, 2,false,F_GC,0,{1.0f,0.9f,0.4f}},
 {"c105","105 mm Gun","Tank cannons","A rifled 105 mm tank gun. Quicker to reload than the bigger guns.",
   2,FireKind::Bullet, 5.5f,1.2f,3.5f, 75,1,1.8f,480,800,0.35f,0,-1,0,45, 2,false,F_PA|F_EM,0,{1.0f,0.9f,0.4f}},
 {"c120","120 mm Smoothbore","Tank cannons","A 120 mm smoothbore: one of the hardest-hitting guns a walker can carry.",
   2,FireKind::Bullet, 7.0f,1.5f,4.5f, 105,1,2.4f,520,820,0.3f,0,-1,0,60, 2,false,F_PA|F_EM,0,{1.0f,0.9f,0.4f}},
 {"c125","125 mm Gun","Tank cannons","A 125 mm smoothbore with an autoloader. Heavy shells at a steady rate.",
   2,FireKind::Bullet, 7.2f,1.5f,4.5f, 110,1,2.6f,500,780,0.35f,0,-1,0,58, 2,false,F_TX|F_TA|F_SA,0,{1.0f,0.9f,0.4f}},
 // ---- tier 3
 {"howitzer","155 mm Howitzer","Artillery","Lobs a heavy shell in a high arc. Big splash. Cannot hit anything closer than 60 m.",
   2,FireKind::Artillery, 6.0f,0.8f,6.0f, 95,1,4.0f,650,170,0.8f,9.0f,20,0,50, 3,false,ALL,0,{1.0f,0.6f,0.2f}},
 {"laser","Medium Laser","Directed-energy lasers","Instant hit, no ammunition, burns through shields. Costs heat and power.",
   1,FireKind::Beam, 1.5f,3.5f,11.0f, 30,1,1.2f,340,1500,0.2f,0,-1,0,28, 3,false,ALL & ~F_GC,0,{1.0f,0.2f,0.2f}},
 {"rail_x","Experimental Railgun","Railguns","Gran Colombia's first railgun. Enormous velocity and damage, very slow to reload.",
   2,FireKind::Rail, 7.5f,6.0f,16.0f, 150,1,3.6f,700,1800,0.05f,0,-1,0,90, 3,false,F_GC,0,{0.5f,0.8f,1.0f}},
 {"thermite","Thermite Rocket Battery","Unguided rockets","Twenty heavy incendiaries: carpets a wide area in fire. "
   "(Placeholder: the workbook leaves Sankofa's tier 3 open.)",
   2,FireKind::Rocket, 4.5f,0.5f,6.0f, 6,20,5.0f,320,200,4.5f,4.0f,14,0,45, 3,false,F_SA,1.5f,{1.0f,0.4f,0.1f}},
 // ---- tier 4
 {"laser_h","Heavy Laser","Directed-energy lasers","Hot, long-range and very accurate.",
   2,FireKind::Beam, 4.0f,7.0f,22.0f, 70,1,2.1f,440,1600,0.1f,0,-1,0,60, 4,false,ALL & ~F_GC,0,{1.0f,0.15f,0.15f}},
 {"lance","Lance Advanced Laser","Directed-energy lasers","The Brussels Pact's advanced laser: longer reach, cooler running, harder hitting.",
   2,FireKind::Beam, 4.5f,7.5f,18.0f, 90,1,1.9f,520,1800,0.06f,0,-1,0,80, 4,false,F_PA,0,{0.6f,0.8f,1.0f}},
 {"rail_a","Advanced Railgun","Railguns","Gran Colombia's perfected railgun: more damage, longer range, a faster reload.",
   2,FireKind::Rail, 7.5f,6.5f,15.0f, 180,1,2.8f,800,2100,0.04f,0,-1,0,110, 4,false,F_GC,0,{0.6f,0.9f,1.0f}},
 {"rail_c","Compact Railgun","Railguns","A railgun small enough for a medium hardpoint.",
   1,FireKind::Rail, 3.8f,3.5f,8.0f, 70,1,2.2f,560,1700,0.08f,0,-1,0,55, 4,false,F_GC,0,{0.5f,0.85f,1.0f}},
 {"plasma","Plasma Projector","Plasma","Sankofa's endgame: a bolt of plasma that bursts, sets everything around it alight and "
   "heats walkers through their armour.",
   2,FireKind::Plasma, 5.5f,6.0f,20.0f, 80,1,2.4f,380,320,0.5f,5.0f,-1,0,75, 4,false,F_SA,2.5f,{0.6f,1.0f,0.4f}},
 {"saqr_salvo","Saqr Salvo Launcher","ATGM","Four Saqr missiles at once. (Placeholder for Tahaluf's missile specialization.)",
   2,FireKind::Missile, 5.5f,0.8f,7.0f, 85,4,7.0f,650,200,2.0f,0,10,2.2f,85, 4,false,F_TA,0,{0.95f,0.95f,0.8f}},
};
const std::vector<WeaponDef>& weaponList() { return WEAPONS; }
const WeaponDef* findWeapon(const std::string& id) {
    for (auto& w : WEAPONS) if (id == w.id) return &w;
    // ids from before the design workbook, so older saved designs still load (same hardpoint size or smaller)
    static const char* OLD[][2] = {{"mg20","mg"},{"pulse","mg"},{"micro","rockets"},{"ac40","ac35"},{"mlaser","laser"},
        {"mrack","atgm"},{"scatter","gl40"},{"hac","c105"},{"hlaser","laser_h"},{"rail","rail_x"},{"lrm20","c120"},
        {"dragon_rail","rail_a"},{"sandstorm_battery","thermite"},{"aegis_rack","atgm"},{"kudu_scatter","gl40"},{"condor_ac","c105"}};
    for (auto& o : OLD) if (id == o[0]) return findWeapon(o[1]);
    return nullptr;
}
bool factionBuilds(const WeaponDef& w, FactionId f) { return (w.access >> (int)f) & 1; }
bool Unlocks::weapon(const WeaponDef& w) const {
    if (all) return true;
    for (auto& id : weapons) if (id == w.id) return true;
    return false;
}
float damageMul(const TechProfile& t, FireKind k) {
    switch (k) {
        case FireKind::Beam: case FireKind::Plasma: return t.energy;
        case FireKind::Rocket: case FireKind::Missile: case FireKind::Sam: return t.missile;
        default: return t.cannon;
    }
}
// Lasers burn through shields but lose punch on armour; kinetic rounds the other way round.
float vsShield(FireKind k) {
    switch (k) {
        case FireKind::Beam: return 1.3f;
        case FireKind::Plasma: return 1.2f;
        case FireKind::Bullet: case FireKind::Rail: case FireKind::Melee: case FireKind::Flak: return 0.8f;
        default: return 1.0f;
    }
}
float vsArmor(FireKind k) { return k == FireKind::Beam ? 0.85f : k == FireKind::Flak ? 1.15f : 1.0f; }   // (flak: AP shells)
bool isGuided(FireKind k) { return k == FireKind::Missile || k == FireKind::Sam; }
bool isAntiAir(FireKind k) { return k == FireKind::Sam || k == FireKind::Flak; }
bool isAirOnly(FireKind k) { return k == FireKind::Sam; }
bool isLobbed(FireKind k) { return k == FireKind::Artillery || k == FireKind::Grenade; }
const char* kindName(FireKind k) {
    static const char* N[] = {"Gun", "Laser", "Rail", "Rockets", "Guided missile", "Indirect", "Grenades", "Melee", "Plasma", "Anti-air missile", "Flak"};
    return N[(int)k];
}
const char* shieldName(int t) {
    static const char* N[5] = {"None", "Standard shield generator", "Heavy shield generator", "Bulwark shield array", "Kagami mirror array"};
    return N[std::clamp(t, 0, MAX_SHIELD)];
}

// ====================================================================== the shaped hull
HullShape hullOf(const MechDesign& d) {
    if (!d.hull.empty()) return d.hull;
    const Chassis& c = chassisOf(d);
    return makeHull(d.hullStyle, c.hullW, c.hullH, c.hullL, TIER_MM[std::clamp(d.armorTier, 0, 3)]);
}
Hardpoint hardpointOf(const MechDesign& d, int i) {
    const Chassis& c = chassisOf(d);
    Hardpoint h = c.hardpoints[std::clamp(i, 0, (int)c.hardpoints.size() - 1)];
    if (i >= 0 && i < (int)d.hpPlace.size() && d.hpPlace[i].set) { h.x = d.hpPlace[i].x; h.y = d.hpPlace[i].y; h.z = d.hpPlace[i].z; }
    return h;
}
void fitHullToFrame(MechDesign& d, const Chassis& from) {
    const Chassis& to = chassisOf(d);
    float sx = to.hullW / from.hullW, sy = to.hullH / from.hullH, sz = to.hullL / from.hullL;
    if (!d.hull.empty()) scaleHull(d.hull, sx, sy, sz);
    for (auto& h : d.hpPlace) { h.x *= sx; h.y *= sy; h.z *= sz; }
    if (d.hpPlace.size() > to.hardpoints.size()) d.hpPlace.resize(to.hardpoints.size());
}

// ====================================================================== stats
static const float ARMOR_MASS[4] = {0.55f, 1.0f, 1.6f, 2.3f};
static const float ARMOR_PTS[4]  = {0.55f, 1.0f, 1.55f, 2.1f};
static const float REACTOR_MASS[3] = {0.6f, 1.0f, 1.5f}, REACTOR_PWR[3] = {0.75f, 1.0f, 1.5f};

const WeaponDef* mountWeapon(const MechDesign& d, int hp) {
    for (auto& m : d.mounts) if (m.hardpoint == hp) return findWeapon(m.weapon);
    return nullptr;
}
void setMount(MechDesign& d, int hp, const std::string& id) {
    for (size_t i = 0; i < d.mounts.size(); i++)
        if (d.mounts[i].hardpoint == hp) {
            if (id.empty()) d.mounts.erase(d.mounts.begin() + i); else d.mounts[i].weapon = id;
            return;
        }
    if (!id.empty()) { Mount m; m.hardpoint = hp; m.weapon = id; m.group = 1; d.mounts.push_back(m); }
}

MechStats computeStats(const MechDesign& d) {
    const Chassis& c = chassisOf(d);
    const TechProfile& t = faction(d.faction).tech;
    MechStats s;
    int at = std::clamp(d.armorTier, 0, 3), rt = std::clamp(d.reactorTier, 0, 2), st = std::clamp(d.shieldTier, 0, MAX_SHIELD);
    // none, standard, heavy, Bulwark (Empire), Kagami (Empire: also turns lasers and plasma aside)
    static const float SH_PTS[5] = {0, 0.45f, 0.80f, 1.10f, 1.10f}, SH_MASS[5] = {0, 0.03f, 0.07f, 0.08f, 0.09f}, SH_PWR[5] = {0, 0.15f, 0.35f, 0.40f, 0.45f};
    float wMass = 0, wPower = 0, wCost = 0, dps = 0, alpha = 0, rangeW = 0, rangeSum = 0, maxR = 0, heat = 0;
    for (auto& m : d.mounts) {
        const WeaponDef* w = findWeapon(m.weapon);
        if (!w) continue;
        s.weapons++;
        wMass += w->mass; wPower += w->power; wCost += w->cost;
        float cd = w->cooldown;
        if (isAirOnly(w->kind)) { heat += w->heat / cd * 0.3f; continue; }   // (no firepower against walkers)
        float volley = w->damage * w->count * damageMul(t, w->kind) * (w->kind == FireKind::Flak ? FLAK_GROUND_MUL : 1.0f);
        dps += volley / cd; alpha += volley;
        float r = w->range * t.range;
        rangeW += volley / cd; rangeSum += r * (volley / cd); maxR = std::max(maxR, r);
        heat += w->heat / cd;
    }
    int sinks = std::clamp(d.heatSinks, 0, 8);
    float armorMass = c.armorMass * ARMOR_MASS[at], armorPts = c.armor * ARMOR_PTS[at], room = 1, armorCost = at * 20.0f;
    if (!d.hull.empty()) {
        // a shaped hull: the plates weigh what they are (area x thickness, against the frame's box at standard 45 mm),
        // and protect by their thickness (area-weighted). Too little room inside starves the reactor.
        float boxArea = 2 * (c.hullW * c.hullH + c.hullH * c.hullL + c.hullW * c.hullL), boxVol = c.hullW * c.hullH * c.hullL;
        float area = std::max(0.01f, hullArea(d.hull)), pv = plateVolume(d.hull), avg = pv / area;
        s.hullVolume = hullVolume(d.hull); s.plateMM = avg;
        armorMass = c.armorMass * pv / (boxArea * TIER_MM[1]);
        armorPts = c.armor * std::pow(avg / TIER_MM[1], 0.92f);
        armorCost = std::clamp((avg - TIER_MM[0]) / 25.0f, 0.0f, 4.0f) * 20.0f;
        room = std::clamp(s.hullVolume / (0.5f * boxVol), 0.25f, 1.0f);
    }
    s.armorMass = armorMass;
    s.mass = c.mass + armorMass + c.mass * 0.06f * REACTOR_MASS[rt] + wMass + sinks * 1.0f + c.mass * SH_MASS[st];
    s.maxMass = c.maxMass;
    s.loadRatio = s.mass / s.maxMass;
    s.armor = armorPts * t.armor;
    s.structure = c.structure;
    s.shield = c.armor * SH_PTS[st] * t.shield;
    s.shieldRegen = s.shield * (st == 4 ? 0.14f : st == 3 ? 0.12f : 0.08f);   // the Empire's arrays recharge faster
    s.shieldDelay = st == 4 ? 2.5f : st >= 2 ? 3.5f : 3.0f;
    s.shieldMirror = st == 4;
    s.shieldPower = c.power * SH_PWR[st];
    // Heavier than the legs are rated for: slower and clumsier, never blocked.
    float load = s.loadRatio;
    float speedMul = load <= 1.0f ? (1.25f - 0.25f * load) : std::max(0.25f, 1.0f - (load - 1.0f) * 1.6f);
    s.speed = c.speed * t.speed * speedMul;
    float turnMul = std::clamp(1.2f - 0.25f * load, 0.3f, 1.2f);
    s.turn = c.turn * t.turn * turnMul;
    s.torsoTurn = c.torsoTurn * t.turn * turnMul * 1.5f;
    s.stability = c.stability;
    s.power = c.power * REACTOR_PWR[rt] * t.power * room;
    s.powerUse = wPower + s.shieldPower;
    s.powerFactor = s.powerUse > s.power ? std::max(0.1f, (s.power - s.shieldPower) / std::max(0.01f, wPower)) : 1.0f;
    s.heatCap = 100 + sinks * 20.0f;
    s.cooling = (c.cooling + sinks * 1.6f) * t.cooling;
    s.heatPerSec = heat * s.powerFactor;
    s.dps = dps * s.powerFactor; s.alpha = alpha;
    s.avgRange = rangeW > 0 ? rangeSum / rangeW : 0; s.maxRange = maxR;
    s.cost = (c.cost + wCost + armorCost + rt * 25 + st * 30 + sinks * 4) * t.cost;
    if (s.loadRatio > 1.0f) s.warnings.push_back("Overloaded: the legs cannot carry this weight at full speed.");
    if (s.powerUse > s.power) s.warnings.push_back("Reactor cannot power the shield and every weapon at once: fire rate is reduced.");
    if (s.heatPerSec > s.cooling * 1.3f) s.warnings.push_back("Runs hot: sustained fire will overheat this mech.");
    if (s.weapons == 0) s.warnings.push_back("No weapons fitted.");
    if (room < 1) s.warnings.push_back("Cramped hull: the reactor doesn't fit, so it gives less power. Make the hull bigger inside.");
    return s;
}

MechDesign starterDesign(int f) {
    MechDesign d; d.faction = f; d.legType = (int)ChassisId::Tripod; d.size = (int)SizeId::Light;
    d.name = "Prototype"; applyLivery(d, (FactionId)f);
    setMount(d, 0, "ac35"); setMount(d, 1, "ac35"); setMount(d, 2, "atgm"); setMount(d, 3, "mg");
    for (auto& m : d.mounts) if (m.hardpoint == 2) m.group = 2;
    d.emblem = 1 + (f % 5); d.heatSinks = 3;
    return d;
}

void applyLivery(MechDesign& d, FactionId f) {
    const Faction& F = faction(f);
    for (int i = 0; i < 3; i++) { d.primary[i] = F.primary[i]; d.secondary[i] = F.secondary[i]; d.accent[i] = F.accent[i]; }
}

// ====================================================================== auto designs (for the opposition)
// Each faction's taste: how much it likes each kind of weapon, on top of preferring newer (higher tier) gear.
static float taste(Trait t, const WeaponDef& w) {
    float k = 1;
    switch (t) {
        case Trait::Missiles: if (w.kind == FireKind::Missile) k = 3.0f; break;
        case Trait::Thermal: if (w.fire > 0) k = 3.0f; break;
        case Trait::Kinetic: if (w.kind == FireKind::Bullet || w.kind == FireKind::Rail) k = 2.0f; break;
        case Trait::Recon: if (w.kind == FireKind::Bullet || w.kind == FireKind::Beam) k = 1.5f; break;
        case Trait::Jamming: if (w.kind == FireKind::Bullet || w.kind == FireKind::Missile) k = 1.5f; break;
        case Trait::Shields: if (w.kind == FireKind::Bullet || w.kind == FireKind::Beam) k = 1.5f; break;
    }
    if (isAirOnly(w.kind)) k *= 0.25f;     // only worth a slot when there are aircraft about
    if (w.kind == FireKind::Melee) k *= 0.3f;
    return k * (1.0f + 0.6f * (w.tier - 1));
}

MechDesign autoDesign(FactionId f, ChassisId cid, SizeId size, Rng& rng, int quality, const Unlocks& u) {
    MechDesign d;
    d.faction = (int)f; d.legType = (int)cid; d.size = (int)size;
    const Chassis& c = chassisOf(d);
    applyLivery(d, f);
    static const char* names[FACTION_COUNT][6] = {
        {"Red Dragon","Iron Tide","Siberian Wolf","Steppe Hammer","Silk Road","Great Wall"},
        {"Desert Viper","Falcon","Dune Scorpion","Sandspear","Mirage","Simoom"},
        {"Ironside","Longbow","Paladin","Sentinel","Lancer","Trident"},
        {"Impala","Buffalo","Termite","Honey Badger","Mamba","Rhino"},
        {"Condor","Puma","Guanaco","Aconcagua","Libertador","Jaguar"},
        {"Typhoon","Crane","Kestrel","Breakwater","Tsunami","Banyan"} };
    d.name = std::string(names[(int)f][rng.irange(0, 5)]) + " " + std::to_string(rng.irange(10, 99));
    d.number = std::to_string(rng.irange(10, 99));
    d.hullStyle = rng.irange(0, 3); d.cockpit = rng.irange(0, 3); d.legStyle = rng.irange(0, 2);
    d.pattern = rng.irange(0, 4); d.emblem = rng.irange(1, 5);
    d.plating = rng.irange(0, 3);
    d.details = (int)(rng.next() & 1023);
    d.armorTier = std::clamp(1 + (quality >= 2 ? 1 : 0) - (rng.chance(0.25f) ? 1 : 0), 0, 3);
    d.reactorTier = 1; d.heatSinks = 2 + quality;
    // the best shield generator this faction has (in the sandbox: a standard one now and then)
    int sh = 0;
    for (int t = MAX_SHIELD; t >= 1; t--) if (u.shieldOk(t) && (t < 3 || f == FactionId::Empire)) { sh = t; break; }
    if (u.all) sh = rng.chance(0.5f) ? 1 : 0;
    d.shieldTier = sh;
    Trait tr = faction(f).trait;
    for (int i = 0; i < (int)c.hardpoints.size(); i++) {
        int hs = c.hardpoints[i].size;
        // weapons this faction may fit here, weighted by taste; a full-size weapon counts double
        std::vector<const WeaponDef*> opts; std::vector<float> wts; float total = 0;
        for (auto& w : WEAPONS) {
            if (w.size > hs || !factionBuilds(w, f) || !u.weapon(w)) continue;
            float k = taste(tr, w) * (w.size == hs ? 2.0f : 0.6f);
            opts.push_back(&w); wts.push_back(k); total += k;
        }
        if (opts.empty()) continue;
        float r = rng.uni() * total; size_t pick = 0;
        for (; pick + 1 < opts.size() && r > wts[pick]; pick++) r -= wts[pick];
        setMount(d, i, opts[pick]->id);
        for (auto& m : d.mounts) if (m.hardpoint == i)
            m.group = (isGuided(opts[pick]->kind) || isLobbed(opts[pick]->kind) || opts[pick]->kind == FireKind::Rocket) ? 2 : 1;
    }
    // never leave an enemy badly overweight: strip the heaviest weapon until it fits
    for (int guard = 0; guard < 12; guard++) {
        MechStats st = computeStats(d);
        if (st.loadRatio <= 1.05f) break;
        int worst = -1; float wm = 0;
        for (auto& m : d.mounts) { const WeaponDef* w = findWeapon(m.weapon); if (w && w->mass > wm) { wm = w->mass; worst = m.hardpoint; } }
        if (worst < 0) break;
        setMount(d, worst, "");
    }
    return d;
}

std::vector<std::string> lockedParts(const MechDesign& d, const Unlocks& u) {
    std::vector<std::string> out;
    if (u.all) return out;
    if (!u.legOk(d.legType)) out.push_back(std::string(legType(d.legType).name) + " frame");
    if (!u.shieldOk(d.shieldTier)) out.push_back(shieldName(d.shieldTier));
    for (auto& m : d.mounts) { const WeaponDef* w = findWeapon(m.weapon); if (w && !u.weapon(*w)) out.push_back(w->name); }
    return out;
}

// ====================================================================== saving
std::string designToJson(const MechDesign& d) {
    json j;
    j["game"] = "ProjectWalker"; j["version"] = 1;
    j["name"] = d.name; j["faction"] = d.faction; j["legType"] = d.legType; j["size"] = d.size;
    j["armorTier"] = d.armorTier; j["reactorTier"] = d.reactorTier; j["shieldTier"] = d.shieldTier; j["heatSinks"] = d.heatSinks;
    j["hullStyle"] = d.hullStyle; j["cockpit"] = d.cockpit; j["legStyle"] = d.legStyle;
    j["pattern"] = d.pattern; j["emblem"] = d.emblem; j["plating"] = d.plating; j["details"] = d.details;
    j["primary"] = {d.primary[0], d.primary[1], d.primary[2]};
    j["secondary"] = {d.secondary[0], d.secondary[1], d.secondary[2]};
    j["accent"] = {d.accent[0], d.accent[1], d.accent[2]};
    j["number"] = d.number;
    json ms = json::array();
    for (auto& m : d.mounts) ms.push_back({{"hardpoint", m.hardpoint}, {"weapon", m.weapon}, {"group", m.group}});
    j["mounts"] = ms;
    if (!d.hull.empty()) j["hull"] = json::parse(hullToJson(d.hull));
    json hp = json::array();
    bool anyHp = false;
    for (auto& h : d.hpPlace) { hp.push_back(h.set ? json::array({h.x, h.y, h.z}) : json()); anyHp |= h.set; }
    if (anyHp) j["hardpointPlaces"] = hp;
    return j.dump(2);
}
bool designFromJson(const std::string& text, MechDesign& out) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return false;
    MechDesign d;
    d.name = j.value("name", d.name);
    d.faction = std::clamp(j.value("faction", 0), 0, FACTION_COUNT - 1);
    // older files had one "chassis" number for the leg layout, with the size tied to it
    d.legType = std::clamp(j.value("legType", j.value("chassis", 2)), 0, CHASSIS_COUNT - 1);
    d.size = std::clamp(j.value("size", defaultSize(d.legType)), 0, SIZE_COUNT - 1);
    d.armorTier = std::clamp(j.value("armorTier", 1), 0, 3);
    d.reactorTier = std::clamp(j.value("reactorTier", 1), 0, 2);
    d.shieldTier = std::clamp(j.value("shieldTier", 0), 0, MAX_SHIELD);
    d.heatSinks = std::clamp(j.value("heatSinks", 2), 0, 8);
    d.hullStyle = j.value("hullStyle", 0); d.cockpit = j.value("cockpit", 0); d.legStyle = j.value("legStyle", 0);
    d.pattern = j.value("pattern", 0); d.emblem = j.value("emblem", 1); d.plating = j.value("plating", 1);
    d.details = j.value("details", 0); d.number = j.value("number", d.number);
    auto col = [&](const char* k, float* dst) {
        if (j.contains(k) && j[k].is_array() && j[k].size() == 3)
            for (int i = 0; i < 3; i++) dst[i] = std::clamp(j[k][i].get<float>(), 0.0f, 1.0f);
    };
    col("primary", d.primary); col("secondary", d.secondary); col("accent", d.accent);
    if (j.contains("hull") && j["hull"].is_object()) hullFromJson(j["hull"].dump(), d.hull);
    if (j.contains("hardpointPlaces") && j["hardpointPlaces"].is_array())
        for (auto& h : j["hardpointPlaces"]) {
            HpPlace p;
            if (h.is_array() && h.size() == 3) { p.set = true; p.x = h[0].get<float>(); p.y = h[1].get<float>(); p.z = h[2].get<float>(); }
            d.hpPlace.push_back(p);
        }
    if (j.contains("mounts") && j["mounts"].is_array())
        for (auto& m : j["mounts"]) {
            Mount mm; mm.hardpoint = m.value("hardpoint", 0); mm.weapon = m.value("weapon", std::string());
            mm.group = m.value("group", 1);
            const WeaponDef* w = findWeapon(mm.weapon);
            if (mm.hardpoint >= 0 && mm.hardpoint < (int)chassisOf(d).hardpoints.size() && w) {
                mm.weapon = w->id;   // (older ids become today's)
                if (w->size <= chassisOf(d).hardpoints[mm.hardpoint].size) d.mounts.push_back(mm);
            }
        }
    out = d;
    return true;
}
