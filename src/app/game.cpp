#include "game.hpp"
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "rlgl.h"
#include "paths.hpp"

Game G;
namespace fs = std::filesystem;

MechDesign starterDesign(int f) {
    MechDesign d; d.faction = f; d.legType = (int)ChassisId::Tripod; d.size = (int)SizeId::Light;
    d.name = "Prototype"; applyLivery(d, (FactionId)f);
    setMount(d, 0, "ac35"); setMount(d, 1, "ac35"); setMount(d, 2, "atgm"); setMount(d, 3, "mg");
    for (auto& m : d.mounts) if (m.hardpoint == 2) m.group = 2;
    d.emblem = 1 + (f % 5); d.heatSinks = 3;
    return d;
}

void Game::init() { design = starterDesign(0); refreshSaved(); }

void Game::enterHangar(int f) {
    inCampaign = false;
    design = starterDesign(f);
    mode = Mode::Hangar; hVis = MechVis(); hWalkZ = 0; firstFrame = true; message.clear();
}

// ------------------------------------------------------------ saving
static fs::path designsDir() { return fs::u8path(designsFolder()); }
void Game::refreshSaved() {
    saved.clear();
    std::error_code ec;
    if (fs::exists(designsDir(), ec))
        for (auto& e : fs::directory_iterator(designsDir(), ec))
            if (e.path().extension() == ".json") saved.push_back(e.path().stem().u8string());
    std::sort(saved.begin(), saved.end());
}
void Game::saveDesign() {
    std::error_code ec; fs::create_directories(designsDir(), ec);
    std::string n; for (char c : saveName) if (isalnum((unsigned char)c) || c == '_' || c == '-' || c == ' ') n += c;
    if (n.empty()) n = "mech";
    std::ofstream f(designsDir() / fs::u8path(n + ".json"));
    f << designToJson(design);
    message = f ? "Saved " + n + " in your Designs folder." : "Could not save.";
    refreshSaved();
}
void Game::loadDesign(const std::string& name) {
    std::ifstream f(designsDir() / fs::u8path(name + ".json"));
    std::stringstream ss; ss << f.rdbuf();
    MechDesign d;
    if (designFromJson(ss.str(), d)) { design = d; saveName = name; hVis = MechVis(); message = "Loaded " + name; }
    else message = "That file is not a Project Walker design.";
}

// ------------------------------------------------------------ campaign
static fs::path campaignFile(int f) { return fs::u8path(campaignsFolder()) / fs::u8path(std::string(faction(f).shortName) + ".json"); }
bool Game::campaignSaved(int f, Campaign* out) const {
    if (f == (int)FactionId::Tahaluf) {   // the preview build saved Tahaluf campaigns under the name T'khalif
        std::error_code ec; fs::path old = fs::u8path(campaignsFolder()) / fs::u8path("T'khalif.json");
        if (fs::exists(old, ec) && !fs::exists(campaignFile(f), ec)) fs::rename(old, campaignFile(f), ec);
    }
    std::ifstream in(campaignFile(f));
    if (!in) return false;
    std::stringstream ss; ss << in.rdbuf();
    Campaign c;
    if (!campaignFromJson(ss.str(), c) || c.faction != f) return false;
    if (out) *out = c;
    return true;
}
void Game::saveCampaign() {
    if (!inCampaign) return;
    std::error_code ec; fs::create_directories(fs::u8path(campaignsFolder()), ec);
    std::ofstream o(campaignFile(camp.faction));
    o << campaignToJson(camp);
}
void Game::startCampaign(int f, bool fresh) {
    if (fresh || !campaignSaved(f, &camp)) camp = newCampaign((FactionId)f);
    inCampaign = true; design = camp.design; op = 0;
    auto ops = operations((FactionId)f);
    for (int i = 0; i < (int)ops.size(); i++) if (camp.opState(i) == 1) { op = i; break; }
    saveCampaign();
    mode = Mode::CampHub; hubTab = 0; hVis = MechVis(); firstFrame = true; message.clear();
}
void Game::leaveCampaign() { if (inCampaign) { camp.design = design; saveCampaign(); } inCampaign = false; mode = Mode::Menu; }
void Game::startOperation(int i) {
    auto ops = operations((FactionId)camp.faction);
    if (i < 0 || i >= (int)ops.size()) return;
    const Operation& o = ops[i];
    camp.design = design; saveCampaign();
    op = i;
    BattleConfig c;
    c.enemyFaction = o.enemy; c.enemyCount = o.count;
    c.enemyFaction2 = o.enemy2; c.enemyCount2 = o.count2;
    c.enemyUnlocks = camp.enemyUnlocks(o.enemy);
    if (o.enemy2 >= 0) c.enemyUnlocks2 = camp.enemyUnlocks(o.enemy2);
    c.tanks = o.tanks; c.infantry = o.infantry; c.helis = o.helis; c.jets = o.jets;
    c.hold = o.objective == Objective::Hold; c.holdSeconds = HOLD_SECONDS; c.holdRadius = HOLD_RADIUS;
    c.budget = false; c.difficulty = o.difficulty;
    c.seed = 1000 + camp.faction * 100 + i * 7 + (i < (int)camp.wins.size() ? camp.wins[i] : 0);
    c.arena = 260;
    bcfg = c;
    startBattle();
}

// ------------------------------------------------------------ battle
void Game::startBattle() {
    lastReward = -1;
    bcfg.player = design;
    battle = Battle(); battle.autopilot = demo;
    battle.init(bcfg);
    battle.autopilot = demo;
    vis.assign(battle.mechs.size(), MechVis());
    parts.clear(); wrecks.clear(); beams.clear(); feed.clear(); feedAge.clear(); shake = 0;
    camYaw = 0; camPitch = 0.3f; paused = false; mode = Mode::Battle;
    if (!demo) DisableCursor();
}

V3 Game::aimPoint(bool& hitEnemy) {
    Ray r = GetScreenToWorldRay({screenW * 0.5f, screenH * 0.5f}, cam);
    V3 o{r.position.x, r.position.y, r.position.z}, d{r.direction.x, r.direction.y, r.direction.z};
    float best = 1e9f; hitEnemy = false;
    for (auto& m : battle.mechs) {
        if (!m.alive || m.team == 0) continue;
        const Chassis& c = chassisOf(m.design);
        V3 ctr{m.x, c.height * 0.5f, m.z}; float rad = std::max(c.radius, c.height * 0.45f);
        V3 oc = o - ctr; float b = oc.x * d.x + oc.y * d.y + oc.z * d.z, cc = oc.x * oc.x + oc.y * oc.y + oc.z * oc.z - rad * rad;
        float disc = b * b - cc;
        if (disc >= 0) { float t = -b - std::sqrt(disc); if (t > 0 && t < best) { best = t; hitEnemy = true; } }
    }
    V3 snap{};   // the centre of what the crosshair is on
    for (auto& m : battle.mechs) {   // (repeat for the walker found, to get its centre)
        if (!m.alive || m.team == 0) continue;
        const Chassis& c = chassisOf(m.design);
        V3 ctr{m.x, c.height * 0.5f, m.z}; float rad = std::max(c.radius, c.height * 0.45f);
        V3 oc = o - ctr; float b = oc.x * d.x + oc.y * d.y + oc.z * d.z, cc = oc.x * oc.x + oc.y * oc.y + oc.z * oc.z - rad * rad;
        float disc = b * b - cc;
        if (disc >= 0 && std::fabs(-b - std::sqrt(disc) - best) < 1e-3f) snap = {m.x, c.hullY, m.z};
    }
    for (auto& u : battle.units) {   // support units, a little easier to catch than their size
        if (!u.alive || u.team == 0) continue;
        const UnitDef& ud = unitDef(u.kind);
        V3 ctr = u.pos + V3{0, isAir(u.kind) ? 0 : ud.height * 0.5f, 0}; float rad = ud.radius * 1.3f;
        V3 oc = o - ctr; float b = oc.x * d.x + oc.y * d.y + oc.z * d.z, cc = oc.x * oc.x + oc.y * oc.y + oc.z * oc.z - rad * rad;
        float disc = b * b - cc;
        if (disc >= 0) { float t = -b - std::sqrt(disc); if (t > 0 && t < best) { best = t; hitEnemy = true; snap = ctr; } }
    }
    float t = best;
    if (!hitEnemy) { t = d.y < -0.01f ? std::min(900.0f, -o.y / d.y) : 600.0f; }
    return hitEnemy ? snap : o + d * t;
}

static void emit(Game& g, V3 p, V3 v, float life, float size, float grow, Col c, bool glow, float drag = 0) {
    if (g.parts.size() > 2500) return;
    Particle q; q.pos = p; q.vel = v; q.life = q.maxLife = life; q.size = size; q.grow = grow; q.c = c; q.glow = glow; q.drag = drag;
    g.parts.push_back(q);
}
static float frand(float a, float b) { return a + (b - a) * (float)GetRandomValue(0, 10000) / 10000.0f; }

void Game::spawnFx(float dt) {
    for (auto& f : battle.fx) {
        Col col = colOf(f.color);
        switch (f.kind) {
            case FxKind::Muzzle:
                emit(*this, f.pos, {0, 0, 0}, 0.09f, f.size, -f.size * 6, mixc(col, {1, 1, 0.9f}, 0.5f), true);
                break;
            case FxKind::Spark:
                for (int i = 0; i < 4; i++) emit(*this, f.pos, {frand(-6, 6), frand(2, 9), frand(-6, 6)}, frand(0.15f, 0.4f), 0.18f, -0.3f, {1, 0.8f, 0.4f}, true);
                break;
            case FxKind::Explosion:
                emit(*this, f.pos, {0, 0, 0}, 0.45f, f.size * 0.7f, f.size * 2.2f, {1.0f, 0.65f, 0.2f}, true);
                emit(*this, f.pos, {0, 0, 0}, 0.2f, f.size * 0.4f, f.size * 3.0f, {1.0f, 0.95f, 0.7f}, true);
                for (int i = 0; i < 5; i++) emit(*this, f.pos, {frand(-1, 1) * f.size * 2, frand(0.5f, 2.5f) * f.size, frand(-1, 1) * f.size * 2}, frand(0.6f, 1.4f), f.size * 0.3f, f.size * 0.35f, {0.22f, 0.21f, 0.2f}, false, 1.5f);
                if (f.size > 3) shake = std::max(shake, std::min(1.0f, f.size / 20.0f));
                break;
            case FxKind::Wreck: wrecks.push_back({f.pos.x, f.pos.z, f.size, 0}); break;
            case FxKind::ShieldHit:
                for (int i = 0; i < 3; i++) emit(*this, f.pos, {frand(-4, 4), frand(-2, 4), frand(-4, 4)}, frand(0.1f, 0.25f), 0.25f, -0.5f, {0.4f, 0.8f, 1.0f}, true);
                break;
            case FxKind::Melee:   // a heavy blow: a flash and a spray of sparks
                emit(*this, f.pos, {0, 0, 0}, 0.15f, f.size * 0.6f, f.size * 3, {1, 0.85f, 0.6f}, true);
                for (int i = 0; i < 10; i++) emit(*this, f.pos, {frand(-9, 9), frand(2, 10), frand(-9, 9)}, frand(0.2f, 0.5f), 0.22f, -0.3f, {1, 0.75f, 0.35f}, true);
                shake = std::max(shake, 0.25f);
                break;
            case FxKind::Smoke: break;
            case FxKind::Orbital:
                beams.push_back({f.pos.x, f.pos.z, f.size, 0.7f});
                emit(*this, {f.pos.x, 2, f.pos.z}, {0, 0, 0}, 0.6f, f.size * 0.6f, f.size * 1.5f, {0.7f, 0.9f, 1.0f}, true);
                shake = 1;
                break;
        }
    }
    // trails from slow projectiles
    for (auto& p : battle.shots) {
        if (p.kind == ProjKind::Rocket || p.kind == ProjKind::Missile)
            if (GetRandomValue(0, 2) == 0) emit(*this, p.pos, {0, 0, 0}, 0.6f, 0.14f, 0.45f, {0.8f, 0.8f, 0.8f}, false, 0.5f);
        else if (p.kind == ProjKind::Shell)
            emit(*this, p.pos, {0, 0, 0}, 0.6f, 0.2f, 0.4f, {0.7f, 0.7f, 0.7f}, false);
    }
    // fires: flames and smoke
    for (auto& f : battle.fires) {
        float k = std::min(1.0f, f.t / 2) * f.strength;
        if (frand(0, 1) < dt * 16 * k) emit(*this, {f.pos.x + frand(-1, 1) * f.r * 0.8f, 0.4f, f.pos.z + frand(-1, 1) * f.r * 0.8f}, {frand(-0.5f, 0.5f), frand(2, 5), frand(-0.5f, 0.5f)}, frand(0.3f, 0.7f), frand(0.5f, 1.1f), -0.6f, {1, frand(0.35f, 0.6f), 0.1f}, true);
        if (frand(0, 1) < dt * 2.5f * k) emit(*this, {f.pos.x + frand(-1, 1) * f.r * 0.5f, 2, f.pos.z + frand(-1, 1) * f.r * 0.5f}, {frand(-0.4f, 0.4f), frand(3, 5), frand(-0.4f, 0.4f)}, frand(1.5f, 2.5f), 0.7f, 0.8f, {0.16f, 0.15f, 0.14f}, false, 0.3f);
    }
    // plasma bolts leave a glow
    for (auto& p : battle.shots) if (p.kind == ProjKind::Plasma && GetRandomValue(0, 1) == 0) emit(*this, p.pos, {0, 0, 0}, 0.25f, 0.5f, -1.5f, colOf(p.color), true);
    for (auto& w : wrecks) {
        w.t += dt;
        if (w.t > 0.12f) { w.t = 0; emit(*this, {w.x + frand(-1, 1) * w.r * 0.4f, 1.0f, w.z + frand(-1, 1) * w.r * 0.4f}, {frand(-0.5f, 0.5f), frand(3, 6), frand(-0.5f, 0.5f)}, frand(1.5f, 3), w.r * 0.25f, w.r * 0.35f, {0.14f, 0.14f, 0.14f}, false, 0.2f); }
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
    for (size_t i = 0; i < feedAge.size(); i++) feedAge[i] += dt;
    while (!feed.empty() && (feedAge[0] > 7 || feed.size() > 6)) { feed.erase(feed.begin()); feedAge.erase(feedAge.begin()); }
}

// ------------------------------------------------------------ update
void Game::update(float dt) {
    time += dt;
    screenW = GetScreenWidth(); screenH = GetScreenHeight();
    if (mode == Mode::Hangar) {
        const Chassis& c = chassisOf(design);
        if (hDist <= 0 || firstFrame) { hDist = c.height * 3.0f + 6; firstFrame = false; }
        hDist = std::clamp(hDist, c.height * 1.2f, c.height * 6.0f);
    }
    if (mode == Mode::Battle) {
        if (!demo && !paused && battle.winner < 0) {
            Vector2 md = GetMouseDelta();
            float sens = 0.0022f;
            camYaw -= md.x * sens; camPitch = std::clamp(camPitch + md.y * sens, -0.12f, 1.1f);
            input.move = (IsKeyDown(KEY_W) ? 1.f : 0.f) - (IsKeyDown(KEY_S) ? 1.f : 0.f);
            input.strafe = (IsKeyDown(KEY_A) ? 1.f : 0.f) - (IsKeyDown(KEY_D) ? 1.f : 0.f);   // +x is the mech's left
            input.fire1 = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_SPACE);
            input.fire2 = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
            input.orbital = IsKeyPressed(KEY_Q); input.airStrike = IsKeyPressed(KEY_E);
            input.aimYaw = camYaw;
            bool hit; input.aimPoint = aimPoint(hit); input.hasAim = true;
        }
        if (!paused || demo) {
            float step = 1.0f / 120.0f, acc = std::min(dt, 0.1f);
            static float rest = 0; rest += acc;
            while (rest >= step) { battle.step(step, input); spawnFx(step); rest -= step; input.orbital = input.airStrike = false; }
        }
        // a campaign win earns research points (once per battle)
        if (inCampaign && battle.winner == 0 && lastReward < 0) { lastReward = camp.win(op); saveCampaign(); }
        if (demo && battle.player()) camYaw = battle.player()->torsoYaw + 0.6f;
        vis.resize(battle.mechs.size());
        for (size_t i = 0; i < battle.mechs.size(); i++) {
            Mech& m = battle.mechs[i];
            MechPose p; p.x = m.x; p.z = m.z; p.legYaw = m.legYaw; p.torsoYaw = m.torsoYaw; p.vx = m.vx; p.vz = m.vz; p.speed = m.speedNow;
            p.walkDist = m.walkDist; p.wreck = !m.alive;
            if (!paused) updateGait(vis[i], m.design, p, dt);
        }
        shake = std::max(0.0f, shake - dt * 2.5f);
    }
}

// ------------------------------------------------------------ drawing
static void drawSky() {
    ClearBackground({150, 175, 205, 255});
}
static void drawMountains(float seed, Col far) {
    g3::reset();
    Rng r((uint64_t)seed);
    for (int i = 0; i < 28; i++) {
        float a = i * 2 * PI / 28 + r.range(-0.1f, 0.1f), d = r.range(650, 760), h = r.range(90, 260), w = r.range(110, 220);
        g3::push(); g3::translate(std::sin(a) * d, h * 0.5f - 2, std::cos(a) * d);
        g3::rotY(r.range(0, 6));
        g3::frustum(w, w * 0.12f, h, 5, far); g3::pop();
    }
}

static void drawParticles(Game& g) {
    rlDisableDepthMask();
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) BeginBlendMode(BLEND_ADDITIVE);
        for (auto& q : g.parts) {
            if (q.glow != (pass == 1)) continue;
            float k = q.life / q.maxLife;
            g3::reset(); g3::setEmissive(true);
            g3::setAlpha(q.glow ? std::clamp(k * 1.4f, 0.0f, 1.0f) : std::clamp(k * 0.8f, 0.0f, 0.7f));
            g3::translate(q.pos.x, q.pos.y, q.pos.z);
            float s = q.size;
            if (s <= 0.01f) continue;
            Col c = q.glow ? mulc(q.c, 0.3f + 0.7f * k) : q.c;
            if (!q.glow) g3::setEmissive(false);
            g3::ellipsoid(s, s, s, 3, 6, c);
        }
        if (pass == 1) EndBlendMode();
    }
    g3::setAlpha(1); g3::setEmissive(false);
    rlEnableDepthMask();
}

static void drawShots(Game& g) {
    for (auto& p : g.battle.shots) {
        float sp = len3(p.vel);
        V3 dir = norm3(p.vel);
        g3::reset(); g3::setEmissive(true);
        Col c = colOf(p.color);
        switch (p.kind) {
            case ProjKind::Bullet: g3::limb(p.pos - dir * std::min(8.0f, sp * 0.018f), p.pos, 0.16f, 0.16f, {1.0f, 0.9f, 0.5f}); break;
            case ProjKind::Beam: g3::limb(p.pos - dir * 40, p.pos, 0.28f, 0.28f, c); g3::limb(p.pos - dir * 40, p.pos, 0.12f, 0.12f, {1, 1, 1}); break;
            case ProjKind::Rail: g3::limb(p.pos - dir * 70, p.pos, 0.5f, 0.5f, c); g3::limb(p.pos - dir * 70, p.pos, 0.2f, 0.2f, {1, 1, 1}); break;
            case ProjKind::Rocket: case ProjKind::Missile: g3::limb(p.pos - dir * 1.8f, p.pos, 0.28f, 0.28f, {1.0f, 0.85f, 0.5f}); g3::setEmissive(false); g3::limb(p.pos - dir * 1.0f, p.pos + dir * 0.6f, 0.3f, 0.3f, {0.85f, 0.85f, 0.85f}); break;
            case ProjKind::Plasma: g3::translate(p.pos.x, p.pos.y, p.pos.z); g3::ellipsoid(0.9f, 0.9f, 1.4f, 4, 8, c); g3::ellipsoid(0.45f, 0.45f, 0.7f, 3, 6, {1, 1, 0.9f}); break;
            case ProjKind::Shell: g3::setEmissive(false); g3::translate(p.pos.x, p.pos.y, p.pos.z); g3::ellipsoid(0.5f, 0.5f, 0.7f, 3, 6, {0.25f, 0.25f, 0.27f}); break;
        }
    }
    g3::setEmissive(false);
}

static MechPose poseOf(const Mech& m, float t) {
    MechPose p; p.x = m.x; p.z = m.z; p.legYaw = m.legYaw; p.torsoYaw = m.torsoYaw; p.vx = m.vx; p.vz = m.vz; p.speed = m.speedNow;
    p.walkDist = m.walkDist; p.time = t; p.flash = m.hitFlash; p.wreck = !m.alive;
    p.heat01 = m.heat / std::max(1.0f, m.stats.heatCap);
    return p;
}

void Game::draw3D() {
    if (mode != Mode::Battle) {
        const Chassis& c = chassisOf(design);
        if (hDist <= 0) hDist = c.height * 3.0f + 6;
        float dt = GetFrameTime();
        if (autoRotate && mode == Mode::Hangar && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) hYaw += dt * 0.25f;
        if (mode != Mode::Hangar) hYaw += dt * 0.2f;
        // treadmill: walk the mech forward so the legs animate
        MechPose p; p.time = time; p.legYaw = 0; p.torsoYaw = std::sin(time * 0.5f) * 0.25f;
        MechStats st = computeStats(design);
        float sp = (walkPreview || mode != Mode::Hangar) ? std::min(st.speed, 8.5f) : 0;
        p.vz = sp; p.speed = sp; hWalkZ += sp * dt; p.z = hWalkZ; p.walkDist = hWalkZ;
        if (hWalkZ > 300) { for (auto& f : hVis.feet) { f.planted.z -= 300; f.from.z -= 300; f.to.z -= 300; } hWalkZ -= 300; p.z = hWalkZ; }
        updateGait(hVis, design, p, dt);
        p.vx = 0;
        std::vector<bool> none; p.hpDestroyed = &none;
        Vector3 tgt = {0, c.height * 0.42f, hWalkZ};
        if (mode == Mode::CampHub) {   // the operations panel covers the left: frame the walker to the right of it
            float k = hDist * 0.42f;
            tgt.x -= std::cos(hYaw) * k; tgt.z += std::sin(hYaw) * k;
        }
        cam.position = {tgt.x + std::sin(hYaw) * std::cos(hPitch) * hDist, tgt.y + std::sin(hPitch) * hDist, tgt.z + std::cos(hYaw) * std::cos(hPitch) * hDist};
        cam.target = tgt; cam.up = {0, 1, 0}; cam.fovy = 38; cam.projection = CAMERA_PERSPECTIVE;
        ClearBackground({28, 32, 40, 255});
        BeginMode3D(cam);
        rlDisableBackfaceCulling();
        g3::reset();
        g3::ground(0, hWalkZ, 120, 8, {0.17f, 0.19f, 0.22f}, {0.22f, 0.24f, 0.28f}, 3);
        // grid lines so the walk reads
        rlBegin(RL_LINES); rlColor4ub(70, 80, 95, 255);
        for (int i = -15; i <= 15; i++) { float z = std::floor(hWalkZ / 8) * 8 + i * 8; rlVertex3f(-120, 0.02f, z); rlVertex3f(120, 0.02f, z); float x = i * 8; rlVertex3f(x, 0.02f, hWalkZ - 120); rlVertex3f(x, 0.02f, hWalkZ + 120); }
        rlEnd();
        g3::reset();
        drawMech(design, hVis, p);
        // a faint pool of light under the mech
        g3::reset(); g3::setEmissive(true); g3::translate(0, 0.03f, hWalkZ); g3::frustum(c.radius * 2.2f, c.radius * 2.2f, 0.02f, 24, {0.12f, 0.14f, 0.17f}); g3::setEmissive(false);
        EndMode3D();
        return;
    }
    // ---- battle
    Mech* pl = battle.player();
    const Chassis& pc = chassisOf(pl->design);
    float dist = pc.height * 1.9f + 12;
    float sy = std::sin(camYaw), cy = std::cos(camYaw), sp = std::sin(camPitch), cp = std::cos(camPitch);
    V3 dir = {sy * cp, -sp, cy * cp};
    V3 right = {-cy, 0, sy};
    Vector3 look = {pl->x + right.x * 4.0f, pc.height * 0.7f, pl->z + right.z * 4.0f};
    float sh = shake * 1.2f;
    cam.target = {look.x + frand(-sh, sh), look.y + frand(-sh, sh), look.z + frand(-sh, sh)};
    cam.position = {look.x - dir.x * dist, std::max(2.0f, look.y - dir.y * dist), look.z - dir.z * dist};
    cam.up = {0, 1, 0}; cam.fovy = 55; cam.projection = CAMERA_PERSPECTIVE;
    drawSky();
    BeginMode3D(cam);
    rlDisableBackfaceCulling();
    g3::reset();
    // a sun disc and the far hills
    drawMountains((float)battle.cfg.seed, {0.52f, 0.58f, 0.66f});
    float arena = battle.cfg.arena;
    bool desert = battle.cfg.enemyFaction == 1 || battle.cfg.enemyFaction == 3;
    Col ga = desert ? Col{0.62f, 0.54f, 0.36f} : Col{0.34f, 0.40f, 0.26f}, gb = desert ? Col{0.70f, 0.60f, 0.42f} : Col{0.40f, 0.46f, 0.30f};
    g3::reset(); g3::ground(0, 0, arena + 90, 18, ga, gb, (float)battle.cfg.seed);
    // arena edge posts
    for (int i = -12; i <= 12; i++) for (int s = 0; s < 4; s++) {
        float u = i * arena / 12.0f; g3::reset();
        float x = s == 0 ? u : s == 1 ? u : s == 2 ? -arena : arena, z = s == 0 ? -arena : s == 1 ? arena : u;
        g3::translate(x, 2.5f, z); g3::setEmissive(true); g3::box(0.5f, 5, 0.5f, {0.9f, 0.65f, 0.15f}); g3::setEmissive(false);
    }
    // rocks
    int oi = 0;
    for (auto& o : battle.obstacles) {
        g3::reset(); g3::translate(o.x, o.h * 0.5f, o.z); g3::rotY(oi * 1.7f);
        Col rc = desert ? Col{0.50f, 0.42f, 0.32f} : Col{0.40f, 0.40f, 0.38f};
        g3::frustum(o.r, o.r * 0.55f, o.h, 7, mulc(rc, 0.8f + 0.1f * (oi % 3)));
        g3::translate(o.r * 0.25f, o.h * 0.45f, 0); g3::frustum(o.r * 0.55f, o.r * 0.25f, o.h * 0.5f, 6, rc);
        oi++;
    }
    // shadows
    for (auto& m : battle.mechs) {
        if (!m.alive) continue;
        const Chassis& c = chassisOf(m.design);
        g3::reset(); g3::translate(m.x, 0.05f, m.z); g3::setAlpha(0.35f); g3::setEmissive(true);
        g3::frustum(c.radius * 1.5f, c.radius * 1.5f, 0.02f, 18, {0.04f, 0.04f, 0.04f}); g3::setEmissive(false); g3::setAlpha(1);
    }
    for (size_t i = 0; i < battle.mechs.size(); i++) {
        Mech& m = battle.mechs[i];
        MechPose p = poseOf(m, time);
        std::vector<bool> dead(chassisOf(m.design).hardpoints.size(), false);
        for (auto& w : m.weapons) if (w.destroyed && w.hardpoint < (int)dead.size()) dead[w.hardpoint] = true;
        p.hpDestroyed = &dead;
        g3::reset();
        drawMech(m.design, vis[i], p);
    }
    drawShots(*this);
    // aircraft: a delta-wing bomber, low-poly
    for (auto& a : battle.aircraft) {
        g3::reset(); g3::translate(a.pos.x, a.pos.y, a.pos.z); g3::rotY(std::atan2(a.vel.x, a.vel.z));
        Col body = {0.45f, 0.48f, 0.52f};
        g3::box(1.6f, 1.2f, 9, body);
        g3::prismY({-7, -2.5f, 7, -2.5f, 0, 3.5f}, 0.3f, mulc(body, 0.9f));
        g3::push(); g3::translate(0, 1.4f, -3.2f); g3::box(0.2f, 2.4f, 2, body); g3::pop();
        g3::setEmissive(true); g3::push(); g3::translate(0, 0, -4.7f); g3::box(1, 0.8f, 0.4f, {1, 0.6f, 0.2f}); g3::pop(); g3::setEmissive(false);
    }
    // support units, in their faction's colours
    for (auto& u : battle.units) {
        if (!u.alive) continue;
        const Faction& f = faction(u.faction);
        Col pri = u.hitFlash > 0 ? Col{1, 0.6f, 0.4f} : colOf(f.primary), dark = colOf(f.secondary), acc = colOf(f.accent);
        g3::reset(); g3::translate(u.pos.x, u.pos.y, u.pos.z);
        switch (u.kind) {
            case UnitKind::Tank: {   // an older main battle tank: hull, tracks, a turret with a long gun
                g3::rotY(u.yaw);
                Col hull = mixc(pri, {0.35f, 0.36f, 0.3f}, 0.45f);
                for (int s = -1; s <= 1; s += 2) { g3::push(); g3::translate(s * 1.55f, 0.6f, 0); g3::box(0.9f, 1.2f, 7.2f, {0.12f, 0.12f, 0.12f}); g3::pop(); }
                g3::push(); g3::translate(0, 1.25f, 0); g3::box(3.0f, 0.9f, 6.8f, hull); g3::pop();
                g3::push(); g3::translate(0, 1.25f, 3.5f); g3::rotX(0.5f); g3::box(3.0f, 0.2f, 0.9f, hull); g3::pop();
                g3::rotY(u.turret - u.yaw);
                g3::push(); g3::translate(0, 2.05f, -0.3f); g3::frustum(1.5f, 1.15f, 0.8f, 8, mixc(hull, {1, 1, 1}, 0.06f)); g3::pop();
                g3::push(); g3::translate(0, 2.1f, 2.9f); g3::limb(g3::toWorld({0, 0, -2.0f}), g3::toWorld({0, 0, 2.6f}), 0.14f, 0.12f, dark); g3::pop();
                g3::push(); g3::translate(0.6f, 2.6f, -0.6f); g3::box(0.25f, 0.4f, 0.25f, acc); g3::pop();
                break; }
            case UnitKind::Infantry: {   // a squad: one little figure per man left, the ATGM gunner kneeling with a tube
                int men = u.men();
                Col uni = mixc(pri, {0.3f, 0.32f, 0.25f}, 0.55f);
                for (int k = 0; k < men; k++) {
                    float a = k * 2.4f + u.pos.x * 0.01f, r = 1.0f + (k % 3) * 1.1f;
                    float bob = std::fabs(std::sin(time * 8 + k)) * 0.1f * (len3(u.vel) > 0.1f ? 1.0f : 0.0f);
                    bool gunner = u.atgm && k == 0;
                    g3::push(); g3::translate(std::sin(a) * r, bob, std::cos(a) * r); g3::rotY(u.yaw);
                    float h = gunner ? 0.6f : 1.0f;
                    g3::push(); g3::translate(0, h * 0.55f, 0); g3::box(0.45f, h * 0.9f, 0.3f, uni); g3::pop();
                    g3::push(); g3::translate(0, h + 0.25f, 0); g3::box(0.3f, 0.3f, 0.3f, dark); g3::pop();
                    if (gunner) { g3::push(); g3::translate(0.25f, h + 0.25f, 0); g3::limb(g3::toWorld({0, 0, -0.8f}), g3::toWorld({0, 0, 0.8f}), 0.12f, 0.12f, {0.25f, 0.27f, 0.22f}); g3::pop(); }
                    g3::pop();
                }
                break; }
            case UnitKind::Heli: {   // a stealth helicopter: faceted, dark, with stub wings of missiles
                g3::rotY(u.yaw);
                float bank = std::clamp(u.vel.x * std::cos(u.yaw) - u.vel.z * std::sin(u.yaw), -20.0f, 20.0f) * 0.01f;
                g3::rotZ(bank);
                Col body = mixc(pri, {0.16f, 0.17f, 0.19f}, 0.7f);
                g3::push(); g3::rotY(0.785f); g3::ellipsoid(1.4f, 1.3f, 1.4f, 2, 4, body); g3::pop();
                g3::push(); g3::translate(0, 0, 1.2f); g3::box(1.8f, 1.6f, 3.4f, body); g3::translate(0, 0.25f, 1.9f); g3::box(1.0f, 0.7f, 1.2f, {0.1f, 0.12f, 0.14f}); g3::pop();
                g3::push(); g3::translate(0, 0.3f, -4.2f); g3::box(0.6f, 0.6f, 5.0f, body); g3::translate(0, 0.9f, -2.3f); g3::rotZ(0.4f); g3::box(0.15f, 1.6f, 1.2f, body); g3::pop();
                g3::push(); g3::translate(0, -0.3f, 0.4f); g3::box(5.0f, 0.2f, 0.9f, body); g3::pop();
                for (int s = -1; s <= 1; s += 2) { g3::push(); g3::translate(s * 2.2f, -0.6f, 0.4f); g3::limb(g3::toWorld({0, 0, -0.8f}), g3::toWorld({0, 0, 0.9f}), 0.18f, 0.18f, dark); g3::pop(); }
                g3::push(); g3::translate(0, 1.4f, 0.3f); g3::box(0.35f, 0.6f, 0.35f, body); g3::translate(0, 0.35f, 0); g3::rotY(time * 22);
                for (int k = 0; k < 2; k++) { g3::box(11, 0.07f, 0.45f, {0.12f, 0.12f, 0.12f}); g3::rotY(1.5708f); }
                g3::pop();
                break; }
            case UnitKind::Jet: {    // a stealth fighter: a faceted delta with canted twin tails
                g3::rotY(u.yaw);
                float turn = 0;
                g3::rotZ(turn);
                Col body = mixc(pri, {0.22f, 0.23f, 0.26f}, 0.7f);
                g3::prismY({0, 6.5f, 6.0f, -3.5f, 2.0f, -4.5f, -2.0f, -4.5f, -6.0f, -3.5f}, 0.35f, body);
                g3::push(); g3::translate(0, 0.45f, 1.0f); g3::box(1.8f, 0.7f, 8.0f, body); g3::translate(0, 0.45f, 2.0f); g3::box(0.8f, 0.4f, 1.6f, {0.6f, 0.45f, 0.15f}); g3::pop();
                for (int s = -1; s <= 1; s += 2) { g3::push(); g3::translate(s * 1.3f, 1.2f, -3.3f); g3::rotZ(-0.45f * s); g3::box(0.12f, 1.8f, 1.6f, body); g3::pop(); }
                g3::setEmissive(true); g3::push(); g3::translate(0, 0.4f, -3.2f); g3::box(1.2f, 0.4f, 0.3f, {1, 0.55f, 0.2f}); g3::pop(); g3::setEmissive(false);
                break; }
        }
    }
    // fires on the ground: a scorched patch
    for (auto& f : battle.fires) {
        g3::reset(); g3::translate(f.pos.x, 0.06f, f.pos.z); g3::setAlpha(0.55f); g3::setEmissive(true);
        float k = 0.6f + 0.4f * std::sin(time * 9 + f.pos.x);
        g3::frustum(f.r, f.r, 0.02f, 16, {0.55f * k, 0.18f * k, 0.03f});
        g3::setAlpha(1); g3::setEmissive(false);
    }
    // the hold zone
    if (battle.cfg.hold) {
        float r = battle.cfg.holdRadius;
        Col zc = battle.contested ? Col{1, 0.3f, 0.2f} : Col{0.95f, 0.75f, 0.2f};
        g3::reset(); g3::setEmissive(true);
        for (int i = 0; i < 40; i++) {
            float a = i * 6.2831853f / 40;
            g3::push(); g3::translate(std::sin(a) * r, 0.2f, std::cos(a) * r); g3::rotY(a); g3::box(3.5f, 0.3f, 0.6f, zc); g3::pop();
        }
        g3::push(); g3::translate(0, 6, 0); g3::box(0.4f, 12, 0.4f, {0.8f, 0.8f, 0.8f}); g3::translate(1.3f, 5, 0); g3::box(2.6f, 1.6f, 0.1f, zc); g3::pop();
        g3::setEmissive(false);
    }
    // orbital strikes: a pulsing warning ring, then the beam
    for (auto& st : battle.strikes) {
        float k = 0.5f + 0.5f * std::sin(time * 18);
        g3::reset(); g3::translate(st.target.x, 0.15f, st.target.z); g3::setEmissive(true); g3::setAlpha(0.35f + 0.3f * k);
        float r = ORBITAL_RADIUS * (0.3f + 0.7f * (1 - st.t / ORBITAL_DELAY));
        g3::frustum(r, r, 0.05f, 28, {1.0f, 0.25f, 0.15f});
        g3::setAlpha(1); g3::setEmissive(false);
    }
    BeginBlendMode(BLEND_ADDITIVE); rlDisableDepthMask();
    for (auto& b : beams) {
        float k = b.t / 0.7f;
        g3::reset(); g3::setEmissive(true); g3::translate(b.x, 300, b.z);
        g3::frustum(b.r * 0.55f * k, b.r * 0.35f * k, 600, 12, {0.5f * k, 0.8f * k, 1.0f * k});
        g3::frustum(b.r * 0.2f * k, b.r * 0.15f * k, 600, 8, {k, k, k});
        g3::setEmissive(false);
    }
    // shield shimmer on a hit
    for (auto& m : battle.mechs) {
        if (!m.alive || m.shieldFlash <= 0 || m.shieldMax <= 0) continue;
        const Chassis& c = chassisOf(m.design);
        float k = m.shieldFlash / 0.25f * (0.4f + 0.6f * m.shield / m.shieldMax);
        g3::reset(); g3::setEmissive(true); g3::translate(m.x, c.height * 0.5f, m.z);
        g3::ellipsoid(c.radius * 1.25f, c.height * 0.62f, c.radius * 1.35f, 6, 12, {0.10f * k, 0.35f * k, 0.55f * k});
        g3::setEmissive(false);
    }
    rlEnableDepthMask(); EndBlendMode();
    drawParticles(*this);
    EndMode3D();
}
