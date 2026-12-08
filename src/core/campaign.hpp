#pragma once
#include <string>
#include <vector>
#include "mech.hpp"

// The campaign, from the owner's design workbook: pick one of the six factions; research equipment and walker
// classes (every faction starts with a biped); fight a run of operations in the faction's own theatre against the
// other five, all hostile. The enemy's technology keeps pace with yours. Stories, mission structure and every number
// here are placeholders: the workbook leaves them open.

// ---- research
enum class ResearchKind { Legs, Weapon, Shield };
struct ResearchItem {
    std::string id, name, desc;
    int tier;           // 1..4
    int cost;           // research points
    ResearchKind kind;
    int ref;            // Legs: ChassisId; Shield: shield tier
    std::string weapon; // Weapon: its id
    bool starter;       // owned from the start
};
constexpr int TIERS = 4;
constexpr int RESEARCH_COST[TIERS + 1] = {0, 3, 6, 10, 15};   // per item, by tier
constexpr int TIER_GATE = 2;   // items researched in a tier before the next one opens
std::vector<ResearchItem> researchTree(FactionId f);
// what a faction has once everything up to `tier` is researched (enemies, and tests)
Unlocks unlocksUpTo(FactionId f, int tier);

// ---- operations
enum class Objective { Destroy, Hold, ThreeWay };
struct Operation {
    std::string name, theater, brief;
    int tier;                 // the theatre (front) it's on, 1..4
    int enemy, enemy2 = -1;   // factions; enemy2 only in a three-way battle
    int count = 2, count2 = 0;
    // support units with the enemy (NPCs): more, and more dangerous, the further the campaign goes
    int tanks = 0, infantry = 0, helis = 0, jets = 0;
    int difficulty = 1;       // 0..2
    Objective objective = Objective::Destroy;
    int reward = 4;           // research points for the first win (a third for replays)
};
std::vector<Operation> operations(FactionId f);
constexpr float HOLD_SECONDS = 90, HOLD_RADIUS = 45;
const char* objectiveName(Objective o);

// ---- the player's campaign
struct Campaign {
    int faction = 0;
    int rp = 0;                          // research points to spend
    std::vector<std::string> researched; // item ids
    std::vector<int> wins;               // per operation: times won
    MechDesign design;                   // the walker the player takes into battle

    bool has(const std::string& id) const;
    bool tierOpen(int tier) const;
    int tier() const;                    // highest open research tier: the enemy fights at this level
    int researchedIn(int tier) const;    // non-starter items researched in a tier
    // "" when it can be researched, else why not
    std::string blocker(const ResearchItem& it) const;
    bool research(const std::string& id);
    Unlocks unlocks() const;
    Unlocks enemyUnlocks(int enemyFaction) const;
    int opState(int i) const;            // 0 locked, 1 open, 2 won
    int win(int i);                      // records a victory; returns the research points earned
};
Campaign newCampaign(FactionId f);
std::string campaignToJson(const Campaign& c);
bool campaignFromJson(const std::string& text, Campaign& out);
