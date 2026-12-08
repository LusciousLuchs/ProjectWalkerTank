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

bool solveArc(float v, float g, float d, float dh, float& pitch) {
    if (d < 1) { pitch = 0.8f; return true; }
    float v2 = v * v, disc = v2 * v2 - g * (g * d * d + 2 * dh * v2);
    if (disc < 0) { pitch = 0.78f; return false; }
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

int Battle::liveEnemies() const { int n = 0; for (auto& m : mechs) if (m.alive && m.team == 1) n++; return n; }

static void makeMech(Mech& m, const MechDesign& d, int team, bool player, float x, float z, float yaw) {
    m = Mech();
    m.team = team; m.player = player; m.design = d; m.stats = computeStats(d);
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

void Battle::init(const BattleConfig& c) {
    cfg = c; rng = Rng(c.seed * 7919 + 13);
    mechs.clear(); shots.clear(); strikes.clear(); aircraft.clear(); fx.clear(); log.clear(); obstacles.clear(); time = 0; winner = -1;
    // rocks and ruins
    int n = 14 + rng.irange(0, 6);
    for (int i = 0; i < n; i++) {
        Obstacle o; o.r = rng.range(5, 14); o.h = o.r * rng.range(0.8f, 2.2f);
        o.x = rng.range(-cfg.arena * 0.8f, cfg.arena * 0.8f); o.z = rng.range(-cfg.arena * 0.8f, cfg.arena * 0.8f);
        if (std::hypot(o.x, o.z + cfg.arena * 0.7f) < 50) { i--; continue; }   // keep the player's start clear
        obstacles.push_back(o);
    }
    Mech p; makeMech(p, c.player, 0, true, 0, -cfg.arena * 0.7f, 0);
    p.id = 0; mechs.push_back(p);
    // the opposition: a mix of chassis, heavier on hard
    int count = fieldedCount(c.enemyCount, c.enemyFaction, c.budget);
    cfg.enemyCount = count;
    for (int i = 0; i < count; i++) {
        int diff = std::clamp(c.difficulty, 0, 2);
        // any leg layout; sizes get heavier with the skill setting
        ChassisId ch = (ChassisId)rng.irange(0, CHASSIS_COUNT - 1);
        static const float SIZE_ODDS[3][SIZE_COUNT] = {{0.45f, 0.40f, 0.15f, 0}, {0.25f, 0.40f, 0.27f, 0.08f}, {0.10f, 0.35f, 0.35f, 0.20f}};
        float r = rng.uni(); int sz = 0;
        for (float acc = SIZE_ODDS[diff][0]; sz < SIZE_COUNT - 1 && r > acc; acc += SIZE_ODDS[diff][++sz]) {}
        if (c.enemyLegs >= 0) ch = (ChassisId)c.enemyLegs;
        if (c.enemySize >= 0) sz = c.enemySize;
        MechDesign d = autoDesign((FactionId)c.enemyFaction, ch, (SizeId)sz, rng, diff);
        Mech e; float ang = rng.range(-0.8f, 0.8f);
        makeMech(e, d, 1, false, std::sin(ang) * cfg.arena * 0.6f + (i - count * 0.5f) * 14.0f, cfg.arena * 0.65f + rng.range(-20, 20), PI);
        e.id = (int)mechs.size();
        e.errTimer = rng.range(0, 1);
        mechs.push_back(e);
    }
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
    if (owner >= 0 && owner < (int)b.mechs.size()) b.mechs[owner].damageDealt += dmg;
    m.sinceHit = 0;
    // shields first: lasers burn through them, kinetic rounds glance off
    if (m.shield > 0) {
        float sd = dmg * vsShield(kind);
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
    std::string kn = killer >= 0 && killer < (int)b.mechs.size() ? b.mechs[killer].design.name : "?";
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

static void explode(Battle& b, V3 p, float splash, float dmg, int owner, int team, FireKind kind) {
    static const float fire[3] = {1.0f, 0.65f, 0.25f};
    spawnFx(b, FxKind::Explosion, p, splash * 0.6f + 0.6f, fire);
    if (splash <= 0) return;
    for (auto& o : b.mechs) {
        if (!o.alive || o.team == team) continue;
        float d = std::hypot(o.x - p.x, o.z - p.z) - chassisOf(o.design).radius;
        if (d < splash) damageMech(b, o, dmg * (1.0f - std::max(0.0f, d) / splash * 0.7f), p, owner, kind);
    }
}

// ------------------------------------------------------------------ firing
static void fireWeapon(Battle& b, Mech& m, WeaponState& w, V3 aim) {
    const WeaponDef& d = *w.def;
    const TechProfile& t = faction(m.design.faction).tech;
    V3 mp = b.muzzleWorld(m, w.hardpoint);
    V3 dir = norm3(aim - mp);
    // weapons are fixed to the torso: they can only swing so far off its facing
    float yaw = std::atan2(dir.x, dir.z);
    float off = wrapPi(yaw - m.torsoYaw);
    float lim = 0.22f;
    if (std::fabs(off) > lim) {
        yaw = m.torsoYaw + (off > 0 ? lim : -lim);
        float h = std::sqrt(dir.x * dir.x + dir.z * dir.z);
        dir = {std::sin(yaw) * h, dir.y, std::cos(yaw) * h};
        dir = norm3(dir);
    }
    float horiz = std::hypot(aim.x - mp.x, aim.z - mp.z);
    for (int i = 0; i < d.count; i++) {
        float spreadDeg = d.spread / std::max(0.3f, t.accuracy * m.stats.stability);   // fire control x a steady frame
        // heavier mechs are steadier gun platforms; a charging light mech is not
        float sy = b.rng.gauss() * spreadDeg * PI / 180.0f * 0.5f, sp = b.rng.gauss() * spreadDeg * PI / 180.0f * 0.5f;
        Projectile p; p.owner = m.id; p.team = m.team; p.pos = p.prev = mp; p.damage = d.damage * damageMul(t, d.kind); p.src = d.kind;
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
                float bd = 1e9f;
                for (auto& o : b.mechs) if (o.alive && o.team != m.team) {
                    float dd2 = std::hypot(o.x - aim.x, o.z - aim.z);
                    if (dd2 < bd && dd2 < 45) { bd = dd2; p.target = o.id; }
                }
                break; }
            case FireKind::Artillery: {
                p.kind = ProjKind::Shell; p.gravity = GRAV;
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
static Mech* nearestFoe(Battle& b, Mech& m) {
    Mech* best = nullptr; float bd = 1e9f;
    for (auto& o : b.mechs) {
        if (!o.alive || o.team == m.team) continue;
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

static void aiThink(Battle& b, Mech& m, float dt, float diffScale) {
    Mech* foe = nearestFoe(b, m);
    if (!foe) { driveMech(b, m, dt, 0, 0, m.torsoYaw); return; }
    const Chassis& fc = chassisOf(foe->design);
    float dx = foe->x - m.x, dz = foe->z - m.z, dist = std::hypot(dx, dz);
    float toFoe = std::atan2(dx, dz);
    m.strafeTimer -= dt;
    if (m.strafeTimer <= 0) { m.strafeDir = b.rng.chance(0.5f) ? 1.0f : -1.0f; m.strafeTimer = b.rng.range(1.5f, 4.0f); }
    float fwd = 0, side = 0;
    float rel = wrapPi(toFoe - m.torsoYaw);
    if (dist > m.wantRange * 1.15f) fwd = 1;
    else if (dist < m.wantRange * 0.6f) fwd = -0.7f;
    else fwd = 0.1f;
    side = m.strafeDir * (dist < m.wantRange * 1.5f ? 0.7f : 0.2f);
    // steer round obstacles in the way
    float avoidX = 0, avoidZ = 0;
    float Rm = chassisOf(m.design).radius;
    for (auto& o : b.obstacles) {
        float ox = o.x - m.x, oz = o.z - m.z, od = std::hypot(ox, oz);
        if (od < o.r + Rm + 14 && od > 0.01f) { avoidX -= ox / od * (1.0f - od / (o.r + Rm + 14)); avoidZ -= oz / od * (1.0f - od / (o.r + Rm + 14)); }
    }
    float sy = std::sin(m.torsoYaw), cy = std::cos(m.torsoYaw);
    fwd += (avoidX * sy + avoidZ * cy) * 2.0f;
    side += (avoidX * cy - avoidZ * sy) * 2.0f;
    fwd = std::clamp(fwd, -1.0f, 1.0f); side = std::clamp(side, -1.0f, 1.0f);
    driveMech(b, m, dt, fwd, side, toFoe);
    // aim: lead the target, with a wandering error that fire control (and difficulty) shrinks
    m.errTimer -= dt;
    if (m.errTimer <= 0) {
        float acc = std::max(0.3f, faction(m.design.faction).tech.accuracy) * diffScale;
        m.aimErrYaw = b.rng.gauss() * 0.05f / acc; m.aimErrPitch = b.rng.gauss() * 0.02f / acc;
        m.errTimer = b.rng.range(0.4f, 1.0f);
    }
    // fire what is in range, in arc, with a clear line
    V3 tp = {foe->x + foe->vx * 0.35f, fc.hullY, foe->z + foe->vz * 0.35f};
    V3 aim = {tp.x + std::cos(toFoe) * m.aimErrYaw * dist, tp.y, tp.z - std::sin(toFoe) * m.aimErrYaw * dist};
    // support calls: aim where the target will be when it lands
    if (dist > 80 && dist < 600 && b.rng.chance(dt * 0.5f * diffScale)) {
        V3 lead = {foe->x + foe->vx * ORBITAL_DELAY * 0.6f, 0, foe->z + foe->vz * ORBITAL_DELAY * 0.6f};
        if (!b.callOrbital(m, lead)) b.callAir(m, {foe->x, 0, foe->z});
    }
    for (auto& w : m.weapons) {
        if (w.destroyed || w.cooldown > 0 || m.overheated || w.ammo == 0) continue;
        V3 mp = b.muzzleWorld(m, w.hardpoint);
        float range = w.def->range * faction(m.design.faction).tech.range;
        float horiz = std::hypot(aim.x - mp.x, aim.z - mp.z);
        if (horiz > range * 0.95f) continue;
        if (std::fabs(rel) > 0.28f) continue;
        if (w.def->kind != FireKind::Artillery && lineBlocked(b, mp, aim)) continue;
        // artillery only fires at a target that is not closing fast
        if (w.def->kind == FireKind::Artillery && horiz < 60) continue;
        fireWeapon(b, m, w, aim);
    }
}

static void playerThink(Battle& b, Mech& m, float dt, const PlayerInput& in) {
    driveMech(b, m, dt, in.move, in.strafe, in.aimYaw);
    if (in.hasAim && in.orbital) b.callOrbital(m, {in.aimPoint.x, 0, in.aimPoint.z});
    if (in.hasAim && in.airStrike) b.callAir(m, {in.aimPoint.x, 0, in.aimPoint.z});
    for (auto& w : m.weapons) {
        bool want = w.group == 2 ? in.fire2 : in.fire1;
        if (!want || w.destroyed || w.cooldown > 0 || m.overheated || w.ammo == 0) continue;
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
void Battle::step(float dt, const PlayerInput& in) {
    if (winner >= 0) return;
    time += dt;
    fx.clear();
    float diffScale = cfg.difficulty == 0 ? 0.6f : cfg.difficulty == 1 ? 1.0f : 1.6f;
    for (auto& m : mechs) {
        if (!m.alive) continue;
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
    // projectiles
    for (auto& p : shots) {
        if (p.dead) continue;
        p.prev = p.pos;
        if (p.kind == ProjKind::Missile && p.target >= 0 && mechs[p.target].alive) {
            const Mech& t = mechs[p.target];
            V3 want = norm3(V3{t.x, chassisOf(t.design).hullY, t.z} - p.pos);
            V3 v = norm3(p.vel);
            float turn = std::min(1.0f, p.homing * dt);
            V3 nv = norm3(v * (1.0f - turn) + want * turn);
            float sp = len3(p.vel);
            p.vel = nv * sp;
        }
        p.vel.y -= p.gravity * dt;
        p.pos = p.pos + p.vel * dt;
        p.life -= dt;
        if (p.life <= 0) { if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src); p.dead = true; continue; }
        if (p.pos.y <= 0) {
            p.pos.y = 0;
            static const float dust[3] = {0.7f, 0.6f, 0.4f};
            if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src);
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
                if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src);
                else { static const float sp[3] = {1, 0.9f, 0.6f}; spawnFx(*this, FxKind::Spark, p.pos, 0.6f, sp); }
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
                if (p.splash > 0) explode(*this, p.pos, p.splash, p.damage, p.owner, p.team, p.src);
                else { bool sh = m.shield > 0; damageMech(*this, m, p.damage, {p.prev.x, 0, p.prev.z}, p.owner, p.src); spawnFx(*this, sh ? FxKind::ShieldHit : FxKind::Spark, p.pos, 0.8f, sp); }
                hit = true; break;
            }
        }
        if (hit) p.dead = true;
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(), [](const Projectile& p) { return p.dead; }), shots.end());
    // result
    if (!mechs[0].alive) winner = 1;
    else if (liveEnemies() == 0) winner = 0;
}
