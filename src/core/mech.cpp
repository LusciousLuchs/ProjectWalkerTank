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
// damage is per projectile; a volley is count projectiles. dps = damage*count/cooldown.
#define ANY -1
static const std::vector<WeaponDef> WEAPONS = {
 // id, name, desc, size, kind, mass, power, heat, damage, count, cd, range, speed, spread, splash, ammo, homing, cost, excl, colour
 {"mg20","MG-20 Machine Gun","Rapid light fire. Good against light walkers and finishing wounded ones.",
   0,FireKind::Bullet, 0.5f,0.3f,0.6f, 3.5f,1,0.10f,150,480,1.4f,0,-1,0,6,ANY,{1.0f,0.85f,0.4f}},
 {"pulse","Pulse Laser","Short-range, accurate, runs hot.",
   0,FireKind::Beam, 0.8f,1.5f,4.0f, 10,1,0.60f,200,1400,0.3f,0,-1,0,9,ANY,{1.0f,0.25f,0.2f}},
 {"micro","Micro-Rocket Pod","Twelve small unguided rockets. Splash helps against fast targets.",
   0,FireKind::Rocket, 1.0f,0.2f,3.0f, 4.5f,12,3.5f,230,200,5.0f,2.5f,40,0,8,ANY,{1.0f,0.7f,0.3f}},
 {"ac40","AC-40 Autocannon","The reliable middle: fast shells, reasonable range, never overheats.",
   1,FireKind::Bullet, 2.5f,0.8f,1.8f, 14,1,0.45f,300,520,0.8f,0,-1,0,18,ANY,{1.0f,0.9f,0.5f}},
 {"mlaser","Medium Laser","Instant hit, no ammunition. Costs heat and power.",
   1,FireKind::Beam, 1.5f,3.5f,11.0f, 26,1,1.2f,320,1500,0.2f,0,-1,0,22,ANY,{1.0f,0.2f,0.2f}},
 {"mrack","MR-8 Missile Rack","Eight guided missiles. Slow to arrive, hard to dodge.",
   1,FireKind::Missile, 2.0f,0.4f,5.0f, 9,8,4.0f,420,170,3.0f,3.0f,18,1.6f,28,ANY,{0.9f,0.9f,0.9f}},
 {"scatter","Scatter Cannon","Eight pellets of heavy shot. Brutal inside 80 m, wasted beyond it.",
   1,FireKind::Bullet, 2.0f,0.5f,2.5f, 6,8,0.9f,110,400,6.0f,0,-1,0,16,ANY,{1.0f,0.8f,0.4f}},
 {"hac","Heavy Autocannon","Large-calibre shells that tear armour.",
   2,FireKind::Bullet, 5.5f,1.4f,3.5f, 42,1,0.9f,380,560,0.6f,0,-1,0,45,ANY,{1.0f,0.9f,0.4f}},
 {"hlaser","Heavy Laser","Hot, long-range and very accurate.",
   2,FireKind::Beam, 4.0f,7.0f,22.0f, 62,1,2.1f,420,1600,0.1f,0,-1,0,60,ANY,{1.0f,0.15f,0.15f}},
 {"rail","Railgun","Enormous velocity, enormous damage, very slow to reload. Only the Tianxia Compact can build them.",
   2,FireKind::Rail, 7.0f,6.0f,16.0f, 140,1,3.4f,700,1800,0.05f,0,-1,0,88,(int)FactionId::Tianxia,{0.5f,0.8f,1.0f}},
 {"lrm20","LRM-20 Missile Battery","Twenty long-range guided missiles. Slow, but they find their mark.",
   2,FireKind::Missile, 5.0f,0.6f,8.0f, 8,20,6.0f,560,150,4.0f,3.0f,12,1.2f,55,ANY,{0.9f,0.9f,0.85f}},
 {"howitzer","Siege Howitzer","Lobs a heavy shell in an arc. Splash damage. Needs a fixed target.",
   2,FireKind::Artillery, 6.0f,0.8f,6.0f, 95,1,4.0f,650,170,0.8f,9.0f,20,0,50,ANY,{1.0f,0.6f,0.2f}},
 // faction signatures
 {"dragon_rail","Type-90 Dragon Rail","Tianxia railgun with a rapid-cycling capacitor: more damage, faster reload.",
   2,FireKind::Rail, 7.5f,6.5f,17.0f, 165,1,2.8f,750,1900,0.04f,0,-1,0,105,(int)FactionId::Tianxia,{1.0f,0.7f,0.3f}},
 {"sandstorm_battery","Sandstorm Rocket Battery","Tahaluf battery. Thirty rockets with wide splash. Deadly to anything slow.",
   2,FireKind::Rocket, 4.5f,0.5f,6.0f, 8.0f,30,4.5f,340,210,4.5f,4.0f,14,0,40,(int)FactionId::Tahaluf,{1.0f,0.5f,0.2f}},
 {"aegis_rack","Aegis Smart Rack","Pact seeker missiles: faster, tighter turn, hard to shake.",
   1,FireKind::Missile, 2.2f,0.5f,5.0f, 11,6,3.2f,520,260,2.0f,3.0f,16,3.2f,40,(int)FactionId::Pact,{0.7f,0.9f,1.0f}},
 {"kudu_scatter","Kudu Flak Scatter","Sankofa flak. Fifteen light fragments: fills the air in front of a charge.",
   1,FireKind::Bullet, 2.2f,0.4f,2.0f, 4.0f,15,0.8f,120,420,8.0f,0,-1,0,14,(int)FactionId::Sankofa,{0.9f,0.8f,0.3f}},
 {"condor_ac","Cóndor Heavy Autocannon","Gran Colombian high-velocity cannon: longer range and quicker cycle than a standard heavy.",
   2,FireKind::Bullet, 6.0f,1.5f,3.8f, 45,1,0.7f,450,640,0.5f,0,-1,0,55,(int)FactionId::GranColombia,{1.0f,0.9f,0.3f}},
};
const std::vector<WeaponDef>& weaponList() { return WEAPONS; }
const WeaponDef* findWeapon(const std::string& id) {
    for (auto& w : WEAPONS) if (id == w.id) return &w;
    return nullptr;
}
bool weaponAllowed(const WeaponDef& w, FactionId f) { return w.exclusive < 0 || w.exclusive == (int)f; }
float damageMul(const TechProfile& t, FireKind k) {
    switch (k) {
        case FireKind::Beam: return t.energy;
        case FireKind::Rocket: case FireKind::Missile: return t.missile;
        default: return t.cannon;
    }
}
// Lasers burn through shields but lose punch on armour; kinetic rounds the other way round.
float vsShield(FireKind k) { return k == FireKind::Beam ? 1.3f : (k == FireKind::Bullet || k == FireKind::Rail) ? 0.8f : 1.0f; }
float vsArmor(FireKind k) { return k == FireKind::Beam ? 0.85f : 1.0f; }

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
    int at = std::clamp(d.armorTier, 0, 3), rt = std::clamp(d.reactorTier, 0, 2), st = std::clamp(d.shieldTier, 0, 2);
    static const float SH_PTS[3] = {0, 0.45f, 0.80f}, SH_MASS[3] = {0, 0.03f, 0.07f}, SH_PWR[3] = {0, 0.15f, 0.35f};
    float wMass = 0, wPower = 0, wCost = 0, dps = 0, alpha = 0, rangeW = 0, rangeSum = 0, maxR = 0, heat = 0;
    for (auto& m : d.mounts) {
        const WeaponDef* w = findWeapon(m.weapon);
        if (!w) continue;
        s.weapons++;
        wMass += w->mass; wPower += w->power; wCost += w->cost;
        float cd = w->cooldown;
        float volley = w->damage * w->count * damageMul(t, w->kind);
        dps += volley / cd; alpha += volley;
        float r = w->range * t.range;
        rangeW += volley / cd; rangeSum += r * (volley / cd); maxR = std::max(maxR, r);
        heat += w->heat / cd;
    }
    int sinks = std::clamp(d.heatSinks, 0, 8);
    s.mass = c.mass + c.armorMass * ARMOR_MASS[at] + c.mass * 0.06f * REACTOR_MASS[rt] + wMass + sinks * 1.0f + c.mass * SH_MASS[st];
    s.maxMass = c.maxMass;
    s.loadRatio = s.mass / s.maxMass;
    s.armor = c.armor * ARMOR_PTS[at] * t.armor;
    s.structure = c.structure;
    s.shield = c.armor * SH_PTS[st] * t.shield;
    s.shieldRegen = s.shield * 0.08f;
    s.shieldDelay = st == 2 ? 3.5f : 3.0f;
    s.shieldPower = c.power * SH_PWR[st];
    // Heavier than the legs are rated for: slower and clumsier, never blocked.
    float load = s.loadRatio;
    float speedMul = load <= 1.0f ? (1.25f - 0.25f * load) : std::max(0.25f, 1.0f - (load - 1.0f) * 1.6f);
    s.speed = c.speed * t.speed * speedMul;
    float turnMul = std::clamp(1.2f - 0.25f * load, 0.3f, 1.2f);
    s.turn = c.turn * t.turn * turnMul;
    s.torsoTurn = c.torsoTurn * t.turn * turnMul * 1.5f;
    s.stability = c.stability;
    s.power = c.power * REACTOR_PWR[rt] * t.power;
    s.powerUse = wPower + s.shieldPower;
    s.powerFactor = s.powerUse > s.power ? std::max(0.1f, (s.power - s.shieldPower) / std::max(0.01f, wPower)) : 1.0f;
    s.heatCap = 100 + sinks * 20.0f;
    s.cooling = (c.cooling + sinks * 1.6f) * t.cooling;
    s.heatPerSec = heat * s.powerFactor;
    s.dps = dps * s.powerFactor; s.alpha = alpha;
    s.avgRange = rangeW > 0 ? rangeSum / rangeW : 0; s.maxRange = maxR;
    s.cost = (c.cost + wCost + at * 20 + rt * 25 + st * 30 + sinks * 4) * t.cost;
    if (s.loadRatio > 1.0f) s.warnings.push_back("Overloaded: the legs cannot carry this weight at full speed.");
    if (s.powerUse > s.power) s.warnings.push_back("Reactor cannot power the shield and every weapon at once: fire rate is reduced.");
    if (s.heatPerSec > s.cooling * 1.3f) s.warnings.push_back("Runs hot: sustained fire will overheat this mech.");
    if (s.weapons == 0) s.warnings.push_back("No weapons fitted.");
    return s;
}

void applyLivery(MechDesign& d, FactionId f) {
    const Faction& F = faction(f);
    for (int i = 0; i < 3; i++) { d.primary[i] = F.primary[i]; d.secondary[i] = F.secondary[i]; d.accent[i] = F.accent[i]; }
}

// ====================================================================== auto designs (for the opposition)
MechDesign autoDesign(FactionId f, ChassisId cid, SizeId size, Rng& rng, int quality) {
    MechDesign d;
    d.faction = (int)f; d.legType = (int)cid; d.size = (int)size;
    const Chassis& c = chassisOf(d);
    applyLivery(d, f);
    static const char* names[FACTION_COUNT][6] = {
        {"Red Dragon","Iron Tide","Siberian Wolf","Steppe Hammer","Silk Road","Great Wall"},
        {"Desert Viper","Falcon","Dune Scorpion","Sandspear","Mirage","Simoom"},
        {"Ironside","Longbow","Paladin","Sentinel","Lancer","Trident"},
        {"Impala","Buffalo","Termite","Honey Badger","Mamba","Rhino"},
        {"Condor","Puma","Guanaco","Aconcagua","Libertador","Jaguar"} };
    d.name = std::string(names[(int)f][rng.irange(0, 5)]) + " " + std::to_string(rng.irange(10, 99));
    d.number = std::to_string(rng.irange(10, 99));
    d.hullStyle = rng.irange(0, 3); d.cockpit = rng.irange(0, 3); d.legStyle = rng.irange(0, 2);
    d.pattern = rng.irange(0, 4); d.emblem = rng.irange(1, 5);
    d.plating = rng.irange(0, 3);
    d.details = (int)(rng.next() & 1023);
    d.armorTier = std::clamp(1 + (quality >= 2 ? 1 : 0) - (rng.chance(0.25f) ? 1 : 0), 0, 3);
    d.reactorTier = 1; d.heatSinks = 2 + quality;
    // taste per faction: weapon ids in order of preference per size
    static const std::vector<std::string> pref[FACTION_COUNT][3] = {
        { {"pulse","mg20","micro"},        {"ac40","mrack","mlaser"},          {"dragon_rail","rail","hac"} },
        { {"micro","mg20","micro"},        {"mrack","scatter","mrack"},        {"sandstorm_battery","lrm20","howitzer"} },
        { {"micro","pulse","mg20"},        {"aegis_rack","mrack","ac40"},      {"lrm20","hac","hlaser"} },
        { {"micro","mg20","micro"},        {"kudu_scatter","mrack","mrack"},   {"lrm20","hac","howitzer"} },
        { {"pulse","mg20","pulse"},        {"mlaser","ac40","mlaser"},         {"condor_ac","hlaser","hac"} } };
    for (int i = 0; i < (int)c.hardpoints.size(); i++) {
        int sz = c.hardpoints[i].size;
        // sometimes drop a size to vary the build
        int pick = sz;
        if (sz > 0 && rng.chance(0.3f)) pick = sz - 1;
        const auto& list = pref[(int)f][pick];
        for (int tries = 0; tries < 6; tries++) {
            const std::string& id = list[(size_t)(rng.irange(0, 2) % 3)];
            const WeaponDef* w = findWeapon(id);
            if (w && weaponAllowed(*w, f)) { setMount(d, i, id); break; }
        }
        if (!mountWeapon(d, i)) setMount(d, i, list[0]);
        for (auto& m : d.mounts) if (m.hardpoint == i) {
            const WeaponDef* w = findWeapon(m.weapon);
            m.group = (w && (w->kind == FireKind::Missile || w->kind == FireKind::Artillery || w->kind == FireKind::Rocket)) ? 2 : 1;
        }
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
    d.shieldTier = std::clamp(j.value("shieldTier", 1), 0, 2);
    d.heatSinks = std::clamp(j.value("heatSinks", 2), 0, 8);
    d.hullStyle = j.value("hullStyle", 0); d.cockpit = j.value("cockpit", 0); d.legStyle = j.value("legStyle", 0);
    d.pattern = j.value("pattern", 0); d.emblem = j.value("emblem", 1); d.plating = j.value("plating", 1);
    d.details = j.value("details", 0); d.number = j.value("number", d.number);
    auto col = [&](const char* k, float* dst) {
        if (j.contains(k) && j[k].is_array() && j[k].size() == 3)
            for (int i = 0; i < 3; i++) dst[i] = std::clamp(j[k][i].get<float>(), 0.0f, 1.0f);
    };
    col("primary", d.primary); col("secondary", d.secondary); col("accent", d.accent);
    if (j.contains("mounts") && j["mounts"].is_array())
        for (auto& m : j["mounts"]) {
            Mount mm; mm.hardpoint = m.value("hardpoint", 0); mm.weapon = m.value("weapon", std::string());
            mm.group = m.value("group", 1);
            if (mm.hardpoint >= 0 && mm.hardpoint < (int)chassisOf(d).hardpoints.size() && findWeapon(mm.weapon))
                d.mounts.push_back(mm);
        }
    out = d;
    return true;
}
