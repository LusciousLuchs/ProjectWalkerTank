// Balance sweep (not a pass/fail test): one AI-piloted mech of each faction against three of another,
// same chassis mix, many seeds. Prints the win rate table so balance changes can be measured.
#include <cstdio>
#include <cstdlib>
#include "sim.hpp"
#include <string>
#include "campaign.hpp"
// walker_balance [tier]: with a tier (1..4), both sides only use what their faction has researched by then
// walker_balance aa: each anti-air weapon (two of it on a medium quadruped) against one aircraft, 20 fights: how
// often it's shot down within 45 s, how long that takes, and how much damage the aircraft does first
static int antiAir() {
    const char* AA[4] = {"sam", "flak", "sam2", "sam3"};
    printf("anti-air (rows) vs one aircraft: shot down within 45 s over 20 fights / average time / damage it did first\n%-26s", "");
    for (int k = 2; k <= 3; k++) printf("%30s", unitDef((UnitKind)k).name);
    printf("\n");
    for (auto aa : AA) {
        printf("%-26s", (std::string(findWeapon(aa)->name) + " (T" + std::to_string(findWeapon(aa)->tier) + ")").c_str());
        for (int k = 2; k <= 3; k++) {
            int down = 0; float tsum = 0, dmg = 0;
            for (int sd = 1; sd <= 20; sd++) {
                BattleConfig cfg; cfg.player.legType = (int)ChassisId::Quad; cfg.player.size = 1; cfg.player.faction = (int)FactionId::Sankofa;
                setMount(cfg.player, 0, aa); setMount(cfg.player, 1, aa);
                cfg.enemyFaction = (int)FactionId::Pact; cfg.enemyCount = 1; cfg.budget = false; cfg.seed = sd;
                (k == 3 ? cfg.jets : cfg.helis) = 1;
                Battle b; b.init(cfg); b.autopilot = true; PlayerInput in;
                float taken = 0;
                for (int i = 0; i < 120 * 45 && b.units[0].alive; i++) {
                    b.mechs[1].x = 250; b.mechs[1].z = 250; b.mechs[1].vx = b.mechs[1].vz = 0;
                    Mech& p = b.mechs[0]; float h = p.armor + p.structure + p.shield;
                    b.step(1.0f / 120, in);
                    taken += h - (p.armor + p.structure + p.shield); p.structure = p.structureMax; p.armor = p.armorMax;
                }
                if (!b.units[0].alive) { down++; tsum += b.time; }
                dmg += taken;
            }
            char cell[64]; snprintf(cell, sizeof cell, "%3d%%  %5.1fs  %5.0f dmg", down * 5, down ? tsum / down : 0.0f, dmg / 20);
            printf("%30s", cell);
        }
        printf("\n");
    }
    return 0;
}

// walker_balance ai: the tactical AI (normal difficulty) against the basic one (easy), mirror matches: the same faction and
// designs on both sides, 1v1 and 3v3, 30 seeds per faction
static int aiDuel() {
    printf("tactical AI vs basic AI, mirror matches, win %% of the tactical side (30 seeds; draws at 300 s count as losses)\n%-14s%10s%10s%14s\n", "", "1v1", "3v3", "avg length");
    int tot1 = 0, tot3 = 0, n = 0;
    for (int f = 0; f < FACTION_COUNT; f++) {
        int w1 = 0, w3 = 0; float len = 0;
        for (int s = 0; s < 30; s++) for (int cnt : {1, 3}) {
            Rng r(s * 17 + 3);
            ChassisId legs = (ChassisId)(s % 5);
            BattleConfig c; c.player = autoDesign((FactionId)f, legs, SizeId::Medium, r, 1);
            c.enemyFaction = f; c.enemyCount = cnt; c.budget = false; c.enemyLegs = (int)legs; c.enemySize = (int)SizeId::Medium; c.seed = s + 1;
            Battle b; b.init(c); b.autopilot = true;
            // 3v3: the player's side gets two wingmen with the enemy's designs (a true mirror)
            if (cnt == 3) for (int k = 2; k <= 3; k++) { Mech w = b.mechs[k]; w.team = 0; w.id = (int)b.mechs.size(); w.x = b.spawnX[0] + (k - 2.5f) * 30; w.z = b.spawnZ[0]; w.legYaw = w.torsoYaw = 0; b.mechs.push_back(w); }
            // which side is tactical alternates so spawn sides even out
            bool tacPlayer = s % 2 == 0;
            b.cfg.basicAiTeams = tacPlayer ? 2u : 1u;
            PlayerInput in;
            int alive[2] = {1, 1};
            for (int i = 0; i < 120 * 300 && alive[0] && alive[1]; i++) {   // (team-wide: the battle's own rule ends it when the player falls)
                b.winner = -1; b.step(1.0f / 120, in);
                alive[0] = alive[1] = 0; for (auto& m : b.mechs) if (m.alive && m.team < 2) alive[m.team]++;
            }
            bool tacWon = alive[tacPlayer ? 0 : 1] > 0 && alive[tacPlayer ? 1 : 0] == 0;
            (cnt == 1 ? w1 : w3) += tacWon; if (cnt == 3) len += b.time;
        }
        printf("%-14s%9d%%%9d%%%12.0f s\n", faction(f).shortName, w1 * 100 / 30, w3 * 100 / 30, len / 30);
        tot1 += w1; tot3 += w3; n += 30;
    }
    printf("%-14s%9d%%%9d%%\n", "all", tot1 * 100 / n, tot3 * 100 / n);
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "aa") return antiAir();
    if (argc > 1 && std::string(argv[1]) == "ai") return aiDuel();
    int tier = argc > 1 ? atoi(argv[1]) : 0;
    printf("player faction (rows) vs 1 enemy (cols), win %% over 40 seeds, 1v1 auto designs, same frame (Medium %s), %s\n%-12s",
           tier ? "Biped" : "Quadruped", tier ? (std::string("campaign kit up to tier ") + std::to_string(tier)).c_str() : "full faction kit", "");
    for (int e = 0; e < FACTION_COUNT; e++) printf("%15s", faction(e).shortName);
    printf("\n");
    for (int f = 0; f < FACTION_COUNT; f++) {
        printf("%-14s", faction(f).shortName);
        for (int e = 0; e < FACTION_COUNT; e++) {
            int wins = 0;
            for (int s = 0; s < 40; s++) {
                Rng r(s * 31 + 7);
                ChassisId legs = tier ? ChassisId::Biped : ChassisId::Quad;
                Unlocks uf = tier ? unlocksUpTo((FactionId)f, tier) : Unlocks(), ue = tier ? unlocksUpTo((FactionId)e, tier) : Unlocks();
                BattleConfig c; c.player = autoDesign((FactionId)f, legs, SizeId::Medium, r, 1, uf); c.enemyUnlocks = ue;
                c.enemyFaction = e; c.enemyCount = 1; c.budget = false; c.enemyLegs = (int)legs; c.enemySize = (int)SizeId::Medium; c.seed = s + 1; c.difficulty = 1;
                Battle b; b.init(c); b.autopilot = true;
                PlayerInput in;
                for (int i = 0; i < 120 * 300 && b.winner < 0; i++) b.step(1.0f / 120, in);
                if (b.winner == 0) wins++;
            }
            printf("%14d%%", wins * 100 / 40);
        }
        printf("\n");
    }
}
