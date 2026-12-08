#include "game.hpp"
#include "settings.hpp"
#include "hulledit.hpp"
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "rlgl.h"
#include "paths.hpp"
#include "unitgfx.hpp"
#include "render.hpp"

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
                if (f.pos.y < f.size * 0.8f + 1 && f.size > 1.2f && decals.size() < 600) decals.push_back({f.pos.x, f.pos.z, f.size * 0.9f, frand(0, 6.28f), 60, 60, 0});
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
            float sens = 0.0022f * CFG.mouseSens;
            camYaw -= md.x * sens; camPitch = std::clamp(camPitch + md.y * sens * (CFG.invertY ? -1.0f : 1.0f), -0.12f, 1.1f);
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
            if (paused) continue;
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
}

// ------------------------------------------------------------ drawing
// A frame: the sun's shadow map (the solid world), the sky, the world lit per pixel, then sprites and glows, then
// the picture's post (render.cpp).
static float hash1(float x) { float h = std::sin(x * 127.1f) * 43758.5453f; return h - std::floor(h); }

// a lumpy boulder: an ellipsoid pushed in and out by noise, shaded smooth, in the rock material
static void boulder(float x, float z, float r, float h, float seed, Col c) {
    const int RG = 7, SG = 12;
    auto at = [&](int i, int j) {
        float p = 3.14159265f * i / RG, t = 6.2831853f * j / SG;
        float k = 1 + 0.22f * std::sin(t * 3 + seed) * std::sin(p * 2 + seed * 1.7f) + 0.12f * std::sin(t * 5 + seed * 3) * std::cos(p * 3);
        float y = std::cos(p) * h * k; if (y < -0.2f * h) y = -0.2f * h;   // sunk into the ground
        return V3{x + std::sin(t) * std::sin(p) * r * k, y + 0.15f * h, z + std::cos(t) * std::sin(p) * r * k * 0.9f};
    };
    std::vector<V3> P, N;
    V3 grid[RG + 1][SG];
    for (int i = 0; i <= RG; i++) for (int j = 0; j < SG; j++) grid[i][j] = at(i, j);
    auto nrm = [&](int i, int j) {
        V3 a = grid[std::min(i + 1, RG)][j] - grid[std::max(i - 1, 0)][j], b = grid[i][(j + 1) % SG] - grid[i][(j + SG - 1) % SG];
        V3 n = norm3(V3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x});
        V3 out = grid[i][j] - V3{x, 0.3f * h, z};
        return (n.x * out.x + n.y * out.y + n.z * out.z) < 0 ? n * -1.0f : n;
    };
    for (int i = 0; i < RG; i++) for (int j = 0; j < SG; j++) {
        int j2 = (j + 1) % SG;
        V3 q[4] = {grid[i][j], grid[i + 1][j], grid[i + 1][j2], grid[i][j2]};
        V3 n[4] = {nrm(i, j), nrm(i + 1, j), nrm(i + 1, j2), nrm(i, j2)};
        int T[6] = {0, 1, 2, 0, 2, 3};
        for (int k : T) { P.push_back(q[k]); N.push_back(n[k]); }
    }
    g3::push(); g3::setSpecial(2); g3::trisN(P, N, c); g3::pop();
}

// a ring of mountains far beyond the arena, rising and falling with layered noise
static void drawMountains(float seed, Col rock) {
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
        V3 a = G(i + 1, j) - G(i - 1, j), b = G(i, j + 1) - G(i, j - 1);
        V3 n = norm3(V3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x});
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

// a camera-facing soft sprite
static void sprite(V3 p, float s, Color c, V3 right, V3 up) {
    V3 a = p - right * s - up * s, b = p + right * s - up * s, cc = p + right * s + up * s, d = p - right * s + up * s;
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlTexCoord2f(0, 1); rlVertex3f(a.x, a.y, a.z); rlTexCoord2f(1, 1); rlVertex3f(b.x, b.y, b.z);
    rlTexCoord2f(1, 0); rlVertex3f(cc.x, cc.y, cc.z); rlTexCoord2f(0, 0); rlVertex3f(d.x, d.y, d.z);
}
static Color rgba(Col c, float a) { return {(unsigned char)std::clamp(c.r * 255, 0.f, 255.f), (unsigned char)std::clamp(c.g * 255, 0.f, 255.f), (unsigned char)std::clamp(c.b * 255, 0.f, 255.f), (unsigned char)std::clamp(a * 255, 0.f, 255.f)}; }

static void drawParticles(Game& g) {
    const Camera3D& cam = g.cam;
    V3 fwd = norm3(V3{cam.target.x - cam.position.x, cam.target.y - cam.position.y, cam.target.z - cam.position.z});
    V3 right = norm3(V3{fwd.z, 0, -fwd.x}) * -1.0f;
    V3 up = norm3(V3{right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x}) * -1.0f;
    if (up.y < 0) up = up * -1.0f;
    const rnd::Look& L = rnd::look();
    Texture2D tex = rnd::softSprite();
    rnd::unlit();
    rlDisableDepthMask();
    // smoke first (blended), lit by the sun from above and fogged, then the glows (added on)
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) BeginBlendMode(BLEND_ADDITIVE);
        rlSetTexture(tex.id);
        rlBegin(RL_QUADS);
        for (auto& q : g.parts) {
            if (q.glow != (pass == 1) || q.size <= 0.01f) continue;
            float k = q.life / q.maxLife;
            if (pass == 0) {
                float light = 0.55f + 0.45f * std::clamp(L.sunDir.y, 0.0f, 1.0f);
                Col c = rnd::fogged(q.pos, mulc(q.c, light * 1.35f));
                sprite(q.pos, q.size * 1.6f, rgba(c, std::clamp(k * 0.9f, 0.0f, 0.75f)), right, up);
            } else {
                Col c = mulc(q.c, 0.35f + 0.65f * k);
                sprite(q.pos, q.size * 1.9f, rgba(c, std::clamp(k * 1.6f, 0.0f, 1.0f)), right, up);
                sprite(q.pos, q.size * 0.7f, rgba(mixc(c, {1, 1, 1}, 0.6f), std::clamp(k * 2.0f, 0.0f, 1.0f)), right, up);
            }
        }
        rlEnd();
        rlSetTexture(0);
        if (pass == 1) EndBlendMode();
    }
    rlEnableDepthMask();
    rnd::lit();
}

static void drawShots(Game& g) {
    for (auto& p : g.battle.shots) {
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

static MechPose poseOf(const Mech& m, float t) {
    MechPose p; p.x = m.x; p.z = m.z; p.legYaw = m.legYaw; p.torsoYaw = m.torsoYaw; p.vx = m.vx; p.vz = m.vz; p.speed = m.speedNow;
    p.walkDist = m.walkDist; p.time = t; p.flash = m.hitFlash; p.wreck = !m.alive;
    p.heat01 = m.heat / std::max(1.0f, m.stats.heatCap);
    return p;
}

// the battlefield's light: the faction whose ground it is sets the place (desert or green country)
static rnd::Look battleLook(const Battle& b) {
    rnd::Look L;
    bool desert = b.cfg.enemyFaction == 1 || b.cfg.enemyFaction == 3;
    Rng r((uint64_t)b.cfg.seed * 31 + 7);
    float yaw = r.range(0, 6.283f), pitch = r.range(0.42f, 0.85f);
    L.sunDir = norm3({std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)});
    if (desert) {
        L.sun = {3.4f, 3.05f, 2.55f}; L.skyTop = {0.30f, 0.50f, 0.80f}; L.fog = {0.80f, 0.76f, 0.68f};
        L.ambSky = {0.55f, 0.58f, 0.66f}; L.ambGround = {0.50f, 0.40f, 0.28f};
        L.terrainB = {0.62f, 0.50f, 0.36f}; L.grass = 0; L.clouds = 0.22f; L.fogDensity = 0.00045f;
    } else {
        L.sun = {3.1f, 2.95f, 2.7f}; L.skyTop = {0.24f, 0.42f, 0.74f}; L.fog = {0.68f, 0.75f, 0.83f};
        L.ambSky = {0.45f, 0.55f, 0.72f}; L.ambGround = {0.28f, 0.30f, 0.20f};
        L.terrainB = {0.42f, 0.36f, 0.26f}; L.grass = 1; L.clouds = 0.5f; L.fogDensity = 0.0005f;
    }
    return L;
}
// the hangar: indoors, a dark bay with a strong key light from above and the floor's own colour round it
static rnd::Look hangarLook() {
    rnd::Look L;
    L.sky = false; L.backdrop = {0.035f, 0.045f, 0.06f};
    L.sunDir = norm3({-0.35f, 0.85f, 0.45f});
    L.sun = {2.6f, 2.55f, 2.45f};
    L.ambSky = {0.46f, 0.52f, 0.62f}; L.ambGround = {0.16f, 0.16f, 0.17f}; L.skyTop = {0.30f, 0.36f, 0.45f};
    L.fog = {0.035f, 0.045f, 0.06f}; L.fogDensity = 0.012f; L.fogHeight = 0.0001f;
    L.terrainB = {0.20f, 0.21f, 0.22f}; L.grass = 0;
    L.bloom = 0.45f; L.vignette = 0.5f;
    return L;
}

// the hangar bay round the treadmill: a concrete floor with markings, pillars and gantries, lights in the roof
static void drawHangarBay(float z0, const Chassis& c, bool shadowPass) {
    float span = std::max(40.0f, c.height * 5);
    g3::reset();
    if (!shadowPass) {
        g3::setSpecial(1); g3::setMaterial(0, 0.85f);
        g3::flat(0, z0, 260, 20, 0, {0.30f, 0.31f, 0.32f});
        g3::setSpecial(0);
        // painted bay lines and hazard edging (they scroll with the treadmill)
        float zz = std::floor(z0 / 12) * 12;
        g3::setMaterial(0, 0.7f);
        for (int s = -1; s <= 1; s += 2) {
            g3::push(); g3::translate(s * span * 0.32f, 0.02f, z0); g3::box(0.5f, 0.02f, 300, {0.85f, 0.68f, 0.18f}); g3::pop();
            for (int i = -12; i <= 12; i++) { g3::push(); g3::translate(s * (span * 0.32f + 1.0f), 0.025f, zz + i * 12); g3::rotY(0.6f); g3::box(0.6f, 0.02f, 2.2f, {0.08f, 0.08f, 0.08f}); g3::pop(); }
        }
    }
    // pillars and roof beams, both sides, every 24 m
    g3::setMaterial(0.55f, 0.45f);
    float pz = std::floor(z0 / 24) * 24;
    float roof = c.height * 2.2f + 10;
    for (int i = -5; i <= 5; i++) {
        float z = pz + i * 24;
        for (int s = -1; s <= 1; s += 2) {
            g3::push(); g3::translate(s * span * 0.62f, roof * 0.5f, z); g3::bevelBox(1.6f, roof, 1.6f, 0.2f, {0.22f, 0.24f, 0.27f}); g3::pop();
            g3::push(); g3::translate(s * span * 0.62f, 1.2f, z); g3::bevelBox(2.4f, 2.4f, 2.4f, 0.3f, {0.75f, 0.58f, 0.12f}); g3::pop();
        }
        if (shadowPass) continue;   // (the roof would shade the whole bay from the key light)
        g3::push(); g3::translate(0, roof, z); g3::bevelBox(span * 1.3f, 1.2f, 1.0f, 0.15f, {0.2f, 0.22f, 0.25f}); g3::pop();
        {   // a strip light under each beam
            g3::push(); g3::translate(0, roof - 0.8f, z); g3::setEmissive(true, 1.8f); g3::box(span * 0.5f, 0.15f, 0.4f, {0.85f, 0.92f, 1.0f}); g3::setEmissive(false); g3::pop();
        }
    }
    g3::reset();
}

void Game::draw3D() {
    if (mode != Mode::Battle) {
        const Chassis& c = chassisOf(design);
        if (hDist <= 0) hDist = c.height * 3.0f + 6;
        float dt = GetFrameTime();
        bool editing = mode == Mode::Hangar && hulledit::active();   // the hull editor: the walker stands still
        if (autoRotate && !editing && mode == Mode::Hangar && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) hYaw += dt * 0.25f;
        if (mode != Mode::Hangar) hYaw += dt * 0.2f;
        // treadmill: walk the mech forward so the legs animate
        MechPose p; p.time = time; p.legYaw = 0; p.torsoYaw = editing ? 0 : std::sin(time * 0.5f) * 0.25f;
        p.still = editing; p.plateView = editing && hulledit::plateView();
        MechStats st = computeStats(design);
        float sp = editing ? 0 : (walkPreview || mode != Mode::Hangar) ? std::min(st.speed, 8.5f) : 0;
        p.vz = sp; p.speed = sp; hWalkZ += sp * dt; p.z = hWalkZ; p.walkDist = hWalkZ;
        if (hWalkZ > 300) { for (auto& f : hVis.feet) { f.planted.z -= 300; f.from.z -= 300; f.to.z -= 300; } hWalkZ -= 300; p.z = hWalkZ; }
        updateGait(hVis, design, p, dt);
        p.vx = 0;
        std::vector<bool> none; p.hpDestroyed = &none;
        Vector3 tgt = {0, editing ? c.hullY : c.height * 0.42f, hWalkZ};   // (shaping the hull: look at the hull)
        if (mode == Mode::CampHub) {   // the operations panel covers the left: frame the walker to the right of it
            float k = hDist * 0.42f;
            tgt.x -= std::cos(hYaw) * k; tgt.z += std::sin(hYaw) * k;
        }
        cam.position = {tgt.x + std::sin(hYaw) * std::cos(hPitch) * hDist, tgt.y + std::sin(hPitch) * hDist, tgt.z + std::cos(hYaw) * std::cos(hPitch) * hDist};
        cam.target = tgt; cam.up = {0, 1, 0}; cam.fovy = 38; cam.projection = CAMERA_PERSPECTIVE;
        rnd::begin(cam, hangarLook(), time);
        float roof = c.height * 2.2f + 10;
        rnd::setLights({{{0, roof - 2, hWalkZ + 10}, roof * 2.5f, {6, 6.5f, 7}}, {{0, roof - 2, hWalkZ - 14}, roof * 2.5f, {5, 5.5f, 6}},
                        {{-c.hullW * 3, 2, hWalkZ + c.hullL * 2}, 30, {2.0f, 1.2f, 0.4f}}});
        rnd::shadows({0, c.height * 0.4f, hWalkZ}, std::max(40.0f, c.height * 6), [&] { g3::reset(); drawMech(design, hVis, p); drawHangarBay(hWalkZ, c, true); });
        rnd::beginMain();
        drawHangarBay(hWalkZ, c, false);
        g3::reset();
        drawMech(design, hVis, p);
        rnd::endMain();
        rnd::post();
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
    // keep the camera out of the rocks: pull it in toward the walker until it's clear
    for (int it = 0; it < 24; it++) {
        bool inside = false;
        for (auto& o : battle.obstacles) {
            float dx = cam.position.x - o.x, dz = cam.position.z - o.z, rr = o.r * 1.45f + 1.0f;
            if (dx * dx + dz * dz < rr * rr && cam.position.y < o.h * 1.1f + 1.5f) { inside = true; break; }
        }
        if (!inside) break;
        cam.position.x += (look.x - cam.position.x) * 0.12f; cam.position.z += (look.z - cam.position.z) * 0.12f;
        cam.position.y += (look.y + 2 - cam.position.y) * 0.12f;
    }
    cam.up = {0, 1, 0}; cam.fovy = CFG.fov; cam.projection = CAMERA_PERSPECTIVE;
    rnd::Look L = battleLook(battle);
    bool desert = L.grass < 0.5f;
    rnd::begin(cam, L, time);
    // lights: the brightest flashes near the camera
    {
        std::vector<std::pair<float, rnd::Light>> cand;
        V3 cp3{cam.position.x, cam.position.y, cam.position.z};
        for (auto& q : parts) {
            if (!q.glow || q.size < 0.4f) continue;
            float k = q.life / q.maxLife, br = q.size * k;
            float d = len3(q.pos - cp3);
            cand.push_back({br * 200 / (d + 30), {q.pos, 6 + q.size * 7, mulc(q.c, 6 * k * std::min(3.0f, q.size))}});
        }
        for (auto& f : battle.fires) cand.push_back({f.r * 2 / (len3(f.pos - cp3) / 100 + 1), {{f.pos.x, 2.5f, f.pos.z}, f.r * 3 + 8, {5, 2.0f, 0.5f}}});
        std::sort(cand.begin(), cand.end(), [](auto& a, auto& b) { return a.first > b.first; });
        std::vector<rnd::Light> ls;
        for (size_t i = 0; i < cand.size() && i < 8; i++) ls.push_back(cand[i].second);
        rnd::setLights(ls);
    }
    float arena = battle.cfg.arena;
    Col rockC = desert ? Col{0.62f, 0.50f, 0.38f} : Col{0.48f, 0.47f, 0.44f};
    auto drawSolids = [&](bool shadowPass) {
        // rocks
        int oi = 0;
        for (auto& o : battle.obstacles) {
            float s = hash1(o.x * 0.13f + o.z * 0.07f + oi);
            boulder(o.x, o.z, o.r, o.h * 0.6f, s * 20, mulc(rockC, 0.85f + 0.3f * s));
            if (o.h > o.r * 1.2f) boulder(o.x + o.r * 0.3f, o.z - o.r * 0.2f, o.r * 0.6f, o.h * 0.95f, s * 31, mulc(rockC, 0.8f + 0.25f * s));
            oi++;
        }
        // arena edge markers: posts with a lamp
        for (int i = -12; i <= 12; i++) for (int s = 0; s < 4; s++) {
            float u = i * arena / 12.0f; g3::reset();
            float x = s == 0 ? u : s == 1 ? u : s == 2 ? -arena : arena, z = s == 0 ? -arena : s == 1 ? arena : u;
            g3::translate(x, 2.5f, z); g3::setMaterial(0.6f, 0.4f); g3::bevelBox(0.5f, 5, 0.5f, 0.08f, {0.25f, 0.26f, 0.28f});
            if (!shadowPass) { g3::translate(0, 2.6f, 0); g3::setEmissive(true, 2.0f); g3::box(0.35f, 0.25f, 0.35f, {1.0f, 0.6f, 0.15f}); g3::setEmissive(false); }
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
        for (auto& a : battle.aircraft) drawBomber(a);
        for (auto& u : battle.units) if (u.alive) drawUnit(u, time);
    };
    V3 focus = {pl->x + dir.x * 45, 0, pl->z + dir.z * 45};
    rnd::shadows(focus, 170, [&] { drawSolids(true); });
    rnd::beginMain();
    // the ground, far out to the hills, and the hills
    Col ga = desert ? Col{0.76f, 0.64f, 0.45f} : Col{0.36f, 0.44f, 0.24f};
    g3::reset(); g3::setSpecial(1); g3::setMaterial(0, 0.95f);
    g3::flat(std::round(cam.position.x / 60) * 60, std::round(cam.position.z / 60) * 60, 1500, 60, 0, ga);
    g3::reset();
    drawMountains((float)battle.cfg.seed, desert ? Col{0.70f, 0.58f, 0.44f} : Col{0.50f, 0.52f, 0.50f});
    // marks on the ground: scorch marks and footprints, soft-edged and fading
    {
        rnd::unlit();
        rlDisableDepthMask();
        rlSetTexture(rnd::softSprite().id);
        rlBegin(RL_QUADS);
        for (auto& d : decals) {
            float k = std::min(1.0f, d.life / (d.maxLife * 0.3f));
            float cy = std::cos(d.yaw), sy2 = std::sin(d.yaw);
            auto mark = [&](float r, float lng, Col c, float a, float y) {
                V3 ax = {cy * r, 0, -sy2 * r}, az = {sy2 * lng, 0, cy * lng};
                V3 cen = {d.x, y, d.z};
                Color cc = rgba(rnd::fogged(cen, c), a);
                V3 q[4] = {cen - ax - az, cen + ax - az, cen + ax + az, cen - ax + az};
                float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
                rlColor4ub(cc.r, cc.g, cc.b, cc.a);
                for (int j = 0; j < 4; j++) { rlTexCoord2f(uv[j][0], uv[j][1]); rlVertex3f(q[j].x, q[j].y, q[j].z); }
            };
            if (d.kind == 0) { mark(d.r * 1.8f, d.r * 1.8f, {0.10f, 0.085f, 0.07f}, 0.55f * k, 0.05f); mark(d.r * 1.1f, d.r * 1.1f, {0.03f, 0.03f, 0.03f}, 0.75f * k, 0.06f); }
            else mark(d.r * 1.1f, d.r * 1.5f, mulc(ga, 0.45f), 0.5f * k, 0.04f);
        }
        rlEnd();
        rlSetTexture(0);
        rlEnableDepthMask();
        rnd::lit();
    }
    drawSolids(false);
    drawShots(*this);
    // fires on the ground: a glowing patch
    for (auto& f : battle.fires) {
        g3::reset(); g3::translate(f.pos.x, 0.06f, f.pos.z); g3::setAlpha(0.6f); g3::setEmissive(true, 0.8f);
        float k = 0.6f + 0.4f * std::sin(time * 9 + f.pos.x);
        g3::frustum(f.r, f.r, 0.02f, 16, {0.55f * k, 0.18f * k, 0.03f});
        g3::setAlpha(1); g3::setEmissive(false);
    }
    // the hold zone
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
    // orbital strikes: a pulsing warning ring, then the beam
    for (auto& st : battle.strikes) {
        float k = 0.5f + 0.5f * std::sin(time * 18);
        g3::reset(); g3::translate(st.target.x, 0.15f, st.target.z); g3::setEmissive(true, 1.5f); g3::setAlpha(0.35f + 0.3f * k);
        float r = ORBITAL_RADIUS * (0.3f + 0.7f * (1 - st.t / ORBITAL_DELAY));
        g3::frustum(r, r, 0.05f, 28, {1.0f, 0.25f, 0.15f});
        g3::setAlpha(1); g3::setEmissive(false);
    }
    BeginBlendMode(BLEND_ADDITIVE); rlDisableDepthMask();
    for (auto& b : beams) {
        float k = b.t / 0.7f;
        g3::reset(); g3::setEmissive(true, 3.0f); g3::translate(b.x, 300, b.z);
        g3::frustum(b.r * 0.55f * k, b.r * 0.35f * k, 600, 12, {0.5f * k, 0.8f * k, 1.0f * k});
        g3::frustum(b.r * 0.2f * k, b.r * 0.15f * k, 600, 8, {k, k, k});
        g3::setEmissive(false);
    }
    // shield shimmer on a hit
    for (auto& m : battle.mechs) {
        if (!m.alive || m.shieldFlash <= 0 || m.shieldMax <= 0) continue;
        const Chassis& c = chassisOf(m.design);
        float k = m.shieldFlash / 0.25f * (0.4f + 0.6f * m.shield / m.shieldMax);
        g3::reset(); g3::setEmissive(true, 0.6f); g3::translate(m.x, c.height * 0.5f, m.z);
        Col sc = m.stats.shieldMirror ? Col{0.50f * k, 0.44f * k, 0.30f * k} : Col{0.10f * k, 0.35f * k, 0.55f * k};   // Kagami: a silver-gold sheen
        g3::ellipsoid(c.radius * 1.25f, c.height * 0.62f, c.radius * 1.35f, 10, 20, sc);
        g3::setEmissive(false);
    }
    rlEnableDepthMask(); EndBlendMode();
    drawParticles(*this);
    rnd::endMain();
    rnd::post();
}
