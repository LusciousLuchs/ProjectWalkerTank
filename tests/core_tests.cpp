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
        if (w.kind == FireKind::Sam && std::string(w.id) == "sam") CHECK(w.tier == 1 && w.access == ALL_FACTIONS, "everyone gets a SAM at tier 1");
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
    // operations: twelve per faction, other factions only, some hold / three-way / with aircraft
    for (int f = 0; f < FACTION_COUNT; f++) {
        auto ops = operations((FactionId)f);
        CHECK(ops.size() == 12, "twelve operations");
        int hold = 0, three = 0, air = 0;
        for (auto& o : ops) {
            CHECK(o.enemy != f && o.enemy2 != f && o.enemy != o.enemy2, "every other faction is the enemy");
            hold += o.objective == Objective::Hold; three += o.objective == Objective::ThreeWay; air += o.helis > 0;
        }
        CHECK(hold && three && air, "a mix of operations");
        CHECK(ops[0].tanks > 0 && ops[0].infantry > 0 && ops[0].helis == 0 && ops[0].jets == 0, "the first operation: tanks and infantry only");
        for (int i = 0; i < 5; i++) CHECK(ops[i].jets == 0, "no jets early on");
        auto sup = [&](int fr) { int n = 0; for (int i = fr * 3; i < fr * 3 + 3; i++) n += ops[i].tanks + ops[i].infantry + 2 * ops[i].helis + 3 * ops[i].jets; return n; };
        CHECK(sup(3) > sup(2) && sup(2) > sup(0), "support grows front by front");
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
    // anti-air duel: a walker with two of an AA weapon against one aircraft (the walker can't die: we're timing AA)
    auto airDuel = [](const char* aa, UnitKind k, int seed, float* when = nullptr) {
        BattleConfig cfg; cfg.player.legType = (int)ChassisId::Quad; cfg.player.size = 1; cfg.player.faction = (int)FactionId::Sankofa;
        setMount(cfg.player, 0, aa); setMount(cfg.player, 1, aa);
        cfg.enemyFaction = (int)FactionId::Pact; cfg.enemyCount = 1; cfg.budget = false; cfg.seed = seed;
        (k == UnitKind::Jet ? cfg.jets : cfg.helis) = 1;
        Battle b; b.init(cfg); b.autopilot = true;
        PlayerInput in;
        for (int i = 0; i < 120 * 45 && b.units[0].alive; i++) {
            b.mechs[1].x = 250; b.mechs[1].z = 250; b.mechs[1].vx = b.mechs[1].vz = 0;   // the enemy walker sits out
            Mech& p = b.mechs[0]; p.structure = p.structureMax; p.armor = p.armorMax;
            b.step(1.0f / 120, in);
        }
        if (when) *when = b.time;
        return !b.units[0].alive;
    };
    { int heli1 = 0, jet1 = 0, jet4 = 0, heliFlak = 0;
      for (int sd = 1; sd <= 6; sd++) {
          heli1 += airDuel("sam", UnitKind::Heli, sd); jet1 += airDuel("sam", UnitKind::Jet, sd);
          jet4 += airDuel("sam3", UnitKind::Jet, sd); heliFlak += airDuel("flak", UnitKind::Heli, sd);
      }
      printf("AA duels (of 6): SAM v heli %d, SAM v jet %d, long-range SAM v jet %d, flak v heli %d\n", heli1, jet1, jet4, heliFlak);
      CHECK(heli1 >= 3, "tier-1 SAMs can bring a helicopter down");
      CHECK(heliFlak >= 3, "flak brings helicopters down");
      CHECK(jet4 > jet1 && jet4 >= 4, "better anti-air at higher tiers: long-range SAMs get jets that tier-1 SAMs miss"); }
    // flak is dual-purpose: armour-piercing shells against walkers and tanks
    { auto flakVs = [](bool tank, const char* gun = "flak") {
          BattleConfig cfg; cfg.player.legType = (int)ChassisId::Quad; cfg.player.size = 1; cfg.player.faction = (int)FactionId::Sankofa;
          setMount(cfg.player, 0, gun); setMount(cfg.player, 1, gun);
          cfg.enemyFaction = (int)FactionId::Pact; cfg.enemyCount = 1; cfg.budget = false; cfg.seed = 3; cfg.tanks = tank ? 1 : 0;
          Battle b; b.init(cfg); b.autopilot = true; b.obstacles.clear();
          Mech& p = b.mechs[0]; Mech& e = b.mechs[1]; e.weapons.clear();
          if (tank) b.units[0].pos = {p.x, 0, p.z + 250}; else { e.x = p.x; e.z = p.z + 250; }
          float hp0 = tank ? b.units[0].hp : e.armor + e.structure + e.shield;
          PlayerInput in;
          for (int i = 0; i < 120 * 30; i++) {
              if (tank) { e.x = 400; e.z = 400; e.vx = e.vz = 0; }
              p.structure = p.structureMax; p.armor = p.armorMax;
              b.step(1.0f / 120, in);
          }
          float hp = tank ? (b.units[0].alive ? b.units[0].hp : 0) : (e.alive ? e.armor + e.structure + e.shield : 0);
          return 1.0f - hp / hp0;
      };
      float vw = flakVs(false), vt = flakVs(true);
      printf("flak on the ground, 30 s: walker %.0f%% destroyed, tank %.0f%% (35 mm autocannon: %.0f%%, %.0f%%; 60 mm gun: %.0f%%, %.0f%%)\n", vw * 100, vt * 100,
             flakVs(false, "ac35") * 100, flakVs(true, "ac35") * 100, flakVs(false, "c60") * 100, flakVs(true, "c60") * 100);
      CHECK(vw > 0.2f, "flak hurts walkers"); CHECK(vt > 0.5f, "flak hurts tanks");
      CHECK(vsArmor(FireKind::Flak) > 1.0f && !isAirOnly(FireKind::Flak) && isAirOnly(FireKind::Sam), "flak is dual-purpose, SAMs are not"); }
    // stealth: aircraft only show close in or just after firing; better SAM seekers find them further out
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Sankofa).design; cfg.enemyFaction = 0; cfg.enemyCount = 1; cfg.budget = false; cfg.helis = 1;
      Battle b; b.init(cfg); Mech& p = b.mechs[0]; Unit& h = b.units[0];
      h.pos = {p.x + 300, 34, p.z}; h.revealT = 0;
      CHECK(!b.seesUnit(0, h), "a stealth helicopter at 300 m is off the sensors");
      h.pos.x = p.x + 120; CHECK(b.seesUnit(0, h), "close in it shows");
      h.pos.x = p.x + 300; h.revealT = 2; CHECK(b.seesUnit(0, h), "firing gives it away");
      h.revealT = 0; h.seenBy = 0;
      CHECK(!b.canLock(p, *findWeapon("sam"), h) && b.canLock(p, *findWeapon("sam2"), h), "an advanced SAM's own radar finds it");
      CHECK(findWeapon("sam")->tier == 1 && findWeapon("flak")->tier == 2 && findWeapon("sam2")->tier == 3 && findWeapon("sam3")->tier == 4, "anti-air at every tier");
      for (const char* id : {"sam", "flak", "sam2", "sam3"}) CHECK(findWeapon(id)->access == ALL_FACTIONS, "everyone gets anti-air");
      CHECK(computeStats(MechDesign()).dps >= 0, "stats"); }
    // tanks shoot walkers; walkers kill tanks; infantry under a walker's feet is crushed; squad ATGMs hurt
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Pact).design; cfg.enemyFaction = 3; cfg.enemyCount = 1; cfg.budget = false;
      cfg.tanks = 1; cfg.seed = 5;
      Battle b; b.init(cfg); b.autopilot = true; Mech& p = b.mechs[0];
      b.mechs[1].weapons.clear();   // the enemy walker sits it out, unarmed, far away
      Unit& t = b.units[0]; t.pos = {p.x, 0, p.z + 250};
      float hp0 = p.shield + p.armor + p.structure;
      PlayerInput in;
      for (int i = 0; i < 120 * 120 && t.alive && p.alive; i++) { b.mechs[1].x = 250; b.mechs[1].z = 250; b.step(1.0f / 120, in); }
      CHECK(p.shield + p.armor + p.structure < hp0, "the tank hits the walker");
      CHECK(!t.alive && p.unitKills == 1, "the walker kills the tank");
      printf("tank duel: tank down after %.0fs, walker at %.0f%%\n", b.time, 100 * (p.armor + p.structure) / (p.armorMax + p.structureMax)); }
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Pact).design; cfg.enemyFaction = 3; cfg.enemyCount = 1; cfg.budget = false; cfg.tanks = 2;
      Battle b; b.init(cfg); b.mechs[1].alive = false; PlayerInput in; b.step(1.0f / 120, in);
      CHECK(b.winner == 0 && b.liveUnits() == 2, "support units don't hold up victory"); }
    { BattleConfig cfg; cfg.player = newCampaign(FactionId::Pact).design; cfg.enemyFaction = 3; cfg.enemyCount = 1; cfg.budget = false; cfg.infantry = 2;
      Battle b; b.init(cfg); b.obstacles.clear(); Mech& p = b.mechs[0];
      b.mechs[1].x = 240; b.mechs[1].z = 240;
      b.units[0].pos = {p.x + 1, 0, p.z}; b.units[1].pos = {p.x, 0, p.z + 200}; b.units[1].atgm = true; b.units[1].cd2 = 0;
      float hp0 = p.shield + p.armor + p.structure;
      PlayerInput in;
      for (int i = 0; i < 120 * 3; i++) { b.units[1].pos = {p.x, 0, p.z + 200}; b.step(1.0f / 120, in); }
      CHECK(!b.units[0].alive, "a walker crushes infantry underfoot");
      CHECK(b.units[1].alive && p.shield + p.armor + p.structure < hp0 - 20, "an infantry ATGM team hurts a walker"); }
    // every faction's infantry: its heavy weapon team hurts a walker; Tianxia squads are hard to see, Pact drones see
    // far, Sankofa rockets start fires, Empire exosuits are tougher
    for (int f = 0; f < FACTION_COUNT; f++) {
        BattleConfig cfg; cfg.player = newCampaign(FactionId::Pact).design; cfg.enemyFaction = f; cfg.enemyCount = 1; cfg.budget = false; cfg.infantry = 1;
        Battle b; b.init(cfg); b.obstacles.clear(); Mech& p = b.mechs[0];
        b.mechs[1].x = 240; b.mechs[1].z = 240; b.mechs[1].weapons.clear();
        Unit& u = b.units[0]; u.atgm = true; u.cd2 = 0; u.cd = 99;
        float hp0 = p.shield + p.armor + p.structure; bool fire = false;
        PlayerInput in;
        for (int i = 0; i < 120 * 4; i++) { u.pos = {p.x, 0, p.z + 200}; u.cd = 99; b.step(1.0f / 120, in); if (!b.fires.empty()) fire = true; }
        CHECK(p.shield + p.armor + p.structure < hp0 - 20, (std::string(infantryKit(f).name) + ": its " + infantryKit(f).heavy + " hurts a walker").c_str());
        if (f == (int)FactionId::Sankofa) CHECK(fire, "Sankofa's incendiary rockets start fires");
        CHECK(u.men() == 6, "a full squad is six men");
    }
    { const InfantryKit& tx = infantryKit((int)FactionId::Tianxia); const InfantryKit& pa = infantryKit((int)FactionId::Pact);
      CHECK(tx.seenAt < 180 && pa.spot > 300 && infantryKit((int)FactionId::Empire).hpMul > 1.2f, "faction infantry differ");
      BattleConfig cfg; cfg.player = newCampaign(FactionId::Sankofa).design; cfg.enemyFaction = (int)FactionId::Tianxia; cfg.enemyCount = 1; cfg.budget = false; cfg.infantry = 1;
      Battle b; b.init(cfg); Mech& p = b.mechs[0]; Unit& u = b.units[0]; u.revealT = 0;
      u.pos = {p.x, 0, p.z + 170}; CHECK(!b.seesUnit(0, u), "a Tianxia squad at 170 m is hidden");
      u.revealT = 1; CHECK(b.seesUnit(0, u), "firing gives it away"); }
    // all of it together stays deterministic
    { float t0 = 0, h0 = 0;
      for (int run = 0; run < 2; run++) {
          BattleConfig cfg; cfg.player = newCampaign(FactionId::Empire).design; cfg.enemyFaction = 1; cfg.enemyCount = 2; cfg.budget = false;
          cfg.tanks = 2; cfg.infantry = 3; cfg.helis = 1; cfg.jets = 1; cfg.seed = 21;
          Battle b; b.init(cfg); b.autopilot = true; PlayerInput in;
          for (int i = 0; i < 120 * 60 && b.winner < 0; i++) b.step(1.0f / 120, in);
          float h = 0; for (auto& u : b.units) h += u.hp;
          if (run == 0) { t0 = b.time; h0 = h; } else CHECK(t0 == b.time && h0 == h, "deterministic with support units");
      } }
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
    // the shaped hull (Sprocket-style designer)
    {
        HullShape h = makeHull(4, 2, 3, 4, 45);
        CHECK(std::fabs(hullVolume(h) - 24) < 0.01f && std::fabs(hullArea(h) - 52) < 0.01f, "a box hull measures right");
        for (int p = 0; p < h.plates(); p++) { V3 n = plateNormal(h, p), c = plateCentre(h, p); CHECK(dot3(n, c) > 0, "plates face out"); }
        float t; int pl = hullRaycast(h, {0, 0, 10}, {0, 0, -1}, t);
        CHECK(pl == h.frontPlate() && std::fabs(t - 8) < 1e-3f, "a shot from the front meets the front plate");
        extrudeEnd(h, true, 1); CHECK(h.rings() == 3 && std::fabs(hullVolume(h) - 30) < 0.01f, "pushing out the front adds a section");
        cutRing(h, 0); CHECK(h.rings() == 4 && std::fabs(hullVolume(h) - 30) < 0.01f, "cutting a ring keeps the shape");
        cutEdge(h, 0, true); CHECK(h.P == 5, "cutting the roof edge adds one corner (it is its own mirror)");
        cutEdge(h, 2, true); CHECK(h.P == 7, "cutting a side edge cuts its mirror too");
        bool twins = true; for (int k = 0; k < (int)h.pts.size(); k++) if (mirrorCorner(h, k) < 0) twins = false;
        CHECK(twins, "every corner keeps its mirror twin");
        CHECK(std::fabs(hullVolume(h) - 30) < 0.01f, "cutting edges keeps the volume");
        h.thick(3) = 120;
        HullShape back; CHECK(hullFromJson(hullToJson(h), back) && back.P == h.P && back.pts.size() == h.pts.size() && back.thick(3) == 120, "hull saves and loads");
        CHECK(removeCorner(h, 0, true) && removeRing(h, 1), "corners and rings can be removed");
        // stats: a box hull at standard plates protects like standard plating; thicker is heavier and tougher
        MechDesign starter; starter.legType = (int)ChassisId::Quad; starter.size = 1;
        MechDesign d = starter;
        const Chassis& c = chassisOf(d);
        d.hull = makeHull(4, c.hullW, c.hullH, c.hullL, 45);
        MechStats a = computeStats(d), plain = computeStats(starter);
        CHECK(std::fabs(a.armor - plain.armor) < 1 && std::fabs(a.mass - plain.mass) < 0.5f, "a box hull at 45 mm matches standard plating");
        setAllPlates(d.hull, 90); MechStats b = computeStats(d);
        CHECK(b.armor > a.armor * 1.7f && b.mass > a.mass, "thicker plates: more armour and more weight");
        scaleHull(d.hull, 0.5f, 0.5f, 0.5f); MechStats cr = computeStats(d);
        CHECK(cr.power < b.power && !cr.warnings.empty(), "a cramped hull starves the reactor");
        MechDesign e; CHECK(designFromJson(designToJson(d), e) && !e.hull.empty() && e.hull.pts.size() == d.hull.pts.size(), "a design keeps its hull");
    }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
