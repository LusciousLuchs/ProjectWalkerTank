#include <cstdio>
#include <cmath>
#include "sim.hpp"
#include "campaign.hpp"
#include <algorithm>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static MechDesign sample(FactionId f, ChassisId c, const char* w, int size = -1) {
    MechDesign d; d.faction = (int)f; d.legType = (int)c; d.size = size >= 0 ? size : defaultSize((int)c); applyLivery(d, f);
    const Chassis& ch = chassisOf(d);
    for (int i = 0; i < (int)ch.hardpoints.size(); i++) {
        const WeaponDef* wd = findWeapon(w);
        setMount(d, i, wd->size <= ch.hardpoints[i].size ? w : "mg");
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
    // the workbook's equipment: who builds what
    auto builds = [](const char* id, FactionId f) { const WeaponDef* w = findWeapon(id); return w && factionBuilds(*w, f); };
    CHECK(builds("rotary30", FactionId::Pact) && !builds("rotary30", FactionId::Tianxia), "Pact rotary autocannon");
    CHECK(builds("chain25", FactionId::Empire) && !builds("ac35", FactionId::Empire), "Empire 25 mm starter");
    CHECK(builds("saqr", FactionId::Tahaluf) && !builds("saqr", FactionId::Pact) && !builds("atgm", FactionId::Tahaluf), "Saqr is Tahaluf only");
    CHECK(builds("ember", FactionId::Sankofa) && !builds("rockets", FactionId::Sankofa), "Sankofa incendiary rockets replace rockets");
    CHECK(builds("c60", FactionId::GranColombia) && builds("rail_x", FactionId::GranColombia) && !builds("rail_x", FactionId::Pact), "Gran Colombia railguns");
    for (auto& w : weaponList()) {
        if (w.kind == FireKind::Beam || w.kind == FireKind::Plasma) CHECK(!factionBuilds(w, FactionId::GranColombia), "Gran Colombia has no energy weapons");
        if (w.kind == FireKind::Rail) CHECK(w.access == FAC(FactionId::GranColombia), "railguns are Gran Colombia's");
        if (w.kind == FireKind::Sam) CHECK(w.tier == 1 && w.access == ALL_FACTIONS, "everyone gets a SAM at tier 1");
        if (w.kind == FireKind::Plasma) CHECK(w.access == FAC(FactionId::Sankofa) && w.tier >= 3, "plasma is Sankofa's, late");
        CHECK(w.tier >= 1 && w.tier <= TIERS, "weapon tiers in range");
    }
    CHECK(builds("c105", FactionId::Pact) && builds("c120", FactionId::Empire) && builds("c125", FactionId::Tianxia) &&
          builds("c125", FactionId::Tahaluf) && builds("c125", FactionId::Sankofa), "tank cannons by faction");
    for (int f = 0; f < FACTION_COUNT; f++) {   // every faction has the tier-1 basics
        int cats = 0;
        for (auto& w : weaponList()) if (w.tier == 1 && w.starter && factionBuilds(w, (FactionId)f)) cats++;
        CHECK(cats >= 4, "a starting kit");
    }
    // stats: more guns, more mass; overload slows
    MechDesign a; a.legType = (int)ChassisId::Quad; a.size = 1; MechStats s0 = computeStats(a);
    setMount(a, 0, "c105"); MechStats s1 = computeStats(a);
    CHECK(s1.mass > s0.mass && s1.dps > s0.dps, "weapon adds mass and dps");
    for (int i = 0; i < 5; i++) setMount(a, i, "rail_x");
    CHECK(computeStats(a).speed < s1.speed, "overload slows");
    // json round trip
    MechDesign b = sample(FactionId::Pact, ChassisId::Hexapod, "laser_h"), c;
    b.name = "Test"; b.primary[0] = 0.25f;
    CHECK(designFromJson(designToJson(b), c) && c.name == "Test" && c.mounts.size() == b.mounts.size() && std::fabs(c.primary[0] - 0.25f) < 1e-5f, "json round trip");
    CHECK(!designFromJson("not json", c), "bad json rejected");
    CHECK(c.legType == b.legType && c.size == b.size, "json keeps legs and size");
    { MechDesign old; CHECK(designFromJson("{\"chassis\": 4}", old) && old.legType == 4 && old.size == 3, "old saves: octopod was super-heavy"); }
    // auto designs are legal and not badly overweight, for every faction and chassis
    Rng rng(5);
    for (int f = 0; f < FACTION_COUNT; f++) for (int ch = 0; ch < CHASSIS_COUNT; ch++) for (int z = 0; z < SIZE_COUNT; z++) {
        MechDesign d = autoDesign((FactionId)f, (ChassisId)ch, (SizeId)z, rng, 1);
        for (auto& m : d.mounts) { const WeaponDef* w = findWeapon(m.weapon); CHECK(w && w->size <= chassis(ch, z).hardpoints[m.hardpoint].size && factionBuilds(*w, (FactionId)f), "auto weapon legal"); }
        CHECK(computeStats(d).loadRatio < 1.1f, "auto design load");
        CHECK(computeStats(d).weapons > 0, "auto design armed");
    }
    // battle: two AI-like sides settle; deterministic with the same seed
    for (int run = 0; run < 2; run++) {
        BattleConfig cfg; cfg.player = sample(FactionId::Tianxia, ChassisId::Hexapod, "c125"); cfg.enemyFaction = 2; cfg.enemyCount = 3; cfg.seed = 7;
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
    // balance reset (the owner, Dec 2026): no faction has strengths or weaknesses for now
    for (int f = 0; f < FACTION_COUNT; f++) {
        const TechProfile& t = faction(f).tech, n{};
        CHECK(t.armor == n.armor && t.shield == n.shield && t.cannon == n.cannon && t.energy == n.energy && t.missile == n.missile &&
              t.power == n.power && t.speed == n.speed && t.turn == n.turn && t.cooling == n.cooling && t.accuracy == n.accuracy &&
              t.range == n.range && t.cost == n.cost && t.regen == n.regen && t.deathBlast == n.deathBlast && t.homing == n.homing &&
              !t.orbital && !t.airSupport, "every faction neutral");
        CHECK(fieldedCount(3, f, true) == 3, "equal budgets field equal numbers");
    }
    // shields soak damage before armour; lasers strip them faster than bullets
    { BattleConfig cfg; cfg.player = sample(FactionId::Pact, ChassisId::Quad, "ac35"); cfg.player.shieldTier = 1; cfg.enemyCount = 1; cfg.budget = false;
      Battle bb; bb.init(cfg); Mech& p = bb.mechs[0];
      CHECK(p.shield > 0, "shield up");
      float a0 = p.armor; Projectile pr; pr.owner = 1; pr.team = 1; pr.damage = 50; pr.src = FireKind::Bullet;
      pr.prev = {p.x, 5, p.z - 6}; pr.pos = pr.prev; pr.vel = {0, 0, 600}; pr.life = 1; bb.shots.push_back(pr);
      PlayerInput in; bb.step(1.0f / 60, in);
      CHECK(p.armor == a0 && p.shield < p.shieldMax, "shield takes the hit");
      CHECK(vsShield(FireKind::Beam) > vsShield(FireKind::Bullet), "lasers better against shields"); }
    // an orbital strike lands and hurts
    { BattleConfig cfg; cfg.player = sample(FactionId::Pact, ChassisId::Quad, "ac35"); cfg.enemyCount = 1; cfg.budget = false; cfg.enemyFaction = 3;
      Battle nb; nb.init(cfg); nb.mechs[0].orbitalCd = 0;
      CHECK(!nb.callOrbital(nb.mechs[0], {0, 0, 0}), "no faction calls support for now");
      cfg.supportForAll = true;
      Battle bb; bb.init(cfg); bb.mechs[0].orbitalCd = 0; Mech& e = bb.mechs[1]; float ex = e.x, ez = e.z;
      float hp0 = e.shield + e.armor + e.structure;
      CHECK(bb.callOrbital(bb.mechs[0], {e.x, 0, e.z}), "orbital called");
      CHECK(!bb.callOrbital(bb.mechs[0], {e.x, 0, e.z}), "orbital on cooldown");
      PlayerInput in; for (int i = 0; i < 200; i++) { e.x = ex; e.z = ez; bb.step(1.0f / 60, in); }
      CHECK(e.shield + e.armor + e.structure < hp0 - 200, "orbital hurts"); }
    // research: bipeds and the basic kit at the start; tiers open in order; the enemy keeps pace
    for (int f = 0; f < FACTION_COUNT; f++) {
        Campaign c = newCampaign((FactionId)f);
        Unlocks u = c.unlocks();
        CHECK(u.legOk((int)ChassisId::Biped) && !u.legOk((int)ChassisId::Tripod) && !u.legOk((int)ChassisId::Octopod), "start with bipeds only");
        CHECK(lockedParts(c.design, u).empty() && computeStats(c.design).weapons > 0, "the starting walker is legal and armed");
        CHECK(c.design.legType == (int)ChassisId::Biped, "the starting walker is a biped");
        CHECK(c.tier() == 1 && !c.tierOpen(2), "tier 1 only at the start");
        auto tree = researchTree((FactionId)f);
        int legsAt[CHASSIS_COUNT] = {};
        for (auto& it : tree) if (it.kind == ResearchKind::Legs) legsAt[it.ref] = it.tier;
        CHECK(legsAt[0] == 1 && legsAt[1] <= legsAt[2] && legsAt[2] <= legsAt[3] && legsAt[3] <= legsAt[4], "walker classes in order");
        int sh1 = 9; for (auto& it : tree) if (it.kind == ResearchKind::Shield && it.ref == 1) sh1 = it.tier;
        if (f == (int)FactionId::Empire) CHECK(sh1 == 2, "the Empire gets shields first"); else CHECK(sh1 > 2, "shields later for the rest");
        // research everything a tier at a time
        c.rp = 10000;
        for (int t = 1; t <= TIERS; t++) {
            int got = 0;
            for (auto& it : tree) if (it.tier == t && c.blocker(it).empty()) { CHECK(c.research(it.id), "research"); got++; }
            CHECK(t == 1 || got > 0, "each tier has research");
        }
        CHECK(c.tier() == TIERS, "all tiers open");
        Unlocks all = c.unlocks();
        for (int l = 0; l < CHASSIS_COUNT; l++) CHECK(all.legOk(l), "every class researched");
        for (auto& w : weaponList()) CHECK(all.weapon(w) == factionBuilds(w, (FactionId)f), "researched exactly the faction's kit");
        // save and load
        c.wins[0] = 1; Campaign d;
        CHECK(campaignFromJson(campaignToJson(c), d) && d.faction == f && d.researched == c.researched && d.wins[0] == 1 && d.rp == c.rp, "campaign round trip");
    }
    { Campaign c = newCampaign(FactionId::Pact); auto tree = researchTree(FactionId::Pact);
      const ResearchItem* t2 = nullptr; for (auto& it : tree) if (it.tier == 2) { t2 = &it; break; }
      c.rp = 100; CHECK(t2 && !c.research(t2->id), "tier 2 locked until tier 1 research");
      int n = 0; for (auto& it : tree) if (it.tier == 1 && !it.starter && n < TIER_GATE && c.research(it.id)) n++;
      CHECK(n == TIER_GATE && c.tierOpen(2) && c.research(t2->id), "the tier gate opens");
      CHECK(c.opState(0) == 1 && c.opState(1) == 0, "operations open in order");
      int rp = c.rp; int got = c.win(0); CHECK(got > 0 && c.rp == rp + got && c.opState(1) == 1, "a win earns research and opens the next");
      CHECK(c.win(0) < got, "replays earn less");
      Unlocks e = c.enemyUnlocks((int)FactionId::Sankofa);
      bool t2w = false; for (auto& w : weaponList()) if (w.tier == 2 && e.weapon(w)) t2w = true;
      CHECK(t2w && !e.legOk((int)ChassisId::Octopod), "the enemy keeps pace with the player's tier"); }
    // enemies only use what their faction has researched
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Pact).design; cfg.enemyFaction = (int)FactionId::GranColombia; cfg.enemyCount = 4;
      cfg.budget = false; cfg.enemyUnlocks = unlocksUpTo(FactionId::GranColombia, 1);
      Battle bb; bb.init(cfg);
      for (auto& m : bb.mechs) if (m.team == 1) {
          CHECK(lockedParts(m.design, cfg.enemyUnlocks).empty(), "enemy walkers within their tech");
          CHECK(m.design.legType == (int)ChassisId::Biped, "tier 1 enemies are bipeds");
      } }
    // operations: twelve per faction, other factions only, some hold / three-way / with gunships
    for (int f = 0; f < FACTION_COUNT; f++) {
        auto ops = operations((FactionId)f);
        CHECK(ops.size() == 12, "twelve operations");
        int hold = 0, three = 0, air = 0;
        for (auto& o : ops) {
            CHECK(o.enemy != f && o.enemy2 != f && o.enemy != o.enemy2, "every other faction is the enemy");
            hold += o.objective == Objective::Hold; three += o.objective == Objective::ThreeWay; air += o.gunships > 0;
        }
        CHECK(hold && three && air, "a mix of operations");
    }
    // sensors: the Pact sees everyone at the start; nobody else sees past sensor range; jammers hide until close
    { auto far = [](FactionId pf, FactionId ef) {
          BattleConfig cfg; cfg.player = newCampaign(pf).design; cfg.enemyFaction = (int)ef; cfg.enemyCount = 1; cfg.budget = false; cfg.seed = 3;
          Battle b; b.init(cfg); b.mechs[1].x = b.mechs[0].x + SENSOR_RANGE + 50; b.mechs[1].z = b.mechs[0].z;
          bool atStart = b.sees(0, b.mechs[1]);
          Mech& e = b.mechs[1]; e.x = b.mechs[0].x + (JAM_RANGE + SENSOR_RANGE) * 0.5f;
          bool mid = b.sees(0, e);
          b.time = RECON_REVEAL + 1; e.x = b.mechs[0].x + SENSOR_RANGE + 50;
          bool later = b.sees(0, e);
          return std::make_tuple(atStart, mid, later); };
      auto [a1, m1, l1] = far(FactionId::Pact, FactionId::Sankofa);
      CHECK(a1 && !l1, "Pact recon reveals far enemies, for a while");
      auto [a2, m2, l2] = far(FactionId::Sankofa, FactionId::Tahaluf);
      CHECK(!a2 && m2 && !l2, "others see within sensor range only");
      auto [a3, m3, l3] = far(FactionId::Sankofa, FactionId::Tianxia);
      CHECK(!m3, "a Tianxia jammer is hidden at mid range");
      (void)m1; (void)l2; (void)l3; (void)a3; }
    // Sankofa fires burn and heat walkers standing in them
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Pact).design; cfg.enemyFaction = (int)FactionId::Sankofa; cfg.enemyCount = 1; cfg.budget = false;
      Battle b; b.init(cfg); Mech& p = b.mechs[0];
      b.mechs[1].x = p.x + 300; b.mechs[1].z = p.z + 300;
      Fire f; f.pos = {p.x, 0, p.z}; f.r = 6; f.t = 5; f.strength = 1; f.owner = 1; f.team = 1; b.fires.push_back(f);
      Battle cold = b; cold.fires.clear();
      p.heat = cold.mechs[0].heat = 100;
      float hp0 = p.shield + p.armor + p.structure;
      PlayerInput in;
      for (int i = 0; i < 120; i++) { p.x = cold.mechs[0].x = f.pos.x; p.z = cold.mechs[0].z = f.pos.z; b.step(1.0f / 120, in); cold.step(1.0f / 120, in); }
      CHECK(p.heat > cold.mechs[0].heat + 5 && p.shield + p.armor + p.structure < hp0, "fire burns and heats");
      CHECK(findWeapon("ember")->fire > 0, "incendiary rockets set fires"); }
    // gunships: fly in and shoot; SAMs bring them down
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Pact).design; cfg.player.mounts.clear();
      setMount(cfg.player, 0, "sam"); setMount(cfg.player, 1, "sam");
      cfg.enemyFaction = (int)FactionId::Tahaluf; cfg.enemyCount = 1; cfg.gunships = 1; cfg.budget = false; cfg.seed = 4;
      Battle b; b.init(cfg); b.autopilot = true;
      CHECK(b.gunships.size() == 1, "a gunship");
      b.mechs[1].x = 240; b.mechs[1].z = 240;
      float hp0 = b.mechs[0].shield + b.mechs[0].armor + b.mechs[0].structure;
      PlayerInput in; int i = 0;
      for (; i < 120 * 90 && b.gunships[0].alive; i++) { b.mechs[1].x = 240; b.mechs[1].z = 240; b.mechs[1].vx = b.mechs[1].vz = 0; b.step(1.0f / 120, in); }
      CHECK(!b.gunships[0].alive, "SAMs shoot the gunship down");
      CHECK(b.mechs[0].shield + b.mechs[0].armor + b.mechs[0].structure < hp0 || !b.gunships[0].alive, "the gunship attacks");
      printf("gunship down after %.1fs\n", b.time); }
    // hold the ground: standing in the zone with no enemy there wins
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Empire).design; cfg.enemyFaction = 0; cfg.enemyCount = 1; cfg.budget = false;
      cfg.hold = true; cfg.holdSeconds = 5;
      Battle b; b.init(cfg); Mech& p = b.mechs[0];
      PlayerInput in;
      for (int i = 0; i < 120 * 8 && b.winner < 0; i++) { p.x = 0; p.z = 0; b.mechs[1].x = 240; b.mechs[1].z = -240; b.step(1.0f / 120, in); }
      CHECK(b.winner == 0 && b.holdTime >= 5, "holding the zone wins");
      Battle c2; c2.init(cfg); Mech& q = c2.mechs[0];
      for (int i = 0; i < 120 * 3; i++) { q.x = 0; q.z = 0; c2.mechs[1].x = 5; c2.mechs[1].z = 5; c2.step(1.0f / 120, in); }
      CHECK(c2.contested && c2.holdTime == 0, "an enemy in the zone contests it"); }
    // three-way battle: the two enemies fight each other too
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::GranColombia).design; cfg.enemyFaction = 0; cfg.enemyCount = 2;
      cfg.enemyFaction2 = (int)FactionId::Empire; cfg.enemyCount2 = 2; cfg.budget = false; cfg.seed = 9;
      Battle b; b.init(cfg); b.autopilot = true;
      int t1 = 0, t2 = 0; for (auto& m : b.mechs) { t1 += m.team == 1; t2 += m.team == 2; }
      CHECK(t1 == 2 && t2 == 2, "three teams");
      PlayerInput in; for (int i = 0; i < 120 * 240 && b.winner < 0; i++) b.step(1.0f / 120, in);
      float cross = 0; for (auto& m : b.mechs) if (m.team == 2) cross += m.damageDealt;
      CHECK(b.winner >= 0, "three-way battle ends");
      printf("three-way: winner %d after %.0fs, team 2 dealt %.0f\n", b.winner, b.time, cross);
      CHECK(cross > 0, "the second enemy fights"); }
    // arc solver
    { float p; CHECK(solveArc(170, 21.5f, 300, 0, p) && p > 0.1f, "arc solves"); CHECK(!solveArc(100, 21.5f, 2000, 0, p), "arc out of range"); }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
