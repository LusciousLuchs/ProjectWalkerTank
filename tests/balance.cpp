// Balance sweep (not a pass/fail test): one AI-piloted mech of each faction against three of another,
// same chassis mix, many seeds. Prints the win rate table so balance changes can be measured.
#include <cstdio>
#include <cstdlib>
#include "sim.hpp"
#include <string>
#include "campaign.hpp"
// walker_balance [tier]: with a tier (1..4), both sides only use what their faction has researched by then
int main(int argc, char** argv) {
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
