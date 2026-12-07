#include <cstdio>
#include <cmath>
#include "sim.hpp"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static MechDesign sample(FactionId f, ChassisId c, const char* w, int size = -1) {
    MechDesign d; d.faction = (int)f; d.legType = (int)c; d.size = size >= 0 ? size : defaultSize((int)c); applyLivery(d, f);
    const Chassis& ch = chassisOf(d);
    for (int i = 0; i < (int)ch.hardpoints.size(); i++) {
        const WeaponDef* wd = findWeapon(w);
        setMount(d, i, wd->size <= ch.hardpoints[i].size ? w : "mg20");
    }
    return d;
}

int main() {
    // leg layout and size are separate: 2/3/4/6/8 legs at any size
    int legs[5] = {2, 3, 4, 6, 8};
    for (int i = 0; i < CHASSIS_COUNT; i++) for (int z = 0; z < SIZE_COUNT; z++) {
        const Chassis& c = chassis(i, z);
        CHECK(c.legs == legs[i], "leg counts");
        if (z) CHECK(c.mass > chassis(i, z - 1).mass && c.armor > chassis(i, z - 1).armor && c.speed < chassis(i, z - 1).speed, "bigger sizes are heavier, tougher, slower");
        if (i) { const Chassis& f = chassis(i - 1, z);   // more legs: more load and a steadier aim, but slower
            CHECK(c.maxMass > f.maxMass && c.stability > f.stability && c.speed < f.speed, "legs trade speed for load and aim");
            CHECK(c.hardpoints.size() >= f.hardpoints.size(), "more legs never lose hardpoints"); }
    }
    CHECK(chassis(0, 3).mass > chassis(4, 0).mass * 5, "a super-heavy biped outweighs a light octopod");
    // every faction signature weapon exists and is exclusive
    for (int f = 0; f < FACTION_COUNT; f++) {
        const WeaponDef* w = findWeapon(faction(f).signatureWeapon);
        CHECK(w && w->exclusive == f, "signature weapon");
    }
    // stats: more guns, more mass; overload slows
    MechDesign a; a.legType = (int)ChassisId::Quad; a.size = 1; MechStats s0 = computeStats(a);
    setMount(a, 0, "hac"); MechStats s1 = computeStats(a);
    CHECK(s1.mass > s0.mass && s1.dps > s0.dps, "weapon adds mass and dps");
    for (int i = 0; i < 5; i++) setMount(a, i, "rail");
    CHECK(computeStats(a).speed < s1.speed, "overload slows");
    // json round trip
    MechDesign b = sample(FactionId::Pact, ChassisId::Hexapod, "hlaser"), c;
    b.name = "Test"; b.primary[0] = 0.25f;
    CHECK(designFromJson(designToJson(b), c) && c.name == "Test" && c.mounts.size() == b.mounts.size() && std::fabs(c.primary[0] - 0.25f) < 1e-5f, "json round trip");
    CHECK(!designFromJson("not json", c), "bad json rejected");
    CHECK(c.legType == b.legType && c.size == b.size, "json keeps legs and size");
    { MechDesign old; CHECK(designFromJson("{\"chassis\": 4}", old) && old.legType == 4 && old.size == 3, "old saves: octopod was super-heavy"); }
    // auto designs are legal and not badly overweight, for every faction and chassis
    Rng rng(5);
    for (int f = 0; f < FACTION_COUNT; f++) for (int ch = 0; ch < CHASSIS_COUNT; ch++) for (int z = 0; z < SIZE_COUNT; z++) {
        MechDesign d = autoDesign((FactionId)f, (ChassisId)ch, (SizeId)z, rng, 1);
        for (auto& m : d.mounts) { const WeaponDef* w = findWeapon(m.weapon); CHECK(w && w->size <= chassis(ch, z).hardpoints[m.hardpoint].size && weaponAllowed(*w, (FactionId)f), "auto weapon legal"); }
        CHECK(computeStats(d).loadRatio < 1.1f, "auto design load");
        CHECK(computeStats(d).weapons > 0, "auto design armed");
    }
    // battle: two AI-like sides settle; deterministic with the same seed
    for (int run = 0; run < 2; run++) {
        BattleConfig cfg; cfg.player = sample(FactionId::Tianxia, ChassisId::Hexapod, "hac"); cfg.enemyFaction = 2; cfg.enemyCount = 3; cfg.seed = 7;
        Battle b2; b2.init(cfg);
        PlayerInput in; in.hasAim = false;
        int steps = 0;
        for (; steps < 60 * 240 && b2.winner < 0; steps++) {
            Mech* p = b2.player();
            // the "player" just stands still and shoots whatever is nearest
            float best = 1e9f; for (auto& m : b2.mechs) if (m.team == 1 && m.alive) { float d = std::hypot(m.x - p->x, m.z - p->z); if (d < best) { best = d; in.aimPoint = {m.x, 6, m.z}; in.aimYaw = std::atan2(m.x - p->x, m.z - p->z); } }
            in.hasAim = true; in.fire1 = in.fire2 = true;
            b2.step(1.0f / 60, in);
        }
        printf("run %d: winner=%d after %.1fs, player armor %.0f/%.0f\n", run, b2.winner, b2.time, b2.player()->armor, b2.player()->armorMax);
        CHECK(b2.winner >= 0, "battle ends");
        static float t0; if (run == 0) t0 = b2.time; else CHECK(std::fabs(t0 - b2.time) < 1e-3f, "deterministic");
    }
    // Tahaluf wrecks hurt neighbours
    { BattleConfig cfg; cfg.player = sample(FactionId::Tianxia, ChassisId::Quad, "ac40"); cfg.enemyFaction = 1; cfg.enemyCount = 2; Battle bb; bb.init(cfg);
      CHECK(faction(1).tech.deathBlast > 0 && faction(0).tech.deathBlast == 0, "death blast is Tahaluf"); }
    // the owner's faction brief
    CHECK(findWeapon("rail")->exclusive == (int)FactionId::Tianxia, "railguns are Tianxia only");
    CHECK(faction(FactionId::Pact).tech.orbital && faction(FactionId::Pact).tech.airSupport, "NATO has orbital and air support");
    for (int f = 0; f < FACTION_COUNT; f++) if (f != (int)FactionId::Pact) CHECK(!faction(f).tech.orbital && !faction(f).tech.airSupport, "only NATO calls support");
    { auto& co = faction(FactionId::Pact).tech; auto& ec = faction(FactionId::Tianxia).tech; auto& bo = faction(FactionId::GranColombia).tech;
      auto& au = faction(FactionId::Sankofa).tech; auto& ta = faction(FactionId::Tahaluf).tech;
      CHECK(co.shield > 1 && ec.shield > 1 && co.armor < 1 && ec.armor < 1 && co.missile > 1 && ec.missile > 1, "NATO/Tianxia: shields up, armour down, missiles up");
      CHECK(ec.cannon > co.cannon && co.cannon == 1.0f, "Tianxia cannons beat NATO's middle-of-the-road ones");
      CHECK(bo.cannon > ec.cannon && bo.energy > 1.2f && bo.armor < 1 && bo.shield < 1, "Bolivar glass cannon");
      CHECK(au.armor > 1.2f && ta.armor > 1.2f && au.shield < 1 && ta.shield < 1 && au.energy < 1 && ta.energy < 1, "Africa/Middle East: armour up, shields and energy down");
      for (int f = 0; f < FACTION_COUNT; f++) CHECK(faction(f).tech.missile <= au.missile && faction(f).tech.missile <= ta.missile, "Africa/Middle East strongest missiles"); }
    for (int f = 0; f < FACTION_COUNT; f++) if (f != (int)FactionId::Sankofa) {
        CHECK(faction(f).techLevel > faction(FactionId::Sankofa).techLevel, "Sankofa is the lowest tech");
        CHECK(faction(f).tech.cost > faction(FactionId::Sankofa).tech.cost, "Sankofa is the cheapest");
        CHECK(fieldedCount(3, f, true) <= fieldedCount(3, (int)FactionId::Sankofa, true), "Sankofa fields the most walkers"); }
    // shields soak damage before armour; lasers strip them faster than bullets
    { BattleConfig cfg; cfg.player = sample(FactionId::Pact, ChassisId::Quad, "ac40"); cfg.enemyCount = 1; cfg.budget = false;
      Battle bb; bb.init(cfg); Mech& p = bb.mechs[0];
      CHECK(p.shield > 0, "shield up");
      float a0 = p.armor; Projectile pr; pr.owner = 1; pr.team = 1; pr.damage = 50; pr.src = FireKind::Bullet;
      pr.prev = {p.x, 5, p.z - 6}; pr.pos = pr.prev; pr.vel = {0, 0, 600}; pr.life = 1; bb.shots.push_back(pr);
      PlayerInput in; bb.step(1.0f / 60, in);
      CHECK(p.armor == a0 && p.shield < p.shieldMax, "shield takes the hit");
      CHECK(vsShield(FireKind::Beam) > vsShield(FireKind::Bullet), "lasers better against shields"); }
    // an orbital strike lands and hurts
    { BattleConfig cfg; cfg.player = sample(FactionId::Pact, ChassisId::Quad, "ac40"); cfg.enemyCount = 1; cfg.budget = false; cfg.enemyFaction = 3;
      Battle bb; bb.init(cfg); bb.mechs[0].orbitalCd = 0; Mech& e = bb.mechs[1]; float ex = e.x, ez = e.z;
      float hp0 = e.shield + e.armor + e.structure;
      CHECK(bb.callOrbital(bb.mechs[0], {e.x, 0, e.z}), "orbital called");
      CHECK(!bb.callOrbital(bb.mechs[0], {e.x, 0, e.z}), "orbital on cooldown");
      PlayerInput in; for (int i = 0; i < 200; i++) { e.x = ex; e.z = ez; bb.step(1.0f / 60, in); }
      CHECK(e.shield + e.armor + e.structure < hp0 - 200, "orbital hurts"); }
    // arc solver
    { float p; CHECK(solveArc(170, 21.5f, 300, 0, p) && p > 0.1f, "arc solves"); CHECK(!solveArc(100, 21.5f, 2000, 0, p), "arc out of range"); }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
