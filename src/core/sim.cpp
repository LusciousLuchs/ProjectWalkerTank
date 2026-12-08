#include <cstdlib>
#include "sim.hpp"
#include <algorithm>
#include <cmath>

static const float PI = 3.14159265f;
static const float GRAV = 9.8f * 2.2f;        // game gravity: shells arc a little more than real life

float len3(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
V3 norm3(V3 a) { float l = len3(a); return l > 1e-6f ? a * (1.0f / l) : V3{0, 0, 1}; }
static float wrapPi(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static float turnToward(float cur, float want, float maxStep) {
    float d = wrapPi(want - cur);
    if (std::fabs(d) <= maxStep) return want;
    return cur + (d > 0 ? maxStep : -maxStep);
}

bool solveArc(float v, float g, float d, float dh, float& pitch, bool low) {
    if (d < 1) { pitch = low ? 0.3f : 0.8f; return true; }
    float v2 = v * v, disc = v2 * v2 - g * (g * d * d + 2 * dh * v2);
    if (disc < 0) { pitch = 0.78f; return false; }
    if (low) { pitch = std::atan((v2 - std::sqrt(disc)) / (g * d)); return true; }   // flat arc (grenades)
    pitch = std::atan((v2 + std::sqrt(disc)) / (g * d));   // high arc
    if (pitch > 1.25f) pitch = std::atan((v2 - std::sqrt(disc)) / (g * d));
    return true;
}

V3 Battle::muzzleWorld(const Mech& m, int hp) const {
    const Chassis& c = chassisOf(m.design);
    const Hardpoint& h = c.hardpoints[std::clamp(hp, 0, (int)c.hardpoints.size() - 1)];
    float sy = std::sin(m.torsoYaw), cy = std::cos(m.torsoYaw);
    // forward = (sin,cos) in (x,z); right = (cos,-sin)
    float fx = h.z + (h.z > 0 ? 0.8f : 0.0f);
    return { m.x + h.x * cy + fx * sy, c.hullY + h.y, m.z - h.x * sy + fx * cy };
}

int fieldedCount(int n, int f, bool budget) {
    if (!budget) return n;
    // the same requisition buys more cheap walkers: cost 1.0 is the baseline
    return std::max(1, (int)std::lround(n / faction(f).tech.cost));
}

int Battle::liveEnemies() const { int n = 0; for (auto& m : mechs) if (m.alive && m.team != 0) n++; return n; }
int Battle::liveUnits(int kind) const {
    int n = 0;
    for (auto& u : units) if (u.alive && u.team != 0 && (kind < 0 || (int)u.kind == kind)) n++;
    return n;
}

// ------------------------------------------------------------------ support units
const UnitDef& unitDef(UnitKind k) {
    //                         name                hp   speed alt  radius height stealth range  cd    damage
    static const UnitDef D[UNIT_KINDS] = {
        {"Tank",                650,  7,    0,   3.6f,  2.8f,  0,      480,  6.0f, 95},   // an older MBT: 105-125 mm gun
        {"Infantry squad",      150,  3.2f, 0,   4.0f,  1.8f,  0,      280,  1.2f, 1.5f}, // six men; rifles (ATGM: below)
        {"Stealth helicopter",  280,  34,   34,  4.5f,  3.0f,  150,    520,  8.0f, 80},   // ATGM pair
        {"Stealth fighter",     220,  150,  70,  5.0f,  2.0f,  110,    450,  12.0f, 90}}; // missile pair per pass
    return D[(int)k];
}
const InfantryKit& infantryKit(int f) {
    //                    name                   heavy weapon             hp    speed seenAt spot  wpn range dmg  cd   speed homing splash fire
    static const InfantryKit K[FACTION_COUNT] = {
        {"Ghost squad",          "ATGM team",              1.0f, 1.0f, 130, 220,  0, 420, 60,  9.0f, 150, 2.5f, 0,    0},    // Tianxia: hard to see
        {"Saqr squad",           "Saqr missile team",      1.0f, 1.0f, 220, 220,  0, 480, 60,  8.0f, 170, 3.2f, 0,    0},    // Tahaluf: better missiles
        {"Recon squad",          "ATGM team and drone",    1.0f, 1.0f, 220, 380,  0, 420, 60,  9.0f, 150, 2.5f, 0,    0},    // Pact: a drone spots far
        {"Fire squad",           "incendiary rocket team", 1.0f, 1.0f, 220, 220,  1, 320, 40,  7.0f, 120, 0,    4.0f, 1.0f}, // Sankofa: sets fires
        {"Anti-materiel squad",  "20 mm rifle team",       1.0f, 1.0f, 220, 220,  2, 520, 38,  5.0f, 1100, 0,   0,    0},    // Gran Colombia: kinetic
        {"Exosuit squad",        "ATGM team",              1.6f, 1.25f, 220, 220, 0, 420, 60,  9.0f, 150, 2.5f, 0,    0}};   // Empire: powered armour
    return K[std::clamp(f, 0, FACTION_COUNT - 1)];
}

// ------------------------------------------------------------------ sensors
float Battle::reconLeft(int team) const {
    if (team < 0 || team > 2 || teamFaction[team] < 0 || faction(teamFaction[team]).trait != Trait::Recon) return 0;
    return std::max(0.0f, RECON_REVEAL - time);
}
bool Battle::sees(int team, const Mech& t) const {
    if (t.team == team) return true;
    if (reconLeft(team) > 0) return true;
    float range = (faction(t.design.faction).trait == Trait::Jamming && t.revealT <= 0) ? JAM_RANGE : SENSOR_RANGE;
    for (auto& m : mechs) if (m.alive && m.team == team && std::hypot(m.x - t.x, m.z - t.z) < range) return true;
    for (auto& u : units) {
        if (!u.alive || u.team != team) continue;
        float r = range;
        if (u.kind == UnitKind::Infantry && range == SENSOR_RANGE) r = std::max(r, infantryKit(u.faction).spot);   // (not past jamming)
        if (std::hypot(u.pos.x - t.x, u.pos.z - t.z) < r) return true;
    }
    return false;
}
bool Battle::seesUnit(int team, const Unit& t) const {
    if (t.team == team) return true;
    const UnitDef& d = unitDef(t.kind);
    bool stealthy = d.stealth > 0 && t.revealT <= 0;
    if (!stealthy && reconLeft(team) > 0) return true;   // the Pact's opening reveal doesn't see stealth aircraft
    float range = stealthy ? d.stealth : t.kind == UnitKind::Infantry ? (t.revealT > 0 ? INFANTRY_SENSOR : infantryKit(t.faction).seenAt) : SENSOR_RANGE;
    for (auto& m : mechs) if (m.alive && m.team == team && len3(V3{m.x, 0, m.z} - V3{t.pos.x, 0, t.pos.z}) < range) return true;
    for (auto& u : units) if (u.alive && u.team == team && std::hypot(u.pos.x - t.pos.x, u.pos.z - t.pos.z) < range) return true;
    return false;
}
bool Battle::canLock(const Mech& m, const WeaponDef& w, const Unit& u) const {
    if (!u.alive || u.team == m.team) return false;
    if (u.seenBy >> m.team & 1) return true;
    return w.seeker > 0 && std::hypot(u.pos.x - m.x, u.pos.z - m.z) < w.seeker;
}
std::string Battle::ownerName(int owner) const {
    if (owner >= 0 && owner < (int)mechs.size()) return mechs[owner].design.name;
    int ui = -2 - owner;
    if (ui >= 0 && ui < (int)units.size()) return std::string("A ") + faction(units[ui].faction).shortName + " " + unitDef(units[ui].kind).name;
    return "Something";
}

static void makeMech(Mech& m, const MechDesign& d, int team, bool player, float x, float z, float yaw) {
    m = Mech();
    m.team = team; m.player = player; m.design = d; m.stats = computeStats(d); m.faction = d.faction;
    m.x = x; m.z = z; m.legYaw = m.torsoYaw = yaw;
    m.armorMax = m.armor = m.stats.armor; m.structureMax = m.structure = m.stats.structure;
    m.shieldMax = m.shield = m.stats.shield;
    m.orbitalCd = 20; m.airCd = 10;
    for (int i = 0; i < (int)d.mounts.size(); i++) {
        const WeaponDef* w = findWeapon(d.mounts[i].weapon);
        if (!w) continue;
        WeaponState ws; ws.mountIndex = i; ws.def = w; ws.hardpoint = d.mounts[i].hardpoint;
        ws.group = d.mounts[i].group; ws.ammo = w->ammo; ws.cooldown = 0.3f * (i % 3);
        m.weapons.push_back(ws);
    }
    // wanted fighting range from the loadout
    m.wantRange = m.stats.avgRange > 0 ? std::clamp(m.stats.avgRange * 0.55f, 30.0f, 260.0f) : 40.0f;
}

static ChassisId pickLegs(Rng& rng, const Unlocks& u) {
    std::vector<int> ok;
    for (int l = 0; l < CHASSIS_COUNT; l++) if (u.legOk(l)) ok.push_back(l);
    if (ok.empty()) return ChassisId::Biped;
    return (ChassisId)ok[rng.irange(0, (int)ok.size() - 1)];
}

void Battle::init(const BattleConfig& c) {
    cfg = c; rng = Rng(c.seed * 7919 + 13);
    mechs.clear(); shots.clear(); strikes.clear(); aircraft.clear(); fx.clear(); log.clear(); obstacles.clear();
    fires.clear(); units.clear(); time = 0; winner = -1; holdTime = 0; contested = false;
    bool three = c.enemyFaction2 >= 0 && c.enemyCount2 > 0;
    teamFaction[0] = c.player.faction; teamFaction[1] = c.enemyFaction; teamFaction[2] = three ? c.enemyFaction2 : -1;
    // starts: the player south, the enemy north, a second enemy east
    spawnX[0] = 0; spawnZ[0] = -cfg.arena * 0.7f;
    spawnX[1] = 0; spawnZ[1] = cfg.arena * 0.65f;
    spawnX[2] = cfg.arena * 0.65f; spawnZ[2] = cfg.arena * 0.1f;
    // rocks and ruins
    int n = 14 + rng.irange(0, 6);
    for (int i = 0; i < n; i++) {
        Obstacle o; o.r = rng.range(5, 14); o.h = o.r * rng.range(0.8f, 2.2f);
        o.x = rng.range(-cfg.arena * 0.8f, cfg.arena * 0.8f); o.z = rng.range(-cfg.arena * 0.8f, cfg.arena * 0.8f);
        bool clear = true;
        for (int t = 0; t < (three ? 3 : 2); t++) if (std::hypot(o.x - spawnX[t], o.z - spawnZ[t]) < 50) clear = false;
        if (cfg.hold && std::hypot(o.x, o.z) < cfg.holdRadius * 0.6f) clear = false;   // the zone stays open ground
        if (!clear) { i--; continue; }
        obstacles.push_back(o);
    }
    Mech p; makeMech(p, c.player, 0, true, spawnX[0], spawnZ[0], 0);
    p.id = 0; mechs.push_back(p);
    // the opposition: a mix of frames from what they have, heavier on hard
    auto addTeam = [&](int team, int fac, int baseCount, const Unlocks& u) {
        int count = fieldedCount(baseCount, fac, c.budget);
        if (team == 1) cfg.enemyCount = count; else cfg.enemyCount2 = count;
        int diff = std::clamp(c.difficulty, 0, 2);
        for (int i = 0; i < count; i++) {
            ChassisId ch = pickLegs(rng, u);
            static const float SIZE_ODDS[3][SIZE_COUNT] = {{0.45f, 0.40f, 0.15f, 0}, {0.25f, 0.40f, 0.27f, 0.08f}, {0.10f, 0.35f, 0.35f, 0.20f}};
            float r = rng.uni(); int sz = 0;
            for (float acc = SIZE_ODDS[diff][0]; sz < SIZE_COUNT - 1 && r > acc; acc += SIZE_ODDS[diff][++sz]) {}
            if (c.enemyLegs >= 0) ch = (ChassisId)c.enemyLegs;
            if (c.enemySize >= 0) sz = c.enemySize;
            MechDesign d = autoDesign((FactionId)fac, ch, (SizeId)sz, rng, diff, u);
            Mech e;
            if (team == 1) {
                float ang = rng.range(-0.8f, 0.8f);
                makeMech(e, d, 1, false, std::sin(ang) * cfg.arena * 0.6f + (i - count * 0.5f) * 14.0f, spawnZ[1] + rng.range(-20, 20), PI);
            } else {
                makeMech(e, d, 2, false, spawnX[2] + rng.range(-20, 20), spawnZ[2] + (i - count * 0.5f) * 16.0f + rng.range(-10, 10), -PI / 2);
            }
            e.id = (int)mechs.size();
            e.errTimer = rng.range(0, 1);
            mechs.push_back(e);
        }
    };
    addTeam(1, c.enemyFaction, c.enemyCount, c.enemyUnlocks);
    if (three) addTeam(2, c.enemyFaction2, c.enemyCount2, c.enemyUnlocks2);
    // support units with the enemy: tanks and infantry come in with its walkers, aircraft from beyond the edge
    auto addUnits = [&](UnitKind k, int n) {
        const UnitDef& d = unitDef(k);
        for (int i = 0; i < n; i++) {
            Unit u; u.kind = k; u.team = 1; u.faction = c.enemyFaction; u.hp = u.hpMax = d.hp * (k == UnitKind::Infantry ? infantryKit(u.faction).hpMul : 1.0f);
            u.cd = rng.range(1, d.cooldown); u.cd2 = rng.range(2, infantryKit(u.faction).cooldown); u.yaw = u.turret = PI;
            u.orbit = (i % 2) ? 1.0f : -1.0f;
            float spread = (i - (n - 1) * 0.5f);
            switch (k) {
                case UnitKind::Tank: u.pos = {spread * 30 + rng.range(-8, 8), 0, spawnZ[1] + 25 + rng.range(-10, 10)}; break;
                case UnitKind::Infantry:
                    u.pos = {spread * 40 + rng.range(-10, 10), 0, spawnZ[1] - 20 + rng.range(-15, 15)};
                    u.atgm = i % 2 == 0; break;
                case UnitKind::Heli: u.pos = {spread * 50, d.alt + rng.range(-3, 4), cfg.arena * 0.95f}; break;
                case UnitKind::Jet: u.pos = {spread * 80, d.alt, cfg.arena * 1.8f + i * 300}; u.cd = rng.range(0, 3); break;
            }
            for (auto& o : obstacles) {   // not inside a rock
                float dx = u.pos.x - o.x, dz = u.pos.z - o.z, dd = std::hypot(dx, dz);
                if (!isAir(k) && dd < o.r + d.radius + 1 && dd > 1e-3f) { u.pos.x = o.x + dx / dd * (o.r + d.radius + 1); u.pos.z = o.z + dz / dd * (o.r + d.radius + 1); }
            }
            units.push_back(u);
        }
    };
    addUnits(UnitKind::Tank, c.tanks); addUnits(UnitKind::Infantry, c.infantry);
    addUnits(UnitKind::Heli, c.helis); addUnits(UnitKind::Jet, c.jets);
}

// ------------------------------------------------------------------ damage
static void spawnFx(Battle& b, FxKind k, V3 p, float size, const float* col) {
    Fx f; f.kind = k; f.pos = p; f.size = size;
    for (int i = 0; i < 3; i++) f.color[i] = col ? col[i] : 1.0f;
    b.fx.push_back(f);
}
static void killMech(Battle& b, Mech& m, int killer);

static void damageMech(Battle& b, Mech& m, float dmg, V3 from, int owner, FireKind kind) {
    if (!m.alive) return;
    if (owner >= 0 && owner < (int)b.mechs.size()) b.mechs[owner].damageDealt += dmg;   // (< 0: a support unit)
    m.sinceHit = 0;
    // shields first: lasers burn through them, kinetic rounds glance off
    if (m.shield > 0) {
        float sd = dmg * vsShield(kind);
        if (m.stats.shieldMirror && (kind == FireKind::Beam || kind == FireKind::Plasma)) sd = dmg * 0.8f;   // (Kagami)
        m.shieldFlash = 0.25f;
        if (sd <= m.shield) { m.shield -= sd; return; }
        dmg *= (sd - m.shield) / sd;
        m.shield = 0;
    }
    // directional armour: hits from behind are worse
    float dx = from.x - m.x, dz = from.z - m.z;
    float ang = std::fabs(wrapPi(std::atan2(dx, dz) - m.torsoYaw));
    float mul = ang < 1.0f ? 0.9f : ang < 2.2f ? 1.1f : 1.4f;
    float d = dmg * mul * vsArmor(kind);
    float absorbed = std::min(m.armor, d);
    m.armor -= absorbed;
    float through = d - absorbed;
    // armour that is gone stops soaking up damage; a sliver leaks through even when armour is up
    through += absorbed * 0.04f;
    m.structure -= through;
    m.hitFlash = 0.15f;
    // structure damage knocks weapons out and slows the mech
    float frac = m.structure / std::max(1.0f, m.structureMax);
    int stage = frac < 0.30f ? 2 : frac < 0.60f ? 1 : 0;
    while (m.stage < stage) {
        m.stage++; m.slow *= 0.8f;
        std::vector<int> live;
        for (int i = 0; i < (int)m.weapons.size(); i++) if (!m.weapons[i].destroyed) live.push_back(i);
        if (!live.empty()) {
            int k = live[b.rng.irange(0, (int)live.size() - 1)];
            m.weapons[k].destroyed = true;
            static const float orange[3] = {1.0f, 0.5f, 0.2f};
            V3 mp = b.muzzleWorld(m, m.weapons[k].hardpoint);
            spawnFx(b, FxKind::Explosion, mp, 2.0f, orange);
            if (m.player) b.log.push_back(std::string(m.weapons[k].def->name) + " destroyed!");
        }
    }
    if (m.structure <= 0) killMech(b, m, owner);
}

static void killMech(Battle& b, Mech& m, int killer) {
    m.alive = false; m.structure = 0;
    const Chassis& c = chassisOf(m.design);
    static const float fire[3] = {1.0f, 0.6f, 0.2f};
    spawnFx(b, FxKind::Explosion, {m.x, c.hullY, m.z}, c.radius * 1.8f, fire);
    spawnFx(b, FxKind::Wreck, {m.x, 0, m.z}, c.radius, nullptr);
    std::string kn = b.ownerName(killer);
    if (killer >= 0 && killer < (int)b.mechs.size()) b.mechs[killer].kills++;
    b.log.push_back(kn + " destroyed " + m.design.name);
    // unstable reactors: Tahaluf wrecks take their neighbours with them
    float blast = faction(m.design.faction).tech.deathBlast;
    if (blast > 0) {
        float r = 24.0f + c.radius;
        spawnFx(b, FxKind::Explosion, {m.x, c.hullY, m.z}, r * 0.5f, fire);
        for (auto& o : b.mechs) {
            if (!o.alive || o.id == m.id) continue;
            float d = std::hypot(o.x - m.x, o.z - m.z);
            if (d < r) damageMech(b, o, blast * (c.mass / 60.0f + 0.5f) * (1 - d / r), {m.x, 0, m.z}, m.id, FireKind::Artillery);
        }
    }
}

static void addFire(Battle& b, V3 p, float strength, int owner, int team) {
    if (strength <= 0) return;
    p.y = 0;
    for (auto& f : b.fires)   // a fire already burning here just burns longer
        if (f.team == team && std::hypot(f.pos.x - p.x, f.pos.z - p.z) < f.r * 0.6f) { f.t = std::max(f.t, 5 + 2 * strength); f.strength = std::max(f.strength, strength); return; }
    if (b.fires.size() >= 80) b.fires.erase(b.fires.begin());
    Fire f; f.pos = p; f.r = 4 + 2 * strength; f.t = 5 + 2 * strength; f.strength = strength; f.owner = owner; f.team = team;
    b.fires.push_back(f);
}

// support units: tanks have armour (lasers do less), infantry shrug off overkill rounds, aircraft just take it
static void damageUnit(Battle& b, Unit& u, float dmg, int owner, FireKind kind) {
    if (!u.alive) return;
    float mul = 1;
    if (u.kind == UnitKind::Tank) mul = vsArmor(kind);
    else if (u.kind == UnitKind::Infantry && (kind == FireKind::Rail || kind == FireKind::Beam)) mul = 0.6f;
    dmg *= mul;
    if (owner >= 0 && owner < (int)b.mechs.size()) b.mechs[owner].damageDealt += dmg;
    u.hp -= dmg; u.hitFlash = 0.15f;
    if (u.hp > 0) return;
    u.alive = false; u.hp = 0;
    static const float c[3] = {1, 0.6f, 0.2f};
    const UnitDef& d = unitDef(u.kind);
    if (u.kind != UnitKind::Infantry) {
        spawnFx(b, FxKind::Explosion, u.pos + V3{0, d.height * 0.5f, 0}, isAir(u.kind) ? 5.0f : 4.0f, c);
        spawnFx(b, FxKind::Wreck, {u.pos.x, 0, u.pos.z}, u.kind == UnitKind::Tank ? 3.0f : 2.5f, nullptr);
    }
    if (owner >= 0 && owner < (int)b.mechs.size()) b.mechs[owner].unitKills++;
    std::string what = std::string(faction(u.faction).shortName) + " " + (u.kind == UnitKind::Infantry ? "infantry squad" : d.name);
    b.log.push_back(isAir(u.kind) ? what + " shot down" : b.ownerName(owner) + " destroyed a " + what);
}

static void explode(Battle& b, V3 p, float splash, float dmg, int owner, int team, FireKind kind, float fire = 0) {
    static const float orange[3] = {1.0f, 0.65f, 0.25f}, green[3] = {0.55f, 1.0f, 0.45f};
    spawnFx(b, FxKind::Explosion, p, splash * 0.6f + 0.6f, kind == FireKind::Plasma ? green : orange);
    addFire(b, p, fire, owner, team);
    if (splash <= 0) return;
    for (auto& o : b.mechs) {
        if (!o.alive || o.team == team || kind == FireKind::Flak) continue;
        float d = std::hypot(o.x - p.x, o.z - p.z) - chassisOf(o.design).radius;
        if (d < splash) {
            damageMech(b, o, dmg * (1.0f - std::max(0.0f, d) / splash * 0.7f), p, owner, kind);
            if (kind == FireKind::Plasma) o.heat += 35;   // plasma heats a walker through its armour
        }
    }
    for (auto& u : b.units) {
        if (!u.alive || u.team == team) continue;
        const UnitDef& d = unitDef(u.kind);
        if (isAir(u.kind)) {   // bursts near an aircraft (flak is made for this)
            float dd = len3(u.pos - p) - d.radius;
            if (dd < splash) damageUnit(b, u, dmg * (kind == FireKind::Flak ? 1.0f : 0.5f) * (1.0f - std::max(0.0f, dd) / splash * 0.6f), owner, kind);
        } else if (kind != FireKind::Flak) {
            float dd = std::hypot(u.pos.x - p.x, u.pos.z - p.z) - d.radius;
            // infantry in the open suffer most from blast
            if (dd < splash && p.y < d.height + splash) damageUnit(b, u, dmg * (u.kind == UnitKind::Infantry ? 1.4f : 1.0f) * (1.0f - std::max(0.0f, dd) / splash * 0.7f), owner, kind);
        }
    }
}

// ------------------------------------------------------------------ firing
static void fireWeapon(Battle& b, Mech& m, WeaponState& w, V3 aim) {
    const WeaponDef& d = *w.def;
    const TechProfile& t = faction(m.design.faction).tech;
    V3 mp = b.muzzleWorld(m, w.hardpoint);
    m.revealT = JAM_FIRE_REVEAL;   // firing gives a jammer away
    if (d.kind == FireKind::Melee) {   // a ram: hits the nearest enemy in front, within reach
        Mech* best = nullptr; float bd = 1e9f; float R = chassisOf(m.design).radius;
        for (auto& o : b.mechs) {
            if (!o.alive || o.team == m.team) continue;
            float dx = o.x - m.x, dz = o.z - m.z, dist = std::hypot(dx, dz) - R - chassisOf(o.design).radius;
            if (dist > d.range || std::fabs(wrapPi(std::atan2(dx, dz) - m.torsoYaw)) > 0.8f) continue;
            if (dist < bd) { bd = dist; best = &o; }
        }
        Unit* bu = nullptr;   // or a tank / squad in reach, if nearer
        for (auto& u : b.units) {
            if (!u.alive || u.team == m.team || isAir(u.kind)) continue;
            float dx = u.pos.x - m.x, dz = u.pos.z - m.z, dist = std::hypot(dx, dz) - R - unitDef(u.kind).radius;
            if (dist > d.range || std::fabs(wrapPi(std::atan2(dx, dz) - m.torsoYaw)) > 0.8f) continue;
            if (dist < bd) { bd = dist; bu = &u; best = nullptr; }
        }
        w.cooldown = d.cooldown;
        m.heat += d.heat;
        static const float c[3] = {1, 0.9f, 0.6f};
        if (best) {
            V3 hp = {(m.x + best->x) * 0.5f, chassisOf(best->design).hullY, (m.z + best->z) * 0.5f};
            damageMech(b, *best, d.damage * damageMul(t, d.kind), {m.x, 0, m.z}, m.id, d.kind);
            spawnFx(b, FxKind::Melee, hp, 2.5f, c);
        } else if (bu) {
            spawnFx(b, FxKind::Melee, {(m.x + bu->pos.x) * 0.5f, 1.5f, (m.z + bu->pos.z) * 0.5f}, 2.5f, c);
            damageUnit(b, *bu, d.damage * damageMul(t, d.kind), m.id, d.kind);
        }
        return;
    }
    // flak: an aircraft near the aim point gets radar-laid air bursts (led, with a guess at a fast mover's next
    // position); anything else gets armour-piercing shells along the gun line
    const Unit* flakAir = nullptr;
    if (d.kind == FireKind::Flak) {
        float bd = 1e9f;
        for (auto& u : b.units) {
            if (!isAir(u.kind) || !b.canLock(m, d, u)) continue;
            float dd = len3(u.pos - aim);
            if (dd < unitDef(u.kind).radius + 20 && dd < bd) { bd = dd; flakAir = &u; }
        }
        if (flakAir) {
            float sp = len3(flakAir->vel) * 0.1f, dist = len3(flakAir->pos - mp);
            aim = flakAir->pos + flakAir->vel * (dist / d.speed) + V3{b.rng.gauss() * sp, b.rng.gauss() * sp * 0.5f, b.rng.gauss() * sp};
        }
    }
    V3 dir = norm3(aim - mp);
    // weapons are fixed to the torso: they can only swing so far off its facing
    float yaw = std::atan2(dir.x, dir.z);
    float off = wrapPi(yaw - m.torsoYaw);
    float lim = 0.22f;
    if (std::fabs(off) > lim && !(isAirOnly(d.kind) || flakAir)) {   // (anti-air mounts slew on their own: any direction)
        yaw = m.torsoYaw + (off > 0 ? lim : -lim);
        float h = std::sqrt(dir.x * dir.x + dir.z * dir.z);
        dir = {std::sin(yaw) * h, dir.y, std::cos(yaw) * h};
        dir = norm3(dir);
    }
    float horiz = std::hypot(aim.x - mp.x, aim.z - mp.z);
    for (int i = 0; i < d.count; i++) {
        float spreadDeg = d.spread / std::max(0.3f, t.accuracy * m.stats.stability);   // fire control x a steady frame
        if (d.kind == FireKind::Flak && !flakAir) spreadDeg *= 0.5f;   // flat-shooting AP shells group tighter than air bursts
        // heavier mechs are steadier gun platforms; a charging light mech is not
        float sy = b.rng.gauss() * spreadDeg * PI / 180.0f * 0.5f, sp = b.rng.gauss() * spreadDeg * PI / 180.0f * 0.5f;
        Projectile p; p.owner = m.id; p.team = m.team; p.pos = p.prev = mp; p.damage = d.damage * damageMul(t, d.kind); p.src = d.kind; p.fire = d.fire;
        p.splash = d.splash; p.life = d.range * t.range / d.speed * 1.15f; p.color[0] = d.color[0]; p.color[1] = d.color[1]; p.color[2] = d.color[2];
        float speed = d.speed;
        V3 dd = dir;
        float ya = std::atan2(dd.x, dd.z) + sy;
        float hz = std::sqrt(dd.x * dd.x + dd.z * dd.z);
        float pitch = std::atan2(dd.y, hz) + sp;
        switch (d.kind) {
            case FireKind::Bullet: p.kind = ProjKind::Bullet; break;
            case FireKind::Beam: p.kind = ProjKind::Beam; p.life = d.range * t.range / d.speed * 1.05f; break;
            case FireKind::Rail: p.kind = ProjKind::Rail; break;
            case FireKind::Rocket: p.kind = ProjKind::Rocket; p.gravity = GRAV * 0.15f; ya += b.rng.gauss() * 0.02f; speed *= b.rng.range(0.9f, 1.1f); break;
            case FireKind::Missile: {
                p.kind = ProjKind::Missile; p.homing = d.homing * t.homing; p.gravity = 0;
                pitch = std::max(pitch, 0.15f) + b.rng.gauss() * 0.06f; ya += b.rng.gauss() * 0.10f;
                p.life = d.range * t.range / d.speed * 1.6f;
                // lock on whatever is nearest the aim point on the other team
                // (a jammer the sensors can't see can't be locked: the missile flies at the aim point)
                float bd = 1e9f;
                for (auto& o : b.mechs) if (o.alive && o.team != m.team && b.sees(m.team, o)) {
                    float dd2 = std::hypot(o.x - aim.x, o.z - aim.z);
                    if (dd2 < bd && dd2 < 45) { bd = dd2; p.target = o.id; }
                }
                for (int ui = 0; ui < (int)b.units.size(); ui++) {   // tanks, squads and helicopters can be locked too
                    const Unit& u = b.units[ui];
                    if (!u.alive || u.team == m.team || u.kind == UnitKind::Jet || !(u.seenBy >> m.team & 1)) continue;
                    float dd2 = std::hypot(u.pos.x - aim.x, u.pos.z - aim.z);
                    if (dd2 < bd && dd2 < 45) { bd = dd2; p.target = -1; p.targetUnit = ui; }
                }
                break; }
            case FireKind::Sam: {   // hunts the enemy aircraft nearest the aim that it can lock
                p.kind = ProjKind::Missile; p.antiAir = true; p.homing = d.homing; p.gravity = 0; p.seekerTier = d.tier;
                pitch = std::max(pitch, 0.35f) + b.rng.gauss() * 0.05f; ya += b.rng.gauss() * 0.08f;
                p.life = d.range / d.speed * 1.8f;
                float bd = 1e9f;
                for (int ui = 0; ui < (int)b.units.size(); ui++) {
                    const Unit& u = b.units[ui];
                    if (!isAir(u.kind) || !b.canLock(m, d, u)) continue;
                    float dd2 = len3(u.pos - aim);
                    if (dd2 < bd) { bd = dd2; p.targetUnit = ui; }
                }
                break; }
            case FireKind::Flak:
                p.kind = ProjKind::Bullet;
                if (flakAir) {   // time-fused shells: burst where the aircraft is (or near one on the way)
                    p.antiAir = true;
                    p.life = std::min(len3(aim - mp) / speed, d.range / speed) * b.rng.range(0.97f, 1.03f);
                } else { p.splash = 0; p.damage *= FLAK_GROUND_MUL; }   // armour-piercing, direct hits only
                break;
            case FireKind::Grenade: {
                p.kind = ProjKind::Shell; p.gravity = GRAV; p.lobbed = true;
                float pt; solveArc(speed, GRAV, horiz, aim.y - mp.y, pt, true);
                pitch = pt + sp; p.life = 8;
                break; }
            case FireKind::Plasma: p.kind = ProjKind::Plasma; p.life = d.range / d.speed * 1.1f; break;
            case FireKind::Melee: break;
            case FireKind::Artillery: {
                p.kind = ProjKind::Shell; p.gravity = GRAV; p.lobbed = true;
                float pt; solveArc(speed, GRAV, horiz, aim.y - mp.y, pt);
                pitch = pt + sp; p.life = 12;
                break; }
        }
        p.vel = {std::sin(ya) * std::cos(pitch) * speed, std::sin(pitch) * speed, std::cos(ya) * std::cos(pitch) * speed};
        b.shots.push_back(p);
    }
    spawnFx(b, FxKind::Muzzle, mp + dir * 1.5f, 0.6f + d.size * 0.5f, d.color);
    w.cooldown = d.cooldown / std::max(0.2f, m.stats.powerFactor);
    if (w.ammo > 0) w.ammo--;
    m.heat += d.heat;
    if (m.heat > m.stats.heatCap) { m.heat = m.stats.heatCap; m.overheated = true; }
}

// ------------------------------------------------------------------ movement
static void collide(Battle& b, Mech& m) {
    float R = chassisOf(m.design).radius;
    for (auto& o : b.obstacles) {
        float dx = m.x - o.x, dz = m.z - o.z, d = std::hypot(dx, dz), minD = o.r * 0.9f + R * 0.8f;
        if (d < minD && d > 1e-3f) { m.x = o.x + dx / d * minD; m.z = o.z + dz / d * minD; }
    }
    for (auto& e : b.mechs) {
        if (!e.alive || e.id == m.id) continue;
        float dx = m.x - e.x, dz = m.z - e.z, d = std::hypot(dx, dz);
        float minD = (R + chassisOf(e.design).radius) * 0.8f;
        if (d < minD && d > 1e-3f) { float push = (minD - d) * 0.5f; m.x += dx / d * push; m.z += dz / d * push; }
    }
    float lim = b.cfg.arena - R;
    m.x = std::clamp(m.x, -lim, lim); m.z = std::clamp(m.z, -lim, lim);
}

static void driveMech(Battle& b, Mech& m, float dt, float fwd, float side, float wantTorso) {
    const MechStats& s = m.stats;
    float top = s.speed * m.slow * (m.overheated ? 0.85f : 1.0f);
    // torso turns toward the aim, limited by its own rate
    m.torsoYaw = turnToward(m.torsoYaw, wantTorso, s.torsoTurn * PI / 180.0f * dt);
    // intended velocity: relative to the torso
    float sy = std::sin(m.torsoYaw), cy = std::cos(m.torsoYaw);
    float wx = sy * fwd + cy * side, wz = cy * fwd - sy * side;
    float wl = std::hypot(wx, wz);
    if (wl > 1) { wx /= wl; wz /= wl; wl = 1; }
    float tx = wx * top * (fwd < 0 ? 0.6f : 1.0f), tz = wz * top * (fwd < 0 ? 0.6f : 1.0f);
    // heavy walkers accelerate slowly
    float accel = std::clamp(18.0f / std::max(1.0f, m.stats.mass / 40.0f), 3.0f, 18.0f);
    float ax = tx - m.vx, az = tz - m.vz, al = std::hypot(ax, az);
    float step = accel * dt;
    if (al > step) { ax *= step / al; az *= step / al; }
    m.vx += ax; m.vz += az;
    m.x += m.vx * dt; m.z += m.vz * dt;
    float sp = std::hypot(m.vx, m.vz);
    m.speedNow = sp;
    if (sp > 0.5f) m.legYaw = turnToward(m.legYaw, std::atan2(m.vx, m.vz), s.turn * PI / 180.0f * dt);
    m.walkDist += sp * dt;
    collide(b, m);
}

// ------------------------------------------------------------------ AI
// the nearest enemy (any other team) this walker's side can see
static Mech* nearestFoe(Battle& b, Mech& m) {
    Mech* best = nullptr; float bd = 1e9f;
    for (auto& o : b.mechs) {
        if (!o.alive || o.team == m.team || !(o.seenBy >> m.team & 1)) continue;
        float d = std::hypot(o.x - m.x, o.z - m.z);
        if (d < bd) { bd = d; best = &o; }
    }
    return best;
}

static bool lineBlocked(Battle& b, V3 a, V3 c) {
    for (auto& o : b.obstacles) {
        // 2D segment vs circle, ignoring shots that pass over
        float dx = c.x - a.x, dz = c.z - a.z, l2 = dx * dx + dz * dz;
        float t = l2 > 0 ? std::clamp(((o.x - a.x) * dx + (o.z - a.z) * dz) / l2, 0.0f, 1.0f) : 0;
        float px = a.x + dx * t, pz = a.z + dz * t, py = a.y + (c.y - a.y) * t;
        if (std::hypot(px - o.x, pz - o.z) < o.r * 0.9f && py < o.h) return true;
    }
    return false;
}

// anti-air: SAMs at the nearest aircraft they can lock; flak leads its target
static void aiAntiAir(Battle& b, Mech& m) {
    for (auto& w : m.weapons) {
        if (!isAntiAir(w.def->kind) || w.destroyed || w.cooldown > 0 || m.overheated || w.ammo == 0) continue;
        const Unit* best = nullptr; float bd = 1e9f;
        for (auto& u : b.units) {
            if (!isAir(u.kind) || !b.canLock(m, *w.def, u)) continue;
            float d = len3(u.pos - V3{m.x, chassisOf(m.design).hullY, m.z});
            if (d < bd && d < w.def->range * 0.85f) { bd = d; best = &u; }
        }
        if (!best) continue;
        fireWeapon(b, m, w, best->pos);   // (flak leads it there)
    }
}

static float hpFrac(const Mech& o) { return (o.armor + o.structure + o.shield) / std::max(1.0f, o.armorMax + o.structureMax + o.shieldMax); }
// the enemy walker worth shooting (tactical AI): near, already hurt, the one teammates are on (focus fire), and the
// one it is already on (no dithering); far out of reach counts against
static Mech* chooseFoe(Battle& b, Mech& m) {
    Mech* best = nullptr; float bs = 1e9f;
    for (auto& o : b.mechs) {
        if (!o.alive || o.team == m.team || !(o.seenBy >> m.team & 1)) continue;
        float d = std::hypot(o.x - m.x, o.z - m.z);
        float sc = d * (0.45f + 0.55f * hpFrac(o));
        int mates = 0;
        for (auto& f : b.mechs) if (f.alive && f.team == m.team && f.id != m.id && f.target == o.id) mates++;
        sc *= mates >= 2 ? 0.64f : mates == 1 ? 0.8f : 1.0f;
        if (o.id == m.target) sc *= 0.75f;
        if (d > m.stats.maxRange * 1.1f) sc *= 1.4f;
        if (sc < bs) { bs = sc; best = &o; }
    }
    return best;
}

// what a walker fights: an enemy walker it can see, unless a tank or squad is much closer; with no ground target, a
// helicopter in sight (guns can hit one; jets are for anti-air)
struct AiTarget { float x = 0, z = 0, y = 0, vx = 0, vz = 0, radius = 1, yaw = 0; bool air = false, infantry = false; int mech = -1; };
static bool pickTarget(Battle& b, Mech& m, AiTarget& t, bool tactical) {
    Mech* foe = tactical ? chooseFoe(b, m) : nearestFoe(b, m);
    float md = foe ? std::hypot(foe->x - m.x, foe->z - m.z) : 1e9f;
    const Unit* gu = nullptr; const Unit* au = nullptr; float gd = 1e9f, ad = 1e9f;
    for (auto& u : b.units) {
        if (!u.alive || u.team == m.team || !(u.seenBy >> m.team & 1)) continue;
        float d = std::hypot(u.pos.x - m.x, u.pos.z - m.z);
        if (!isAir(u.kind)) { if (d < gd) { gd = d; gu = &u; } }
        else if (u.kind == UnitKind::Heli && d < ad) { ad = d; au = &u; }
    }
    auto fromUnit = [&](const Unit& u) {
        const UnitDef& d = unitDef(u.kind);
        t.x = u.pos.x; t.z = u.pos.z; t.vx = u.vel.x; t.vz = u.vel.z; t.radius = d.radius; t.yaw = u.yaw;
        t.y = isAir(u.kind) ? u.pos.y : d.height * 0.5f; t.air = isAir(u.kind); t.infantry = u.kind == UnitKind::Infantry;
    };
    if (gu && (!foe || gd < md * 0.6f || gd < 90)) { fromUnit(*gu); return true; }
    if (foe) {
        const Chassis& fc = chassisOf(foe->design);
        t.x = foe->x; t.z = foe->z; t.vx = foe->vx; t.vz = foe->vz; t.y = fc.hullY; t.radius = fc.radius; t.air = false;
        t.yaw = foe->torsoYaw; t.mech = foe->id;
        return true;
    }
    if (au) { fromUnit(*au); return true; }
    return false;
}

// no enemy in sensor range: go where one was last seen, else take the middle (the hold zone), else sweep toward
// the nearest enemy start
static void aiSearch(Battle& b, Mech& m, float dt) {
    float tx, tz;
    if (b.time - m.lastT < 12) { tx = m.lastX; tz = m.lastZ; }
    else if (std::hypot(m.x, m.z) > 50) { tx = 0; tz = 0; }
    else {
        int best = m.team == 0 ? 1 : 0; float bd = 1e9f;
        for (int t = 0; t < 3; t++) {
            if (t == m.team) continue;
            bool any = false; for (auto& o : b.mechs) if (o.alive && o.team == t) any = true;
            float d = std::hypot(b.spawnX[t] - m.x, b.spawnZ[t] - m.z);
            if (any && d < bd) { bd = d; best = t; }
        }
        tx = b.spawnX[best]; tz = b.spawnZ[best];
    }
    float want = std::atan2(tx - m.x, tz - m.z);
    float rel = wrapPi(want - m.torsoYaw);
    driveMech(b, m, dt, std::hypot(tx - m.x, tz - m.z) > 15 ? (std::fabs(rel) < 1.2f ? 0.8f : 0.2f) : 0, 0, want);
}

// steer round rocks in the way (a world-space push); `skipNear` ignores the rock a walker is hiding behind
static void avoidRocks(Battle& b, const Mech& m, float& ax, float& az, float skipX = 1e9f, float skipZ = 1e9f) {
    float Rm = chassisOf(m.design).radius;
    for (auto& o : b.obstacles) {
        if (std::hypot(o.x - skipX, o.z - skipZ) < o.r + Rm + 6) continue;
        float ox = o.x - m.x, oz = o.z - m.z, od = std::hypot(ox, oz);
        if (od < o.r + Rm + 14 && od > 0.01f) { ax -= ox / od * (1.0f - od / (o.r + Rm + 14)); az -= oz / od * (1.0f - od / (o.r + Rm + 14)); }
    }
}
// a world-space wish to move, in the torso's frame (driveMech's fwd/side)
static void worldMove(const Mech& m, float wx, float wz, float& fwd, float& side) {
    float sy = std::sin(m.torsoYaw), cy = std::cos(m.torsoYaw);
    fwd += wx * sy + wz * cy; side += wx * cy - wz * sy;
}
// aim with a wandering error that fire control (and difficulty) shrinks, then fire what is in range, in arc, with a clear
// line. The tactical AI also keeps its heat down (no shutdowns) unless the target is nearly dead.
static void aiFire(Battle& b, Mech& m, const AiTarget& foe, float dt, float diffScale, bool tactical) {
    float dx = foe.x - m.x, dz = foe.z - m.z, dist = std::hypot(dx, dz), toFoe = std::atan2(dx, dz);
    float rel = wrapPi(toFoe - m.torsoYaw);
    m.errTimer -= dt;
    if (m.errTimer <= 0) {
        float acc = std::max(0.3f, faction(m.design.faction).tech.accuracy) * diffScale;
        m.aimErrYaw = b.rng.gauss() * 0.05f / acc; m.aimErrPitch = b.rng.gauss() * 0.02f / acc;
        m.errTimer = b.rng.range(0.4f, 1.0f);
    }
    V3 tp = {foe.x + foe.vx * 0.35f, foe.y, foe.z + foe.vz * 0.35f};
    V3 aim = {tp.x + std::cos(toFoe) * m.aimErrYaw * dist, tp.y, tp.z - std::sin(toFoe) * m.aimErrYaw * dist};
    // support calls (none since the balance reset; kept for later): aim where the target will be when it lands
    if (dist > 80 && dist < 600 && b.rng.chance(dt * 0.5f * diffScale)) {
        V3 lead = {foe.x + foe.vx * ORBITAL_DELAY * 0.6f, 0, foe.z + foe.vz * ORBITAL_DELAY * 0.6f};
        if (!b.callOrbital(m, lead)) b.callAir(m, {foe.x, 0, foe.z});
    }
    bool finish = foe.mech >= 0 && hpFrac(b.mechs[foe.mech]) < 0.15f;
    bool anyClear = false;
    for (auto& w : m.weapons) {
        if (w.destroyed || w.cooldown > 0 || m.overheated || w.ammo == 0 || isAirOnly(w.def->kind)) continue;
        if (foe.air && isLobbed(w.def->kind)) continue;
        if (tactical && !finish && m.heat + w.def->heat > m.stats.heatCap * 0.9f) continue;
        if (w.def->kind == FireKind::Melee) {   // only when it can reach
            if (foe.air) continue;
            float reach = w.def->range + chassisOf(m.design).radius + foe.radius;
            if (dist < reach && std::fabs(rel) < 0.7f) fireWeapon(b, m, w, aim);
            continue;
        }
        V3 mp = b.muzzleWorld(m, w.hardpoint);
        float range = w.def->range * faction(m.design.faction).tech.range;
        V3 waim = aim;
        if (tactical && !isGuided(w.def->kind) && w.def->speed > 0) {
            // lead by this gun's own flight time (the basic AI guesses a fixed third of a second)
            float tof = std::min(2.0f, std::hypot(foe.x - mp.x, foe.z - mp.z) / w.def->speed);
            waim.x += foe.vx * (tof - 0.35f); waim.z += foe.vz * (tof - 0.35f);
        }
        float horiz = std::hypot(waim.x - mp.x, waim.z - mp.z);
        if (horiz > range * 0.95f) continue;
        if (std::fabs(rel) > 0.28f) continue;
        if (!isLobbed(w.def->kind)) { if (lineBlocked(b, mp, waim)) continue; anyClear = true; }
        // artillery and mortars can't hit anything close
        if (w.def->kind == FireKind::Artillery && horiz < 60) continue;
        fireWeapon(b, m, w, waim);
    }
    // a blocked line of fire: the tactical AI moves to clear it
    V3 hull = {m.x, chassisOf(m.design).hullY, m.z};
    if (anyClear || !lineBlocked(b, hull, aim)) m.blockedT = 0; else m.blockedT += dt;
}

// the basic AI (easy difficulty): close to its range, strafe at random, shoot
static void aiThinkBasic(Battle& b, Mech& m, float dt, float diffScale) {
    aiAntiAir(b, m);
    AiTarget foe;
    if (!pickTarget(b, m, foe, false)) { aiSearch(b, m, dt); return; }
    if (!foe.air) { m.lastX = foe.x; m.lastZ = foe.z; m.lastT = b.time; }
    float dx = foe.x - m.x, dz = foe.z - m.z, dist = std::hypot(dx, dz);
    float toFoe = std::atan2(dx, dz);
    m.strafeTimer -= dt;
    if (m.strafeTimer <= 0) { m.strafeDir = b.rng.chance(0.5f) ? 1.0f : -1.0f; m.strafeTimer = b.rng.range(1.5f, 4.0f); }
    float fwd = 0, side = 0;
    if (dist > m.wantRange * 1.15f) fwd = 1;
    else if (dist < m.wantRange * 0.6f) fwd = -0.7f;
    else fwd = 0.1f;
    side = m.strafeDir * (dist < m.wantRange * 1.5f ? 0.7f : 0.2f);
    float avoidX = 0, avoidZ = 0;
    avoidRocks(b, m, avoidX, avoidZ);
    worldMove(m, avoidX * 2.0f, avoidZ * 2.0f, fwd, side);
    fwd = std::clamp(fwd, -1.0f, 1.0f); side = std::clamp(side, -1.0f, 1.0f);
    driveMech(b, m, dt, fwd, side, toFoe);
    aiFire(b, m, foe, dt, diffScale, false);
}

// a spot behind a rock (from the enemy's side) within reach, tall enough to hide the hull, not toward the enemy
static bool findCover(Battle& b, const Mech& m, float fx, float fz, float& cx, float& cz) {
    const Chassis& c = chassisOf(m.design);
    float best = 1e9f;
    for (auto& o : b.obstacles) {
        if (o.h < c.hullY) continue;
        float ax = o.x - fx, az = o.z - fz, al = std::hypot(ax, az);
        if (al < 1) continue;
        float px = o.x + ax / al * (o.r + c.radius + 2), pz = o.z + az / al * (o.r + c.radius + 2);
        if (std::fabs(px) > b.cfg.arena - c.radius || std::fabs(pz) > b.cfg.arena - c.radius) continue;
        float d = std::hypot(px - m.x, pz - m.z);
        if (d > 130) continue;
        if (!lineBlocked(b, {px, c.hullY, pz}, {fx, c.hullY, fz})) continue;
        float toward = std::hypot(px - fx, pz - fz) < std::hypot(m.x - fx, m.z - fz) - 25 ? 80.0f : 0.0f;
        if (d + toward < best) { best = d + toward; cx = px; cz = pz; }
    }
    return best < 1e9f;
}

// the tactical AI (normal and hard): focus fire on hurt enemies, gunnery that leads by each gun's own shell speed,
// always on the move and circling toward the enemy's rear (teammates spread round it: crossfire), closing on a
// longer-ranged enemy, cover to cool down or let shields recharge, falling back when beaten, dodging missiles, and
// walking over infantry. `walker_balance ai` measures it against the basic AI.
static void aiThinkTactical(Battle& b, Mech& m, float dt, float diffScale) {
    aiAntiAir(b, m);
    AiTarget foe;
    if (!pickTarget(b, m, foe, true)) { m.target = -1; m.aiMode = 0; aiSearch(b, m, dt); return; }
    m.target = foe.mech;
    if (!foe.air) { m.lastX = foe.x; m.lastZ = foe.z; m.lastT = b.time; }
    const Mech* fm = foe.mech >= 0 ? &b.mechs[foe.mech] : nullptr;
    float dx = foe.x - m.x, dz = foe.z - m.z, dist = std::max(0.01f, std::hypot(dx, dz));
    float toFoe = std::atan2(dx, dz);
    // the odds: what each side has left x what it can still fire
    auto punch = [](const Mech& o) {
        int live = 0; for (auto& w : o.weapons) if (!w.destroyed) live++;
        return std::max(1.0f, o.stats.dps) * (o.weapons.empty() ? 0.0f : (float)live / o.weapons.size());
    };
    float odds = fm ? ((m.armor + m.structure + m.shield) * punch(m) + 1) / ((fm->armor + fm->structure + fm->shield) * punch(*fm) + 1) : 2.0f;
    for (auto& f : b.mechs) if (fm && f.alive && f.team == m.team && f.id != m.id && f.target == fm->id) odds *= 1.6f;   // help is here
    bool hot = m.overheated || m.heat > m.stats.heatCap * 0.8f;
    bool shieldDown = m.shieldMax > 0 && m.shield < m.shieldMax * 0.2f;
    m.modeT -= dt;
    // modes: fight; cover (cool down, let the shield come back); fall back (beaten: toward cover or a teammate)
    if (fm && m.aiMode == 0 && m.modeT <= 0) {
        bool beaten = hpFrac(m) < 0.35f && odds < 0.6f;
        if ((hot || shieldDown || beaten) && findCover(b, m, foe.x, foe.z, m.coverX, m.coverZ)) { m.aiMode = beaten ? 2 : 1; m.modeT = beaten ? 9 : 7; }
        else if (beaten) { m.aiMode = 2; m.modeT = 6; m.coverX = m.x - dx / dist * 60; m.coverZ = m.z - dz / dist * 60; }
    } else if (m.aiMode != 0) {
        bool done = m.aiMode == 1 ? (!m.overheated && m.heat < m.stats.heatCap * 0.4f && (m.shieldMax <= 0 || m.shield > m.shieldMax * 0.75f))
                                  : odds > 0.9f;
        if (done || m.modeT <= 0 || !fm) { m.aiMode = 0; m.modeT = 4; }   // back in (and not straight back out)
    }
    float wx = 0, wz = 0, skipX = 1e9f, skipZ = 1e9f;
    if (m.aiMode != 0) {   // to the cover spot (or away), torso still on the enemy
        float cx = m.coverX - m.x, cz = m.coverZ - m.z, cl = std::hypot(cx, cz);
        if (cl > 2) { wx = cx / cl * std::min(1.0f, cl / 8); wz = cz / cl * std::min(1.0f, cl / 8); }
        skipX = m.coverX; skipZ = m.coverZ;
    } else if (foe.infantry) {   // walk over them
        wx = dx / dist; wz = dz / dist;
    } else {
        // its range against the enemy's: stand off a shorter-ranged enemy, close on a longer-ranged one
        // (closer than its loadout's average range: hits land more often, and standing off loses team fights)
        float want = m.wantRange * 0.6f;
        if (fm && fm->stats.maxRange > m.stats.maxRange * 1.15f) want *= 0.75f;   // close on a longer-ranged enemy
        if (m.blockedT > 1.0f) want *= 0.8f;
        // keep the range: in or out along the line to the enemy
        float radial = std::clamp((dist - want) / std::max(20.0f, want * 0.3f), -0.8f, 1.0f);
        wx = dx / dist * radial; wz = dz / dist * radial;
        // and always circle (a walker standing still is easy to hit), working round toward the enemy's rear where its
        // armour is weakest; teammates on the same enemy spread to different sides
        m.strafeTimer -= dt;
        if (m.strafeTimer <= 0) { m.strafeDir = b.rng.chance(0.5f) ? 1.0f : -1.0f; m.strafeTimer = b.rng.range(1.2f, 3.0f); }
        float aMe = std::atan2(m.x - foe.x, m.z - foe.z), dir = m.strafeDir;
        if (fm) {
            int idx = 0, n = 0;
            for (auto& f : b.mechs) if (f.alive && f.team == m.team && f.target == fm->id) { if (f.id < m.id) idx++; n++; }
            static const float SPREAD[5] = {0, 0.9f, -0.9f, 1.6f, -1.6f};
            float off = wrapPi(fm->torsoYaw + PI + (n > 1 ? SPREAD[idx % 5] : 0) - aMe);
            if (std::fabs(off) > 0.35f && m.blockedT <= 1.0f) dir = off > 0 ? 1.0f : -1.0f;
        }
        if (m.blockedT > 1.0f && m.strafeTimer < 0.5f) m.strafeTimer = 0.5f;   // keep going round the rock in the way
        const float tang = 0.8f;
        wx += std::cos(aMe) * dir * tang; wz -= std::sin(aMe) * dir * tang;
    }
    // dodge the nearest missile homing on it: step across its path
    const Projectile* threat = nullptr; float td = 140;
    for (auto& p : b.shots) {
        if (p.dead || p.kind != ProjKind::Missile || p.antiAir || p.target != m.id) continue;
        float d = std::hypot(p.pos.x - m.x, p.pos.z - m.z);
        if (d < td) { td = d; threat = &p; }
    }
    if (threat) {
        float vx = threat->vel.x, vz = threat->vel.z, vl = std::max(0.01f, std::hypot(vx, vz));
        float px = -vz / vl, pz = vx / vl;   // across its path, on the side it is already on
        if ((m.x - threat->pos.x) * px + (m.z - threat->pos.z) * pz < 0) { px = -px; pz = -pz; }
        wx += px * 1.2f; wz += pz * 1.2f;
    }
    float avoidX = 0, avoidZ = 0;
    avoidRocks(b, m, avoidX, avoidZ, skipX, skipZ);
    wx += avoidX * 2.0f; wz += avoidZ * 2.0f;
    float fwd = 0, side = 0;
    worldMove(m, wx, wz, fwd, side);
    fwd = std::clamp(fwd, -1.0f, 1.0f); side = std::clamp(side, -1.0f, 1.0f);
    driveMech(b, m, dt, fwd, side, toFoe);
    aiFire(b, m, foe, dt, diffScale, true);
}

static void aiThink(Battle& b, Mech& m, float dt, float diffScale) {
    if (b.cfg.difficulty == 0 || (b.cfg.basicAiTeams >> m.team & 1)) aiThinkBasic(b, m, dt, diffScale);
    else aiThinkTactical(b, m, dt, diffScale);
}

static void playerThink(Battle& b, Mech& m, float dt, const PlayerInput& in) {
    driveMech(b, m, dt, in.move, in.strafe, in.aimYaw);
    if (in.hasAim && in.orbital) b.callOrbital(m, {in.aimPoint.x, 0, in.aimPoint.z});
    if (in.hasAim && in.airStrike) b.callAir(m, {in.aimPoint.x, 0, in.aimPoint.z});
    for (auto& w : m.weapons) {
        bool want = w.group == 2 ? in.fire2 : in.fire1;
        if (!want || w.destroyed || w.cooldown > 0 || m.overheated || w.ammo == 0) continue;
        if (w.def->kind == FireKind::Sam) {   // SAMs only launch with an aircraft they can lock in reach (no wasted missiles)
            bool any = false;
            for (auto& u : b.units) if (isAir(u.kind) && b.canLock(m, *w.def, u) && std::hypot(u.pos.x - m.x, u.pos.z - m.z) < w.def->range) any = true;
            if (!any) continue;
        }
        V3 aim = in.hasAim ? in.aimPoint : V3{m.x + std::sin(m.torsoYaw) * 200, chassisOf(m.design).hullY, m.z + std::cos(m.torsoYaw) * 200};
        fireWeapon(b, m, w, aim);
    }
}

// ------------------------------------------------------------------ support
bool Battle::callOrbital(Mech& m, V3 target) {
    if (!(faction(m.design.faction).tech.orbital || cfg.supportForAll) || m.orbitalCd > 0 || !m.alive) return false;
    Strike s; s.target = target; s.owner = m.id; s.team = m.team; s.t = ORBITAL_DELAY;
    strikes.push_back(s); m.orbitalCd = ORBITAL_CD;
    if (m.player) log.push_back("Orbital strike inbound");
    return true;
}
bool Battle::callAir(Mech& m, V3 target) {
    if (!(faction(m.design.faction).tech.airSupport || cfg.supportForAll) || m.airCd > 0 || !m.alive) return false;
    // two bombers come in from behind the caller and pass over the target
    float dx = target.x - m.x, dz = target.z - m.z, l = std::hypot(dx, dz);
    if (l < 1) { dx = std::sin(m.torsoYaw); dz = std::cos(m.torsoYaw); l = 1; }
    dx /= l; dz /= l;
    for (int k = -1; k <= 1; k += 2) {
        Aircraft a; a.owner = m.id; a.team = m.team; a.target = target;
        float side = k * 14.0f;
        a.pos = {target.x - dx * 520 + dz * side, 70, target.z - dz * 520 - dx * side};
        a.vel = {dx * 140, 0, dz * 140};
        a.dropT = k > 0 ? 0.06f : 0;
        aircraft.push_back(a);
    }
    m.airCd = AIR_CD;
    if (m.player) log.push_back("Air strike inbound");
    return true;
}
static void stepSupport(Battle& b, float dt) {
    for (auto& s : b.strikes) {
        s.t -= dt;
        if (s.t <= 0) {
            static const float c[3] = {0.6f, 0.85f, 1.0f};
            spawnFx(b, FxKind::Orbital, s.target, ORBITAL_RADIUS, c);
            explode(b, {s.target.x, 1, s.target.z}, ORBITAL_RADIUS, ORBITAL_DAMAGE, s.owner, s.team, FireKind::Beam);
        }
    }
    b.strikes.erase(std::remove_if(b.strikes.begin(), b.strikes.end(), [](const Strike& s) { return s.t <= 0; }), b.strikes.end());
    for (auto& a : b.aircraft) {
        a.pos = a.pos + a.vel * dt; a.life -= dt;
        // release bombs so they fall on a stretch either side of the target
        float sp = std::hypot(a.vel.x, a.vel.z);
        float fall = std::sqrt(2 * a.pos.y / (9.8f * 2.2f));
        float ax = a.target.x - a.pos.x, az = a.target.z - a.pos.z;
        float ahead = (ax * a.vel.x + az * a.vel.z) / std::max(1.0f, sp);   // distance still to go
        a.dropT -= dt;
        if (a.bombs > 0 && ahead < sp * fall + 30 && a.dropT <= 0) {
            Projectile p; p.owner = a.owner; p.team = a.team; p.pos = p.prev = {a.pos.x, a.pos.y - 2, a.pos.z};
            p.vel = a.vel; p.gravity = 9.8f * 2.2f; p.damage = 75; p.splash = 9; p.life = 10;
            p.kind = ProjKind::Shell; p.src = FireKind::Artillery; p.color[0] = 1; p.color[1] = 0.6f; p.color[2] = 0.2f;
            b.shots.push_back(p); a.bombs--; a.dropT = 0.12f;
        }
    }
    b.aircraft.erase(std::remove_if(b.aircraft.begin(), b.aircraft.end(), [](const Aircraft& a) { return a.life <= 0; }), b.aircraft.end());
}

// ------------------------------------------------------------------ the step
// ------------------------------------------------------------------ support units
static void unitShot(Battle& b, Unit& u, int ui, V3 from, V3 to, float speed, float dmg, float spread, ProjKind pk, FireKind src,
                     float homing, int target, float life, float splash = 0, float fire = 0, float gravity = 0) {
    Projectile p; p.owner = -2 - ui; p.team = u.team; p.pos = p.prev = from; p.splash = splash; p.fire = fire; p.gravity = gravity;
    V3 dir = norm3(to - from);
    dir.x += b.rng.gauss() * spread; dir.y += b.rng.gauss() * spread * 0.5f; dir.z += b.rng.gauss() * spread;
    p.vel = norm3(dir) * speed; p.damage = dmg; p.life = life; p.kind = pk; p.src = src; p.homing = homing; p.target = target;
    if (pk == ProjKind::Missile) { p.color[0] = 0.9f; p.color[1] = 0.9f; p.color[2] = 0.9f; }
    else { p.color[0] = 1; p.color[1] = 0.8f; p.color[2] = 0.4f; }
    b.shots.push_back(p);
}
static void pushOutOfRocks(Battle& b, Unit& u) {
    float R = unitDef(u.kind).radius;
    for (auto& o : b.obstacles) {
        float dx = u.pos.x - o.x, dz = u.pos.z - o.z, d = std::hypot(dx, dz), minD = o.r * 0.9f + R * 0.8f;
        if (d < minD && d > 1e-3f) { u.pos.x = o.x + dx / d * minD; u.pos.z = o.z + dz / d * minD; }
    }
}
// steer a ground unit toward a heading, round the rocks in its way
static float steerAround(Battle& b, const Unit& u, float want) {
    float vx = std::sin(want), vz = std::cos(want), R = unitDef(u.kind).radius;
    for (auto& o : b.obstacles) {
        float ox = o.x - u.pos.x, oz = o.z - u.pos.z, od = std::hypot(ox, oz), reach = o.r + R + 10;
        if (od < reach && od > 0.01f && (ox * vx + oz * vz) > 0) { float k = (1 - od / reach) * 1.5f; vx -= ox / od * k; vz -= oz / od * k; }
    }
    return std::atan2(vx, vz);
}
static void stepUnit(Battle& b, Unit& u, int ui, float dt) {
    const UnitDef& d = unitDef(u.kind);
    if (u.hitFlash > 0) u.hitFlash -= dt;
    if (u.revealT > 0) u.revealT -= dt;
    u.cd -= dt; u.cd2 -= dt;
    // the nearest walker of another team its side can see; with none, head for the player's start
    Mech* tgt = nullptr; float bd = 1e9f;
    for (auto& m : b.mechs) {
        if (!m.alive || m.team == u.team || !(m.seenBy >> u.team & 1)) continue;
        float dd = std::hypot(m.x - u.pos.x, m.z - u.pos.z);
        if (dd < bd) { bd = dd; tgt = &m; }
    }
    float tx = tgt ? tgt->x : b.spawnX[0], tz = tgt ? tgt->z : b.spawnZ[0];
    float toT = std::atan2(tx - u.pos.x, tz - u.pos.z), dist = std::hypot(tx - u.pos.x, tz - u.pos.z);
    V3 tp = tgt ? V3{tgt->x, chassisOf(tgt->design).hullY, tgt->z} : V3{tx, 3, tz};
    switch (u.kind) {
        case UnitKind::Tank: {
            float fwd = (!tgt && dist > 40) || (tgt && dist > 360) ? 1.0f : 0.0f;
            float want = fwd > 0 ? steerAround(b, u, toT) : u.yaw;
            u.yaw = turnToward(u.yaw, want, 0.7f * dt);
            float sp = d.speed * fwd * (std::fabs(wrapPi(want - u.yaw)) < 0.6f ? 1.0f : 0.3f);
            u.vel = {std::sin(u.yaw) * sp, 0, std::cos(u.yaw) * sp};
            u.pos = u.pos + u.vel * dt;
            pushOutOfRocks(b, u);
            u.turret = turnToward(u.turret, toT, 0.9f * dt);
            V3 muzzle = {u.pos.x + std::sin(u.turret) * 4.5f, 2.3f, u.pos.z + std::cos(u.turret) * 4.5f};
            if (tgt && u.cd <= 0 && dist < d.range && std::fabs(wrapPi(u.turret - toT)) < 0.04f && !lineBlocked(b, muzzle, tp)) {
                u.cd = d.cooldown;
                V3 lead = tp + V3{tgt->vx, 0, tgt->vz} * (dist / 900.0f);
                unitShot(b, u, ui, muzzle, lead, 900, d.damage, 0.006f, ProjKind::Bullet, FireKind::Bullet, 0, -1, d.range / 900 * 1.3f);
                static const float mc[3] = {1, 0.8f, 0.4f};
                spawnFx(b, FxKind::Muzzle, muzzle, 1.6f, mc);
            }
            break; }
        case UnitKind::Infantry: {
            const InfantryKit& kit = infantryKit(u.faction);
            float fwd = (!tgt && dist > 40) || (tgt && dist > 230) ? 1.0f : 0.0f;
            float want = fwd > 0 ? steerAround(b, u, toT) : toT;
            u.yaw = turnToward(u.yaw, want, 2.0f * dt);
            float sp = d.speed * kit.speedMul * fwd;
            u.vel = {std::sin(u.yaw) * sp, 0, std::cos(u.yaw) * sp};
            u.pos = u.pos + u.vel * dt;
            pushOutOfRocks(b, u);
            V3 from = u.pos + V3{0, 1.3f, 0};
            if (tgt && u.cd <= 0 && dist < d.range) {   // rifles and machine guns: a scratch on a walker
                u.cd = d.cooldown; u.revealT = 2.5f;
                for (int k = 0; k < 3; k++) unitShot(b, u, ui, from, tp, 600, d.damage, 0.03f, ProjKind::Bullet, FireKind::Bullet, 0, -1, 0.6f);
            }
            if (u.atgm && tgt && u.cd2 <= 0 && dist < kit.range && !lineBlocked(b, from, tp)) {   // the squad's heavy weapon team
                u.cd2 = kit.cooldown; u.revealT = 2.5f;
                V3 muzzle = from + V3{0, 1, 0};
                float tof = dist / kit.speed;
                V3 lead = tp + V3{tgt->vx, 0, tgt->vz} * tof;
                switch (kit.weapon) {
                    case 0:   // a guided missile, climbing a little before it dives in
                        unitShot(b, u, ui, muzzle, tp + V3{0, 6, 0}, kit.speed, kit.damage, 0.02f, ProjKind::Missile, FireKind::Missile, kit.homing, tgt->id, kit.range / kit.speed * 1.6f);
                        break;
                    case 1: {   // an unguided incendiary rocket, lobbed a little
                        float g = GRAV * 0.15f;
                        unitShot(b, u, ui, muzzle, lead + V3{0, 0.5f * g * tof * tof, 0}, kit.speed, kit.damage, 0.012f, ProjKind::Rocket, FireKind::Rocket, 0, -1, tof * 1.5f + 0.5f, kit.splash, kit.fire, g);
                        break; }
                    default:   // a heavy rifle: a fast, flat, kinetic round
                        unitShot(b, u, ui, muzzle, lead, kit.speed, kit.damage, 0.004f, ProjKind::Bullet, FireKind::Bullet, 0, -1, kit.range / kit.speed * 1.2f);
                        break;
                }
                static const float mc[3] = {1, 0.8f, 0.5f};
                spawnFx(b, FxKind::Muzzle, muzzle, kit.weapon == 2 ? 1.0f : 0.7f, mc);
            }
            break; }
        case UnitKind::Heli: {   // stand off and fire ATGM pairs
            float dx = u.pos.x - tx, dz = u.pos.z - tz, dd = std::max(1.0f, std::hypot(dx, dz));
            float a = std::atan2(dx / dd, dz / dd) + u.orbit * 0.35f;
            float R = tgt ? 300.0f : 60.0f;
            V3 want = {tx + std::sin(a) * R, d.alt, tz + std::cos(a) * R};
            V3 dv = want - u.pos; dv.y = 0;
            V3 vel = norm3(dv) * (len3(dv) > 5 ? d.speed : 0.0f);
            float k = std::min(1.0f, dt * 1.5f);
            u.vel = u.vel * (1 - k) + vel * k;
            u.pos = u.pos + u.vel * dt;
            u.pos.y += (d.alt - u.pos.y) * dt;
            u.yaw = turnToward(u.yaw, toT, 1.5f * dt);
            if (tgt && u.cd <= 0 && dist < d.range) {
                u.cd = d.cooldown; u.revealT = 3;   // firing gives it away
                for (int s = -1; s <= 1; s += 2) {
                    V3 from = u.pos + V3{std::cos(u.yaw) * 2.5f * s, -1.2f, -std::sin(u.yaw) * 2.5f * s};
                    unitShot(b, u, ui, from, tp, 170, d.damage, 0.02f, ProjKind::Missile, FireKind::Missile, 2.0f, tgt->id, d.range / 170 * 1.6f);
                }
            }
            break; }
        case UnitKind::Jet: {    // attack runs: line up, fire a missile pair, extend, turn back
            float want = u.yaw;
            float lim = b.cfg.arena * 2.0f;
            if (std::fabs(u.pos.x) > lim || std::fabs(u.pos.z) > lim) want = std::atan2(-u.pos.x, -u.pos.z);
            else if (u.cd < d.cooldown - 5) want = toT;   // (for 5 s after a pass it keeps going)
            u.yaw = turnToward(u.yaw, want, 0.75f * dt);
            u.vel = {std::sin(u.yaw) * d.speed, 0, std::cos(u.yaw) * d.speed};
            u.pos = u.pos + u.vel * dt; u.pos.y = d.alt;
            if (tgt && u.cd <= 0 && dist < d.range && std::fabs(wrapPi(toT - u.yaw)) < 0.2f) {
                u.cd = d.cooldown; u.revealT = 3;
                for (int s = -1; s <= 1; s += 2) {
                    V3 from = u.pos + V3{std::cos(u.yaw) * 3.0f * s, -1.0f, -std::sin(u.yaw) * 3.0f * s};
                    unitShot(b, u, ui, from, tp, 280, d.damage, 0.01f, ProjKind::Missile, FireKind::Missile, 2.5f, tgt->id, 3.5f);
                }
            }
            break; }
    }
    if (!isAir(u.kind)) { u.pos.x = std::clamp(u.pos.x, -b.cfg.arena, b.cfg.arena); u.pos.z = std::clamp(u.pos.z, -b.cfg.arena, b.cfg.arena); }
}

void Battle::step(float dt, const PlayerInput& in) {
    if (winner >= 0) return;
    time += dt;
    fx.clear();
    float diffScale = cfg.difficulty == 0 ? 0.6f : cfg.difficulty == 1 ? 1.0f : 1.6f;
    // sensors first: who sees whom this step
    for (auto& m : mechs) {
        m.seenBy = 0;
        if (!m.alive) continue;
        for (int t = 0; t < 3; t++) if (sees(t, m)) m.seenBy |= 1u << t;
    }
    for (auto& u : units) {
        u.seenBy = 0;
        if (!u.alive) continue;
        for (int t = 0; t < 3; t++) if (seesUnit(t, u)) u.seenBy |= 1u << t;
    }
    for (auto& m : mechs) {
        if (!m.alive) continue;
        if (m.revealT > 0) m.revealT -= dt;
        for (auto& w : m.weapons) if (w.cooldown > 0) w.cooldown -= dt;
        m.heat = std::max(0.0f, m.heat - m.stats.cooling * dt);
        if (m.overheated && m.heat < m.stats.heatCap * 0.55f) m.overheated = false;
        if (m.hitFlash > 0) m.hitFlash -= dt;
        m.orbitalCd = std::max(0.0f, m.orbitalCd - dt); m.airCd = std::max(0.0f, m.airCd - dt);
        m.sinceHit += dt; if (m.shieldFlash > 0) m.shieldFlash -= dt;
        if (m.sinceHit > m.stats.shieldDelay && m.shield < m.shieldMax) m.shield = std::min(m.shieldMax, m.shield + m.stats.shieldRegen * dt);
        float regen = faction(m.design.faction).tech.regen;
        if (regen > 0 && m.armor < m.armorMax) m.armor = std::min(m.armorMax, m.armor + m.armorMax * regen * dt);
        if (m.player && !autopilot) playerThink(*this, m, dt, in); else aiThink(*this, m, dt, diffScale);
    }
    stepSupport(*this, dt);
    // fires: walkers of other teams standing in them burn and heat up (the hottest fire counts; they don't stack)
    for (auto& f : fires) f.t -= dt;
    for (auto& m : mechs) {
        if (!m.alive) continue;
        const Fire* hot = nullptr;
        for (auto& f : fires) {
            if (f.team == m.team || std::hypot(m.x - f.pos.x, m.z - f.pos.z) > f.r + chassisOf(m.design).radius * 0.5f) continue;
            if (!hot || f.strength > hot->strength) hot = &f;
        }
        if (!hot) continue;
        m.heat += m.stats.heatCap * 0.04f * std::min(hot->strength, 1.5f) * dt;   // on top of whatever its guns make
        if (m.heat > m.stats.heatCap) { m.heat = m.stats.heatCap; m.overheated = true; }
        damageMech(*this, m, 3.0f * hot->strength * dt, hot->pos, hot->owner, FireKind::Plasma);
    }
    fires.erase(std::remove_if(fires.begin(), fires.end(), [](const Fire& f) { return f.t <= 0; }), fires.end());
    // support units
    for (int i = 0; i < (int)units.size(); i++) if (units[i].alive) stepUnit(*this, units[i], i, dt);
    // walkers stepping on infantry
    for (auto& m : mechs) {
        if (!m.alive) continue;
        float R = chassisOf(m.design).radius * 0.9f + 2;
        for (auto& u : units)
            if (u.alive && u.kind == UnitKind::Infantry && u.team != m.team && std::hypot(u.pos.x - m.x, u.pos.z - m.z) < R)
                damageUnit(*this, u, CRUSH_DPS * dt, m.id, FireKind::Melee);
    }
    // projectiles
    for (auto& p : shots) {
        if (p.dead) continue;
        p.prev = p.pos;
        bool steer = false; V3 tpos;
        float homing = p.homing;
        if (p.kind == ProjKind::Missile && p.targetUnit >= 0 && p.targetUnit < (int)units.size() && units[p.targetUnit].alive) {
            Unit& u = units[p.targetUnit];
            steer = true; tpos = u.pos + V3{0, isAir(u.kind) ? 0 : unitDef(u.kind).height * 0.5f, 0};
            if (isAir(u.kind)) tpos = tpos + u.vel * std::min(2.0f, len3(tpos - p.pos) / std::max(1.0f, len3(p.vel)));   // lead it
            // aircraft pop flares at a missile closing in; better seekers are fooled less
            if (isAir(u.kind) && !p.decoyChecked && len3(tpos - p.pos) < FLARE_RANGE) {
                p.decoyChecked = true;
                static const float JET[5] = {0.75f, 0.75f, 0.5f, 0.4f, 0.12f}, HELI[5] = {0.35f, 0.35f, 0.25f, 0.15f, 0.05f};
                int t = std::clamp(p.seekerTier, 1, 4);
                if (rng.chance(u.kind == UnitKind::Jet ? JET[t] : HELI[t])) {
                    p.targetUnit = -1; steer = false;
                    static const float fl[3] = {1, 0.95f, 0.8f};
                    for (int k = 0; k < 3; k++) spawnFx(*this, FxKind::Spark, u.pos + V3{rng.range(-4, 4), -2.0f - k, rng.range(-4, 4)}, 1.2f, fl);
                }
            }
        } else if (p.kind == ProjKind::Missile && !p.antiAir && p.target >= 0 && mechs[p.target].alive) {
            const Mech& t = mechs[p.target];
            steer = true; tpos = {t.x, chassisOf(t.design).hullY, t.z};
            if (faction(t.design.faction).trait == Trait::Jamming) homing *= JAM_HOMING;   // electronic warfare
        }
        if (steer) {
            V3 want = norm3(tpos - p.pos);
            V3 v = norm3(p.vel);
            float turn = std::min(1.0f, homing * dt);
            V3 nv = norm3(v * (1.0f - turn) + want * turn);
            float sp = len3(p.vel);
            p.vel = nv * sp;
        }
        p.vel.y -= p.gravity * dt;
        p.pos = p.pos + p.vel * dt;
        p.life -= dt;
        if (p.life <= 0) { if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src, p.fire); p.dead = true; continue; }
        if (p.pos.y <= 0) {
            p.pos.y = 0;
            static const float dust[3] = {0.7f, 0.6f, 0.4f};
            if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src, p.fire);
            else spawnFx(*this, FxKind::Spark, p.pos, 0.5f, dust);
            p.dead = true; continue;
        }
        // obstacles
        bool hit = false;
        for (auto& o : obstacles) {
            float dx = p.pos.x - p.prev.x, dz = p.pos.z - p.prev.z, l2 = dx * dx + dz * dz;
            float t = l2 > 0 ? std::clamp(((o.x - p.prev.x) * dx + (o.z - p.prev.z) * dz) / l2, 0.0f, 1.0f) : 0;
            float px = p.prev.x + dx * t, pz = p.prev.z + dz * t, py = p.prev.y + (p.pos.y - p.prev.y) * t;
            if (std::hypot(px - o.x, pz - o.z) < o.r * 0.9f && py < o.h) {
                p.pos = {px, py, pz};
                if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src, p.fire);
                else { static const float sp[3] = {1, 0.9f, 0.6f}; spawnFx(*this, FxKind::Spark, p.pos, 0.6f, sp); }
                hit = true; break;
            }
        }
        if (hit) { p.dead = true; continue; }
        // aircraft: anything flying straight can hit one (shells lobbed over cover pass under); flak bursts close by
        if (!p.lobbed) {
            for (auto& u : units) {
                if (!u.alive || u.team == p.team || !isAir(u.kind)) continue;
                const UnitDef& ud = unitDef(u.kind);
                V3 d = p.pos - p.prev; float l2 = d.x * d.x + d.y * d.y + d.z * d.z;
                float t = l2 > 1e-6f ? std::clamp(((u.pos.x - p.prev.x) * d.x + (u.pos.y - p.prev.y) * d.y + (u.pos.z - p.prev.z) * d.z) / l2, 0.0f, 1.0f) : 0;
                V3 c = p.prev + d * t;
                bool burst = p.antiAir && p.src == FireKind::Flak;
                float reach = ud.radius + (p.antiAir ? 2.5f : 0) + (burst ? 4.0f : 0);
                if (len3(c - u.pos) < reach) {
                    p.pos = c;
                    static const float sp[3] = {1, 0.8f, 0.4f};
                    if (burst) explode(*this, c, p.splash, p.damage, p.owner, p.team, p.src);
                    else { damageUnit(*this, u, p.damage, p.owner, p.src); spawnFx(*this, p.splash > 0 ? FxKind::Explosion : FxKind::Spark, c, p.splash > 0 ? 2.0f : 0.8f, sp); }
                    hit = true; break;
                }
            }
            if (hit) { p.dead = true; continue; }
        }
        if (p.antiAir) continue;   // anti-air passes walkers and ground units by
        // tanks and infantry (a squad is spread out: only the middle of it stops a round)
        for (auto& u : units) {
            if (!u.alive || u.team == p.team || isAir(u.kind)) continue;
            const UnitDef& ud = unitDef(u.kind);
            float rr = u.kind == UnitKind::Tank ? ud.radius * 0.9f : 2.0f;
            float dx = p.pos.x - p.prev.x, dz = p.pos.z - p.prev.z, l2 = dx * dx + dz * dz;
            float t = l2 > 1e-6f ? std::clamp(((u.pos.x - p.prev.x) * dx + (u.pos.z - p.prev.z) * dz) / l2, 0.0f, 1.0f) : 0;
            float px = p.prev.x + dx * t, pz = p.prev.z + dz * t, py = p.prev.y + (p.pos.y - p.prev.y) * t;
            if (std::hypot(px - u.pos.x, pz - u.pos.z) < rr && py >= 0 && py <= ud.height) {
                p.pos = {px, py, pz};
                static const float sp[3] = {1, 0.8f, 0.4f};
                if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src, p.fire);
                else { damageUnit(*this, u, p.damage, p.owner, p.src); spawnFx(*this, FxKind::Spark, p.pos, 0.8f, sp); if (p.fire > 0) addFire(*this, p.pos, p.fire, p.owner, p.team); }
                hit = true; break;
            }
        }
        if (hit) { p.dead = true; continue; }
        // mechs: cylinder vs swept segment
        for (auto& m : mechs) {
            if (!m.alive || m.team == p.team) continue;
            const Chassis& c = chassisOf(m.design);
            float dx = p.pos.x - p.prev.x, dz = p.pos.z - p.prev.z, l2 = dx * dx + dz * dz;
            float t = l2 > 1e-6f ? std::clamp(((m.x - p.prev.x) * dx + (m.z - p.prev.z) * dz) / l2, 0.0f, 1.0f) : 0;
            float px = p.prev.x + dx * t, pz = p.prev.z + dz * t, py = p.prev.y + (p.pos.y - p.prev.y) * t;
            if (std::hypot(px - m.x, pz - m.z) < c.radius * 0.85f && py >= 0 && py <= c.height) {
                p.pos = {px, py, pz};
                static const float sp[3] = {1, 0.8f, 0.4f};
                if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src, p.fire);
                else {
                    bool sh = m.shield > 0; damageMech(*this, m, p.damage, {p.prev.x, 0, p.prev.z}, p.owner, p.src);
                    spawnFx(*this, sh ? FxKind::ShieldHit : FxKind::Spark, p.pos, 0.8f, sp);
                    if (p.fire > 0) addFire(*this, p.pos, p.fire, p.owner, p.team);
                }
                hit = true; break;
            }
        }
        if (hit) p.dead = true;
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(), [](const Projectile& p) { return p.dead; }), shots.end());
    // the hold objective: time inside the zone counts while no enemy walker is in it
    if (cfg.hold && mechs[0].alive) {
        contested = false;
        for (auto& m : mechs) if (m.alive && m.team != 0 && std::hypot(m.x, m.z) < cfg.holdRadius) contested = true;
        for (auto& u : units) if (u.alive && u.team != 0 && !isAir(u.kind) && std::hypot(u.pos.x, u.pos.z) < cfg.holdRadius) contested = true;
        if (!contested && std::hypot(mechs[0].x, mechs[0].z) < cfg.holdRadius) holdTime += dt;
    }
    // result
    if (!mechs[0].alive) winner = 1;
    else if (liveEnemies() == 0 || (cfg.hold && holdTime >= cfg.holdSeconds)) winner = 0;
}
