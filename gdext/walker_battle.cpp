#include "walker_battle.hpp"
#include <algorithm>
#include <cmath>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include "convert.hpp"
#include "unitgfx.hpp"
#include "factions.hpp"
#include "campaign.hpp"

using namespace godot;

namespace walker {
static String S(const std::string& s) { return String::utf8(s.c_str()); }
static Vector3 GV(V3 v) { return Vector3(v.x, v.y, v.z); }
static float hash1(float x) { float h = std::sin(x * 127.1f) * 43758.5453f; return h - std::floor(h); }

void WalkerBattle::_bind_methods() {
    ClassDB::bind_method(D_METHOD("start", "config"), &WalkerBattle::start);
    ClassDB::bind_method(D_METHOD("set_controls", "move", "strafe", "fire1", "fire2", "orbital", "air"), &WalkerBattle::set_controls);
    ClassDB::bind_method(D_METHOD("turn_camera", "dyaw", "dpitch"), &WalkerBattle::turn_camera);
    ClassDB::bind_method(D_METHOD("set_paused", "paused"), &WalkerBattle::set_paused);
    ClassDB::bind_method(D_METHOD("get_paused"), &WalkerBattle::get_paused);
    ClassDB::bind_method(D_METHOD("set_fov", "fov"), &WalkerBattle::set_fov);
    ClassDB::bind_method(D_METHOD("get_fov"), &WalkerBattle::get_fov);
    ClassDB::bind_method(D_METHOD("get_cam_yaw"), &WalkerBattle::get_cam_yaw);
    ClassDB::bind_method(D_METHOD("look"), &WalkerBattle::look);
    ClassDB::bind_method(D_METHOD("hud"), &WalkerBattle::hud);
    ClassDB::bind_method(D_METHOD("winner"), &WalkerBattle::winner);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "paused"), "set_paused", "get_paused");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fov"), "set_fov", "get_fov");
}

WalkerBattle::WalkerBattle() {
    worldMesh.instantiate(); liveMesh.instantiate(); glowMesh.instantiate(); spriteMesh.instantiate();
}

static Ref<Material> loadMat(const char* shader) {
    Ref<Resource> r = ResourceLoader::get_singleton()->load(String("res://shaders/") + shader);
    Ref<ShaderMaterial> m; m.instantiate();
    m->set_shader(r);
    return m;
}

void WalkerBattle::_ready() {
    matSolid = loadMat("walker.gdshader"); matSee = loadMat("walker_see.gdshader"); matAdd = loadMat("walker_add.gdshader");
    matSmoke = loadMat("smoke.gdshader"); matSpark = loadMat("spark.gdshader"); matDecal = loadMat("decal.gdshader");
    auto node = [&](Ref<ArrayMesh>& m, bool shadow) {
        MeshInstance3D* n = memnew(MeshInstance3D);
        n->set_mesh(m);
        n->set_cast_shadows_setting(shadow ? GeometryInstance3D::SHADOW_CASTING_SETTING_ON : GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        n->set_extra_cull_margin(16384);   // (rebuilt every frame: never cull it on stale bounds)
        add_child(n);
        return n;
    };
    worldNode = node(worldMesh, true); liveNode = node(liveMesh, true); glowNode = node(glowMesh, false); spriteNode = node(spriteMesh, false);
    cam = memnew(Camera3D);
    cam->set_near(0.3f); cam->set_far(4000);
    add_child(cam);
    cam->make_current();
    for (int i = 0; i < 8; i++) {
        OmniLight3D* l = memnew(OmniLight3D);
        l->set_visible(false); l->set_shadow(false);
        add_child(l);
        lights.push_back(l);
    }
}

void WalkerBattle::start(const Dictionary& d) {
    BattleConfig c;
    MechDesign pd;
    if (d.has("design") && designFromJson(String(d["design"]).utf8().get_data(), pd)) c.player = pd;
    else c.player = starterDesign(0);
    c.enemyFaction = (int)d.get("enemy_faction", 1);
    c.enemyCount = (int)d.get("enemy_count", 3);
    c.enemyFaction2 = (int)d.get("enemy_faction2", -1);
    c.enemyCount2 = c.enemyFaction2 >= 0 ? (int)d.get("enemy_count2", 2) : 0;
    c.tanks = (int)d.get("tanks", 0); c.infantry = (int)d.get("infantry", 0);
    c.helis = (int)d.get("helis", 0); c.jets = (int)d.get("jets", 0);
    c.hold = (bool)d.get("hold", false);
    c.difficulty = (int)d.get("difficulty", 1);
    c.seed = (int)d.get("seed", 1);
    c.enemyLegs = (int)d.get("enemy_legs", -1); c.enemySize = (int)d.get("enemy_size", -1);
    c.budget = (bool)d.get("budget", true);
    if (d.has("enemy_tier")) {   // a campaign operation: the enemy's technology keeps pace with the player's
        int t = (int)d["enemy_tier"];
        c.enemyUnlocks = unlocksUpTo((FactionId)c.enemyFaction, t);
        if (c.enemyFaction2 >= 0) c.enemyUnlocks2 = unlocksUpTo((FactionId)c.enemyFaction2, t);
    }
    c.holdSeconds = (float)d.get("hold_seconds", c.holdSeconds); c.holdRadius = (float)d.get("hold_radius", c.holdRadius);
    battle = Battle();
    battle.init(c);
    battle.autopilot = (bool)d.get("autopilot", false);
    vis.assign(battle.mechs.size(), MechVis());
    parts.clear(); wrecks.clear(); decals.clear(); beams.clear(); feed.clear(); feedAge.clear();
    shake = 0; rest = 0; time = 0; camYaw = battle.player() ? battle.player()->torsoYaw : 0; camPitch = 0.3f; paused = false;
    fxRng = Rng((uint64_t)c.seed * 977 + 3);
    started = true;
    buildWorld();
}

void WalkerBattle::set_controls(float move, float strafe, bool f1, bool f2, bool orbital, bool air) {
    input.move = move; input.strafe = strafe; input.fire1 = f1; input.fire2 = f2;
    input.orbital = input.orbital || orbital; input.airStrike = input.airStrike || air;
}
void WalkerBattle::turn_camera(float dy, float dp) { camYaw += dy; camPitch = std::clamp(camPitch + dp, -0.12f, 1.1f); }

// ---------------------------------------------------------------- the world that doesn't move
static void boulder(float x, float z, float r, float h, float seed, Col c) {
    const int RG = 7, SG = 12;
    auto at = [&](int i, int j) {
        float p = 3.14159265f * i / RG, t = 6.2831853f * j / SG;
        float k = 1 + 0.22f * std::sin(t * 3 + seed) * std::sin(p * 2 + seed * 1.7f) + 0.12f * std::sin(t * 5 + seed * 3) * std::cos(p * 3);
        float y = std::cos(p) * h * k; if (y < -0.2f * h) y = -0.2f * h;
        return V3{x + std::sin(t) * std::sin(p) * r * k, y + 0.15f * h, z + std::cos(t) * std::sin(p) * r * k * 0.9f};
    };
    V3 grid[RG + 1][SG];
    for (int i = 0; i <= RG; i++) for (int j = 0; j < SG; j++) grid[i][j] = at(i, j);
    auto nrm = [&](int i, int j) {
        V3 a = grid[std::min(i + 1, RG)][j] - grid[std::max(i - 1, 0)][j], b = grid[i][(j + 1) % SG] - grid[i][(j + SG - 1) % SG];
        V3 n = norm3(cross3(a, b));
        V3 out = grid[i][j] - V3{x, 0.3f * h, z};
        return dot3(n, out) < 0 ? n * -1.0f : n;
    };
    std::vector<V3> P, N;
    for (int i = 0; i < RG; i++) for (int j = 0; j < SG; j++) {
        int j2 = (j + 1) % SG;
        V3 q[4] = {grid[i][j], grid[i + 1][j], grid[i + 1][j2], grid[i][j2]};
        V3 n[4] = {nrm(i, j), nrm(i + 1, j), nrm(i + 1, j2), nrm(i, j2)};
        int T[6] = {0, 1, 2, 0, 2, 3};
        for (int k : T) { P.push_back(q[k]); N.push_back(n[k]); }
    }
    g3::push(); g3::setSpecial(2); g3::trisN(P, N, c); g3::pop();
}
static void mountains(float seed, Col rock) {
    const int A = 160, R = 7;
    auto height = [&](float a, int j) {
        float n = 0;
        for (int o = 1; o <= 4; o++) n += std::sin(a * (3 * o + 1) + seed * o + std::sin(a * 2 * o + seed)) / o;
        float ridge = 1 - std::fabs(std::sin(a * 5 + seed * 0.3f + 0.6f * std::sin(a * 11 + seed)));
        float base = 90 + 70 * n + 160 * ridge * ridge;
        float t = (float)j / R;
        return std::max(0.0f, base * std::sin(t * 3.14159265f) * (0.7f + 0.3f * std::sin(a * 23 + j)) - 6);
    };
    std::vector<V3> grid((A + 1) * (R + 1));
    for (int i = 0; i <= A; i++) for (int j = 0; j <= R; j++) {
        float a = 6.2831853f * i / A, rr = 820 + j * 120 + 60 * std::sin(a * 3 + seed);
        grid[i * (R + 1) + j] = {std::sin(a) * rr, height(a, j), std::cos(a) * rr};
    }
    auto G = [&](int i, int j) { return grid[((i + A) % A) * (R + 1) + std::clamp(j, 0, R)]; };
    auto nrm = [&](int i, int j) {
        V3 n = norm3(cross3(G(i + 1, j) - G(i - 1, j), G(i, j + 1) - G(i, j - 1)));
        return n.y < 0 ? n * -1.0f : n;
    };
    std::vector<V3> P, N;
    for (int i = 0; i < A; i++) for (int j = 0; j < R; j++) {
        V3 q[4] = {G(i, j), G(i + 1, j), G(i + 1, j + 1), G(i, j + 1)};
        V3 n[4] = {nrm(i, j), nrm(i + 1, j), nrm(i + 1, j + 1), nrm(i, j + 1)};
        int T[6] = {0, 1, 2, 0, 2, 3};
        for (int k : T) { P.push_back(q[k]); N.push_back(n[k]); }
    }
    g3::reset(); g3::setSpecial(2); g3::trisN(P, N, rock); g3::reset();
}
static bool desertOf(const Battle& b) { return b.cfg.enemyFaction == 1 || b.cfg.enemyFaction == 3; }

void WalkerBattle::buildWorld() {
    bool desert = desertOf(battle);
    g3::reset(); g3::sink().clear();
    Col ga = desert ? Col{0.76f, 0.64f, 0.45f} : Col{0.36f, 0.44f, 0.24f};
    g3::setSpecial(1); g3::setMaterial(0, 0.95f);
    g3::flat(0, 0, 1500, 50, 0, ga);
    g3::reset();
    mountains((float)battle.cfg.seed, desert ? Col{0.70f, 0.58f, 0.44f} : Col{0.50f, 0.52f, 0.50f});
    Col rockC = desert ? Col{0.62f, 0.50f, 0.38f} : Col{0.48f, 0.47f, 0.44f};
    int oi = 0;
    for (auto& o : battle.obstacles) {
        float s = hash1(o.x * 0.13f + o.z * 0.07f + oi);
        boulder(o.x, o.z, o.r, o.h * 0.6f, s * 20, mulc(rockC, 0.85f + 0.3f * s));
        if (o.h > o.r * 1.2f) boulder(o.x + o.r * 0.3f, o.z - o.r * 0.2f, o.r * 0.6f, o.h * 0.95f, s * 31, mulc(rockC, 0.8f + 0.25f * s));
        oi++;
    }
    float arena = battle.cfg.arena;
    for (int i = -12; i <= 12; i++) for (int s = 0; s < 4; s++) {   // arena edge posts with a lamp
        float u = i * arena / 12.0f; g3::reset();
        float x = s <= 1 ? u : s == 2 ? -arena : arena, z = s == 0 ? -arena : s == 1 ? arena : u;
        g3::translate(x, 2.5f, z); g3::setMaterial(0.6f, 0.4f); g3::bevelBox(0.5f, 5, 0.5f, 0.08f, {0.25f, 0.26f, 0.28f});
        g3::translate(0, 2.6f, 0); g3::setEmissive(true, 2.0f); g3::box(0.35f, 0.25f, 0.35f, {1.0f, 0.6f, 0.15f}); g3::setEmissive(false);
    }
    g3::reset();
    sinkToMesh(worldMesh.ptr(), {0, 0, 0}, matSolid);
}

// ---------------------------------------------------------------- effects (as the raylib game: app/game.cpp spawnFx)
void WalkerBattle::emit(V3 p, V3 v, float life, float size, float grow, Col c, bool glow, float drag) {
    if (parts.size() > 2500) return;
    Particle q; q.pos = p; q.vel = v; q.life = q.maxLife = life; q.size = size; q.grow = grow; q.c = c; q.glow = glow; q.drag = drag;
    parts.push_back(q);
}

void WalkerBattle::spawnFx(float dt) {
    for (auto& f : battle.fx) {
        Col col = colOf(f.color);
        switch (f.kind) {
            case FxKind::Muzzle: emit(f.pos, {0, 0, 0}, 0.09f, f.size, -f.size * 6, mixc(col, {1, 1, 0.9f}, 0.5f), true); break;
            case FxKind::Spark:
                for (int i = 0; i < 4; i++) emit(f.pos, {frand(-6, 6), frand(2, 9), frand(-6, 6)}, frand(0.15f, 0.4f), 0.18f, -0.3f, {1, 0.8f, 0.4f}, true);
                break;
            case FxKind::Explosion:
                emit(f.pos, {0, 0, 0}, 0.45f, f.size * 0.7f, f.size * 2.2f, {1.0f, 0.65f, 0.2f}, true);
                emit(f.pos, {0, 0, 0}, 0.2f, f.size * 0.4f, f.size * 3.0f, {1.0f, 0.95f, 0.7f}, true);
                for (int i = 0; i < 5; i++) emit(f.pos, {frand(-1, 1) * f.size * 2, frand(0.5f, 2.5f) * f.size, frand(-1, 1) * f.size * 2}, frand(0.6f, 1.4f), f.size * 0.3f, f.size * 0.35f, {0.22f, 0.21f, 0.2f}, false, 1.5f);
                if (f.size > 3) shake = std::max(shake, std::min(1.0f, f.size / 20.0f));
                if (f.pos.y < f.size * 0.8f + 1 && f.size > 1.2f && decals.size() < 600) decals.push_back({f.pos.x, f.pos.z, f.size * 0.9f, frand(0, 6.28f), 60, 60, 0});
                break;
            case FxKind::Wreck: wrecks.push_back({f.pos.x, f.pos.z, f.size, 0}); break;
            case FxKind::ShieldHit:
                for (int i = 0; i < 3; i++) emit(f.pos, {frand(-4, 4), frand(-2, 4), frand(-4, 4)}, frand(0.1f, 0.25f), 0.25f, -0.5f, {0.4f, 0.8f, 1.0f}, true);
                break;
            case FxKind::Melee:
                emit(f.pos, {0, 0, 0}, 0.15f, f.size * 0.6f, f.size * 3, {1, 0.85f, 0.6f}, true);
                for (int i = 0; i < 10; i++) emit(f.pos, {frand(-9, 9), frand(2, 10), frand(-9, 9)}, frand(0.2f, 0.5f), 0.22f, -0.3f, {1, 0.75f, 0.35f}, true);
                shake = std::max(shake, 0.25f);
                break;
            case FxKind::Smoke: break;
            case FxKind::Orbital:
                beams.push_back({f.pos.x, f.pos.z, f.size, 0.7f});
                emit({f.pos.x, 2, f.pos.z}, {0, 0, 0}, 0.6f, f.size * 0.6f, f.size * 1.5f, {0.7f, 0.9f, 1.0f}, true);
                shake = 1;
                break;
        }
    }
    for (auto& p : battle.shots) {
        if (p.kind == ProjKind::Rocket || p.kind == ProjKind::Missile) { if (fxRng.irange(0, 2) == 0) emit(p.pos, {0, 0, 0}, 0.6f, 0.14f, 0.45f, {0.8f, 0.8f, 0.8f}, false, 0.5f); }
        else if (p.kind == ProjKind::Shell) emit(p.pos, {0, 0, 0}, 0.6f, 0.2f, 0.4f, {0.7f, 0.7f, 0.7f}, false);
        else if (p.kind == ProjKind::Plasma && fxRng.irange(0, 1) == 0) emit(p.pos, {0, 0, 0}, 0.25f, 0.5f, -1.5f, colOf(p.color), true);
    }
    for (auto& f : battle.fires) {
        float k = std::min(1.0f, f.t / 2) * f.strength;
        if (frand(0, 1) < dt * 16 * k) emit({f.pos.x + frand(-1, 1) * f.r * 0.8f, 0.4f, f.pos.z + frand(-1, 1) * f.r * 0.8f}, {frand(-0.5f, 0.5f), frand(2, 5), frand(-0.5f, 0.5f)}, frand(0.3f, 0.7f), frand(0.5f, 1.1f), -0.6f, {1, frand(0.35f, 0.6f), 0.1f}, true);
        if (frand(0, 1) < dt * 2.5f * k) emit({f.pos.x + frand(-1, 1) * f.r * 0.5f, 2, f.pos.z + frand(-1, 1) * f.r * 0.5f}, {frand(-0.4f, 0.4f), frand(3, 5), frand(-0.4f, 0.4f)}, frand(1.5f, 2.5f), 0.7f, 0.8f, {0.16f, 0.15f, 0.14f}, false, 0.3f);
    }
    for (auto& w : wrecks) {
        w.t += dt;
        if (w.t > 0.12f) { w.t = 0; emit({w.x + frand(-1, 1) * w.r * 0.4f, 1.0f, w.z + frand(-1, 1) * w.r * 0.4f}, {frand(-0.5f, 0.5f), frand(3, 6), frand(-0.5f, 0.5f)}, frand(1.5f, 3), w.r * 0.25f, w.r * 0.35f, {0.14f, 0.14f, 0.14f}, false, 0.2f); }
    }
    for (auto& s : battle.log) { feed.push_back(s); feedAge.push_back(0); }
    battle.log.clear();
    for (auto& b : beams) b.t -= dt;
    beams.erase(std::remove_if(beams.begin(), beams.end(), [](const Beam& b) { return b.t <= 0; }), beams.end());
    for (auto& q : parts) {
        q.life -= dt; q.pos = q.pos + q.vel * dt; q.size = std::max(0.0f, q.size + q.grow * dt);
        if (q.drag > 0) q.vel = q.vel * std::max(0.0f, 1.0f - q.drag * dt);
        if (!q.glow) q.vel.y += 1.2f * dt;
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& q) { return q.life <= 0; }), parts.end());
    for (auto& a : feedAge) a += dt;
    while (!feed.empty() && (feedAge[0] > 7 || feed.size() > 6)) { feed.erase(feed.begin()); feedAge.erase(feedAge.begin()); }
}

// ---------------------------------------------------------------- a frame
V3 WalkerBattle::aimFromCamera(bool& hitEnemy) {
    Transform3D t = cam->get_global_transform();
    Vector3 go = t.origin, gd = -t.basis.get_column(2);
    V3 o{go.x, go.y, go.z}, d{gd.x, gd.y, gd.z};
    float best = 1e9f; hitEnemy = false; V3 snap{};
    auto sphere = [&](V3 ctr, float rad, float& tOut) {
        V3 oc = o - ctr; float b = dot3(oc, d), cc = dot3(oc, oc) - rad * rad, disc = b * b - cc;
        if (disc < 0) return false;
        tOut = -b - std::sqrt(disc); return tOut > 0;
    };
    for (auto& m : battle.mechs) {
        if (!m.alive || m.team == 0) continue;
        const Chassis& c = chassisOf(m.design); float tt;
        if (sphere({m.x, c.height * 0.5f, m.z}, std::max(c.radius, c.height * 0.45f), tt) && tt < best) { best = tt; hitEnemy = true; snap = {m.x, c.hullY, m.z}; }
    }
    for (auto& u : battle.units) {
        if (!u.alive || u.team == 0) continue;
        const UnitDef& ud = unitDef(u.kind); float tt;
        V3 ctr = u.pos + V3{0, isAir(u.kind) ? 0 : ud.height * 0.5f, 0};
        if (sphere(ctr, ud.radius * 1.3f, tt) && tt < best) { best = tt; hitEnemy = true; snap = ctr; }
    }
    if (hitEnemy) return snap;
    float tt = d.y < -0.01f ? std::min(900.0f, -o.y / d.y) : 600.0f;
    return o + d * tt;
}

void WalkerBattle::placeCamera() {
    Mech* pl = battle.player();
    if (!pl) return;
    const Chassis& pc = chassisOf(pl->design);
    float dist = pc.height * 1.9f + 12;
    float sy = std::sin(camYaw), cy = std::cos(camYaw), sp = std::sin(camPitch), cp = std::cos(camPitch);
    V3 dir = {sy * cp, -sp, cy * cp}, right = {-cy, 0, sy};
    V3 look = {pl->x + right.x * 4.0f, pc.height * 0.7f, pl->z + right.z * 4.0f};
    float sh = shake * 1.2f;
    V3 tgt = {look.x + frand(-sh, sh), look.y + frand(-sh, sh), look.z + frand(-sh, sh)};
    V3 pos = {look.x - dir.x * dist, std::max(2.0f, look.y - dir.y * dist), look.z - dir.z * dist};
    for (int it = 0; it < 24; it++) {   // keep the camera out of the rocks
        bool inside = false;
        for (auto& o : battle.obstacles) {
            float dx = pos.x - o.x, dz = pos.z - o.z, rr = o.r * 1.45f + 1.0f;
            if (dx * dx + dz * dz < rr * rr && pos.y < o.h * 1.1f + 1.5f) { inside = true; break; }
        }
        if (!inside) break;
        pos.x += (look.x - pos.x) * 0.12f; pos.z += (look.z - pos.z) * 0.12f; pos.y += (look.y + 2 - pos.y) * 0.12f;
    }
    cam->set_fov(fov);
    cam->look_at_from_position(GV(pos), GV(tgt), Vector3(0, 1, 0));
}

static MechPose poseOf(const Mech& m, float t) {
    MechPose p; p.x = m.x; p.z = m.z; p.legYaw = m.legYaw; p.torsoYaw = m.torsoYaw; p.vx = m.vx; p.vz = m.vz; p.speed = m.speedNow;
    p.walkDist = m.walkDist; p.time = t; p.flash = m.hitFlash; p.wreck = !m.alive;
    p.heat01 = m.heat / std::max(1.0f, m.stats.heatCap);
    return p;
}

static void drawShots(const Battle& b) {
    for (auto& p : b.shots) {
        float sp = len3(p.vel);
        V3 dir = norm3(p.vel);
        g3::reset(); g3::setEmissive(true, 1.5f);
        Col c = colOf(p.color);
        switch (p.kind) {
            case ProjKind::Bullet: g3::limb(p.pos - dir * std::min(8.0f, sp * 0.018f), p.pos, 0.16f, 0.16f, {1.0f, 0.85f, 0.45f}); break;
            case ProjKind::Beam: g3::limb(p.pos - dir * 40, p.pos, 0.28f, 0.28f, c); g3::limb(p.pos - dir * 40, p.pos, 0.12f, 0.12f, {1, 1, 1}); break;
            case ProjKind::Rail: g3::limb(p.pos - dir * 70, p.pos, 0.5f, 0.5f, c); g3::limb(p.pos - dir * 70, p.pos, 0.2f, 0.2f, {1, 1, 1}); break;
            case ProjKind::Rocket: case ProjKind::Missile:
                g3::limb(p.pos - dir * 1.8f, p.pos, 0.28f, 0.28f, {1.0f, 0.75f, 0.35f});
                g3::setEmissive(false); g3::setMaterial(0.2f, 0.5f); g3::rod(p.pos - dir * 1.0f, p.pos + dir * 0.6f, 0.16f, 0.12f, 8, {0.8f, 0.8f, 0.78f}); break;
            case ProjKind::Plasma: g3::translate(p.pos.x, p.pos.y, p.pos.z); g3::ellipsoid(0.9f, 0.9f, 1.4f, 4, 8, c); g3::ellipsoid(0.45f, 0.45f, 0.7f, 3, 6, {1, 1, 0.9f}); break;
            case ProjKind::Shell: g3::setEmissive(false); g3::setMaterial(0.6f, 0.4f); g3::translate(p.pos.x, p.pos.y, p.pos.z); g3::ellipsoid(0.5f, 0.5f, 0.7f, 3, 6, {0.3f, 0.3f, 0.32f}); break;
        }
    }
    g3::reset();
}

void WalkerBattle::drawLive() {
    // solid: walkers, support units, bombers, shots, the hold zone; see-through: fires on the ground, strike warnings
    g3::reset(); g3::sink().clear();
    for (size_t i = 0; i < battle.mechs.size(); i++) {
        Mech& m = battle.mechs[i];
        MechPose p = poseOf(m, time);
        std::vector<bool> dead(chassisOf(m.design).hardpoints.size(), false);
        for (auto& w : m.weapons) if (w.destroyed && w.hardpoint < (int)dead.size()) dead[w.hardpoint] = true;
        p.hpDestroyed = &dead;
        g3::reset();
        drawMech(m.design, vis[i], p);
    }
    for (auto& a : battle.aircraft) drawBomber(a);
    for (auto& u : battle.units) if (u.alive) drawUnit(u, time);
    drawShots(battle);
    for (auto& f : battle.fires) {
        g3::reset(); g3::translate(f.pos.x, 0.06f, f.pos.z); g3::setAlpha(0.6f); g3::setEmissive(true, 0.8f);
        float k = 0.6f + 0.4f * std::sin(time * 9 + f.pos.x);
        g3::frustum(f.r, f.r, 0.02f, 16, {0.55f * k, 0.18f * k, 0.03f});
        g3::setAlpha(1); g3::setEmissive(false);
    }
    if (battle.cfg.hold) {
        float r = battle.cfg.holdRadius;
        Col zc = battle.contested ? Col{1, 0.3f, 0.2f} : Col{0.95f, 0.75f, 0.2f};
        g3::reset(); g3::setEmissive(true, 1.2f);
        for (int i = 0; i < 40; i++) {
            float a = i * 6.2831853f / 40;
            g3::push(); g3::translate(std::sin(a) * r, 0.2f, std::cos(a) * r); g3::rotY(a); g3::box(3.5f, 0.3f, 0.6f, zc); g3::pop();
        }
        g3::setEmissive(false);
        g3::push(); g3::translate(0, 6, 0); g3::setMaterial(0.6f, 0.4f); g3::rod({0, 0, 0}, {0, 12, 0}, 0.2f, 0.15f, 8, {0.7f, 0.7f, 0.72f}); g3::pop();
        g3::push(); g3::translate(1.3f, 11, 0); g3::setMaterial(0, 0.8f); g3::box(2.6f, 1.6f, 0.1f, zc); g3::pop();
    }
    for (auto& st : battle.strikes) {
        float k = 0.5f + 0.5f * std::sin(time * 18);
        g3::reset(); g3::translate(st.target.x, 0.15f, st.target.z); g3::setEmissive(true, 1.5f); g3::setAlpha(0.35f + 0.3f * k);
        float r = ORBITAL_RADIUS * (0.3f + 0.7f * (1 - st.t / ORBITAL_DELAY));
        g3::frustum(r, r, 0.05f, 28, {1.0f, 0.25f, 0.15f});
        g3::setAlpha(1); g3::setEmissive(false);
    }
    g3::reset();
    sinkToMesh(liveMesh.ptr(), {0, 0, 0}, matSolid, matSee);
    // added light: orbital beams and shield shimmer
    g3::sink().clear();
    for (auto& b : beams) {
        float k = b.t / 0.7f;
        g3::reset(); g3::setEmissive(true, 3.0f); g3::translate(b.x, 300, b.z);
        g3::frustum(b.r * 0.55f * k, b.r * 0.35f * k, 600, 12, {0.5f * k, 0.8f * k, 1.0f * k});
        g3::frustum(b.r * 0.2f * k, b.r * 0.15f * k, 600, 8, {k, k, k});
    }
    for (auto& m : battle.mechs) {
        if (!m.alive || m.shieldFlash <= 0 || m.shieldMax <= 0) continue;
        const Chassis& c = chassisOf(m.design);
        float k = m.shieldFlash / 0.25f * (0.4f + 0.6f * m.shield / m.shieldMax);
        g3::reset(); g3::setEmissive(true, 0.6f); g3::translate(m.x, c.height * 0.5f, m.z);
        Col sc = m.stats.shieldMirror ? Col{0.50f * k, 0.44f * k, 0.30f * k} : Col{0.10f * k, 0.35f * k, 0.55f * k};
        g3::ellipsoid(c.radius * 1.25f, c.height * 0.62f, c.radius * 1.35f, 10, 20, sc);
    }
    g3::reset();
    sinkToMesh(glowMesh.ptr(), {0, 0, 0}, matAdd);
}

void WalkerBattle::drawSprites() {
    spriteMesh->clear_surfaces();
    Transform3D t = cam->get_global_transform();
    Vector3 gr = t.basis.get_column(0), gu = t.basis.get_column(1);
    V3 right{gr.x, gr.y, gr.z}, up{gu.x, gu.y, gu.z};
    SpriteBatch decal, smoke, spark;
    bool desert = desertOf(battle);
    Col ga = desert ? Col{0.76f, 0.64f, 0.45f} : Col{0.36f, 0.44f, 0.24f};
    for (auto& d : decals) {   // scorch marks and footprints, soft-edged and fading
        float k = std::min(1.0f, d.life / (d.maxLife * 0.3f));
        float cy = std::cos(d.yaw), sy = std::sin(d.yaw);
        auto mark = [&](float r, float lng, Col c, float a, float y) {
            V3 ax = {cy * r, 0, -sy * r}, az = {sy * lng, 0, cy * lng}, cen = {d.x, y, d.z};
            decal.quad(cen - ax - az, cen + ax - az, cen + ax + az, cen - ax + az, c.r, c.g, c.b, a);
        };
        if (d.kind == 0) { mark(d.r * 1.8f, d.r * 1.8f, {0.10f, 0.085f, 0.07f}, 0.55f * k, 0.05f); mark(d.r * 1.1f, d.r * 1.1f, {0.03f, 0.03f, 0.03f}, 0.75f * k, 0.06f); }
        else mark(d.r * 1.1f, d.r * 1.5f, mulc(ga, 0.45f), 0.5f * k, 0.04f);
    }
    for (auto& q : parts) {
        if (q.size <= 0.01f) continue;
        float k = q.life / q.maxLife;
        auto spr = [&](SpriteBatch& sb, float s, Col c, float a) {
            V3 r = right * s, u = up * s;
            sb.quad(q.pos - r - u, q.pos + r - u, q.pos + r + u, q.pos - r + u, c.r, c.g, c.b, a);
        };
        if (!q.glow) spr(smoke, q.size * 1.6f, mulc(q.c, 1.2f), std::clamp(k * 0.9f, 0.0f, 0.75f));
        else {
            Col c = mulc(q.c, 0.35f + 0.65f * k);
            spr(spark, q.size * 1.9f, c, std::clamp(k * 1.6f, 0.0f, 1.0f));
            spr(spark, q.size * 0.7f, mixc(c, {1, 1, 1}, 0.6f), std::clamp(k * 2.0f, 0.0f, 1.0f));
        }
    }
    decal.add(spriteMesh.ptr(), matDecal);
    smoke.add(spriteMesh.ptr(), matSmoke);
    spark.add(spriteMesh.ptr(), matSpark);
}

void WalkerBattle::placeLights() {
    // the brightest flashes and fires near the camera light the scene
    V3 cp; { Vector3 o = cam->get_global_transform().origin; cp = {o.x, o.y, o.z}; }
    struct L { float score; V3 pos; float range; Col c; };
    std::vector<L> cand;
    for (auto& q : parts) {
        if (!q.glow || q.size < 0.4f) continue;
        float k = q.life / q.maxLife, br = q.size * k;
        cand.push_back({br * 200 / (len3(q.pos - cp) + 30), q.pos, 6 + q.size * 7, mulc(q.c, 2.5f * k * std::min(3.0f, q.size))});
    }
    for (auto& f : battle.fires) cand.push_back({f.r * 2 / (len3(f.pos - cp) / 100 + 1), {f.pos.x, 2.5f, f.pos.z}, f.r * 3 + 8, {2.2f, 0.9f, 0.25f}});
    std::sort(cand.begin(), cand.end(), [](const L& a, const L& b) { return a.score > b.score; });
    for (size_t i = 0; i < lights.size(); i++) {
        if (i >= cand.size()) { lights[i]->set_visible(false); continue; }
        const L& l = cand[i];
        float e = std::max({l.c.r, l.c.g, l.c.b, 0.001f});
        lights[i]->set_visible(true);
        lights[i]->set_position(GV(l.pos));
        lights[i]->set_param(Light3D::PARAM_RANGE, l.range);
        lights[i]->set_param(Light3D::PARAM_ENERGY, e);
        lights[i]->set_color(Color(l.c.r / e, l.c.g / e, l.c.b / e));
    }
}

void WalkerBattle::_process(double delta) {
    if (!started) return;
    float dt = (float)std::min(delta, 0.1);
    time += dt;
    Mech* pl = battle.player();
    if (!paused) {
        if (battle.autopilot && pl) camYaw = pl->torsoYaw + 0.6f;
        input.aimYaw = camYaw;
        bool hit; input.aimPoint = aimFromCamera(hit); input.hasAim = true;
        const float step = 1.0f / 120.0f;
        rest += dt;
        while (rest >= step) { battle.step(step, input); spawnFx(step); rest -= step; input.orbital = input.airStrike = false; }
        vis.resize(battle.mechs.size());
        for (size_t i = 0; i < battle.mechs.size(); i++) {
            Mech& m = battle.mechs[i];
            MechPose p = poseOf(m, time);
            std::vector<bool> was; for (auto& f : vis[i].feet) was.push_back(f.stepping);
            updateGait(vis[i], m.design, p, dt);
            const Chassis& c = chassisOf(m.design);
            for (size_t k = 0; k < vis[i].feet.size() && k < was.size(); k++)   // a foot coming down leaves a print
                if (was[k] && !vis[i].feet[k].stepping && decals.size() < 600)
                    decals.push_back({vis[i].feet[k].planted.x, vis[i].feet[k].planted.z, c.hullW * 0.16f + 0.3f, m.legYaw, 40, 40, 1});
        }
        for (auto& d : decals) d.life -= dt;
        decals.erase(std::remove_if(decals.begin(), decals.end(), [](const Decal& d) { return d.life <= 0; }), decals.end());
        shake = std::max(0.0f, shake - dt * 2.5f);
    }
    placeCamera();
    drawLive();
    drawSprites();
    placeLights();
}

// ---------------------------------------------------------------- for the scene: the light, the HUD
Dictionary WalkerBattle::look() const {
    Dictionary L;
    bool desert = desertOf(battle);
    Rng r((uint64_t)battle.cfg.seed * 31 + 7);
    float yaw = r.range(0, 6.283f), pitch = r.range(0.42f, 0.85f);
    L["sun_dir"] = Vector3(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw));
    L["desert"] = desert;
    if (desert) {
        L["sun"] = Color(1.0f, 0.9f, 0.75f); L["sky_top"] = Color(0.30f, 0.50f, 0.80f); L["fog"] = Color(0.80f, 0.76f, 0.68f);
        L["amb_sky"] = Color(0.55f, 0.58f, 0.66f); L["amb_ground"] = Color(0.50f, 0.40f, 0.28f); L["fog_density"] = 0.00045f;
    } else {
        L["sun"] = Color(1.0f, 0.95f, 0.87f); L["sky_top"] = Color(0.24f, 0.42f, 0.74f); L["fog"] = Color(0.68f, 0.75f, 0.83f);
        L["amb_sky"] = Color(0.45f, 0.55f, 0.72f); L["amb_ground"] = Color(0.28f, 0.30f, 0.20f); L["fog_density"] = 0.0005f;
    }
    return L;
}

Dictionary WalkerBattle::hud() const {
    Dictionary H;
    const Battle& B = battle;
    if (B.mechs.empty()) return H;
    const Mech* p = &B.mechs[0];
    H["time"] = B.time; H["winner"] = B.winner; H["autopilot"] = B.autopilot;
    H["shield"] = p->shield; H["shield_max"] = p->shieldMax; H["armor"] = p->armor; H["armor_max"] = p->armorMax;
    H["structure"] = p->structure; H["structure_max"] = p->structureMax;
    H["heat"] = p->heat / std::max(1.0f, p->stats.heatCap); H["overheated"] = p->overheated;
    H["speed"] = p->speedNow; H["speed_max"] = p->stats.speed;
    H["torso_off"] = std::remainder(p->torsoYaw - camYaw, 6.2831853f);
    H["cam_yaw"] = camYaw;
    const Faction& pf = faction(p->design.faction);
    H["has_orbital"] = pf.tech.orbital; H["orbital_cd"] = p->orbitalCd; H["orbital_full"] = ORBITAL_CD;
    H["has_air"] = pf.tech.airSupport; H["air_cd"] = p->airCd; H["air_full"] = AIR_CD;
    H["hold"] = B.cfg.hold; H["hold_time"] = B.holdTime; H["hold_seconds"] = B.cfg.holdSeconds; H["contested"] = B.contested;
    H["hold_radius"] = B.cfg.holdRadius;
    float rl = B.reconLeft(0);
    String trait = String::utf8(pf.traitName);
    if (rl > 0) trait = String::utf8(pf.traitName) + ": every enemy marked, " + String::num_int64((int)rl) + " s";
    else if (pf.trait == Trait::Jamming) trait = p->revealT > 0 ? "Jamming: firing gives you away" : "Jamming: hidden beyond " + String::num_int64((int)JAM_RANGE) + " m";
    H["trait"] = trait;
    H["enemies_left"] = B.liveEnemies();
    H["ground_units"] = B.liveUnits((int)UnitKind::Tank) + B.liveUnits((int)UnitKind::Infantry);
    H["air_units"] = B.liveUnits((int)UnitKind::Heli) + B.liveUnits((int)UnitKind::Jet);
    H["kills"] = p->kills; H["unit_kills"] = p->unitKills; H["damage"] = p->damageDealt; H["cost"] = p->stats.cost;
    int foes = 0; for (auto& m : B.mechs) if (m.team != 0) foes++;
    H["foes"] = foes; H["has_units"] = !B.units.empty();
    Array weapons;
    for (auto& w : p->weapons) {
        Dictionary d;
        d["name"] = String::utf8(w.def->name); d["group"] = w.group; d["ammo"] = w.ammo; d["destroyed"] = w.destroyed;
        d["ready"] = w.destroyed ? 0.0f : 1.0f - std::clamp(w.cooldown / std::max(0.05f, w.def->cooldown), 0.0f, 1.0f);
        weapons.push_back(d);
    }
    H["weapons"] = weapons;
    Array marks;   // walkers your sensors see: a bar and a name over the top of them
    for (auto& m : B.mechs) {
        if (!m.alive || m.team == 0 || !(m.seenBy & 1)) continue;
        const Chassis& c = chassisOf(m.design);
        Dictionary d;
        d["pos"] = Vector3(m.x, c.height + 2.0f, m.z);
        d["frac"] = (m.armor + m.structure) / std::max(1.0f, m.armorMax + m.structureMax);
        d["team"] = m.team;
        d["name"] = String::utf8(faction(m.design.faction).shortName) + " " + S(m.design.name);
        d["dist"] = std::hypot(m.x - p->x, m.z - p->z);
        marks.push_back(d);
    }
    H["walkers"] = marks;
    Array units;
    static const char* TAG[UNIT_KINDS] = {"TANK", "INFANTRY", "HELO", "JET"};
    for (auto& u : B.units) {
        if (!u.alive || u.team == 0 || !(u.seenBy & 1)) continue;
        const UnitDef& ud = unitDef(u.kind);
        Dictionary d;
        d["pos"] = Vector3(u.pos.x, u.pos.y + ud.height + 1.5f, u.pos.z);
        d["air"] = isAir(u.kind); d["frac"] = std::max(0.0f, u.hp / u.hpMax);
        String name = u.kind == UnitKind::Infantry ? String::utf8(infantryKit(u.faction).name) + (u.atgm ? " +heavy" : "") : String(TAG[(int)u.kind]);
        d["name"] = name; d["dist"] = std::hypot(u.pos.x - p->x, u.pos.z - p->z);
        units.push_back(d);
    }
    H["units"] = units;
    // the radar: x right, y up (ahead), out to the sensor range = 1
    Array radar;
    float sy = std::sin(camYaw), cy = std::cos(camYaw);
    auto plot = [&](float wx, float wz, int kind) {
        float dx = wx - p->x, dz = wz - p->z;
        float fwd = dx * sy + dz * cy, rt = -(dx * cy - dz * sy);
        radar.push_back(Vector3(rt / SENSOR_RANGE, fwd / SENSOR_RANGE, (float)kind));
    };
    for (auto& o : B.obstacles) plot(o.x, o.z, 0);
    for (auto& f : B.fires) plot(f.pos.x, f.pos.z, 1);
    if (B.cfg.hold) plot(0, 0, 2);
    for (auto& m : B.mechs) if (m.alive && !m.player && (m.seenBy & 1)) plot(m.x, m.z, m.team == 2 ? 4 : 3);
    for (auto& u : B.units) if (u.alive && (u.seenBy & 1)) plot(u.pos.x, u.pos.z, isAir(u.kind) ? 5 : u.kind == UnitKind::Tank ? 6 : 7);
    H["radar"] = radar; H["sensor_range"] = SENSOR_RANGE;
    Array fd; for (size_t i = 0; i < feed.size(); i++) { Dictionary d; d["text"] = S(feed[i]); d["age"] = feedAge[i]; fd.push_back(d); }
    H["feed"] = fd;
    return H;
}
}
