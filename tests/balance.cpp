// Balance sweep (not a pass/fail test): one AI-piloted mech of each faction against three of another,
// same chassis mix, many seeds. Prints the win rate table so balance changes can be measured.
#include <cstdio>
#include "sim.hpp"
int main() {
    printf("player faction (rows) vs 1 enemy (cols), win %% over 40 seeds, 1v1 auto designs, same frame (Medium Quadruped)\n%-12s", "");
    for (int e = 0; e < FACTION_COUNT; e++) printf("%15s", faction(e).shortName);
    printf("\n");
    for (int f = 0; f < FACTION_COUNT; f++) {
        printf("%-14s", faction(f).shortName);
        for (int e = 0; e < FACTION_COUNT; e++) {
            int wins = 0;
            for (int s = 0; s < 40; s++) {
                Rng r(s * 31 + 7);
                BattleConfig c; c.player = autoDesign((FactionId)f, ChassisId::Quad, SizeId::Medium, r, 1);
                c.enemyFaction = e; c.enemyCount = 1; c.budget = false; c.enemyLegs = (int)ChassisId::Quad; c.enemySize = (int)SizeId::Medium; c.seed = s + 1; c.difficulty = 1;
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
