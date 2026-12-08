#pragma once
#include <string>
#include <vector>

// The five powers. "Tech" is a set of multipliers laid over every mech they build (1.0 = baseline),
// plus a few traits that change how a faction fights. Balance lives here, in one table.
//
// The owner's brief (to do list, Dec 2026):
//   NATO (the Brussels Pact) and the Tianxia Compact (formerly "Eastern Coalition"): strong shields, weak armour, strong missiles.
//     The Pact: middle-of-the-road cannons, plus orbital weaponry and air support.
//     Tianxia: stronger cannons, and railguns (only they build them).
//   South America (the Confederación de Gran Colombia): strong cannons and energy weapons, weak armour and shields. The glass cannon.
//   Africa (the Sankofa League, formerly "African Union") and the Middle East (Tahaluf): strong armour, weak shields, weak energy weapons,
//     the strongest missiles.
// Balance reset (Dec 2026, the owner: "remove all strengths and weaknesses for now"): every power currently has the
// neutral TechProfile, no support calls, empty strengths/weaknesses and tech level 0 (hidden). A new balance is to come.
enum class FactionId { Tianxia = 0, Tahaluf, Pact, Sankofa, GranColombia, COUNT };
constexpr int FACTION_COUNT = (int)FactionId::COUNT;

struct TechProfile {
    float armor = 1;       // armour points
    float shield = 1;      // shield generator capacity and recharge
    float cannon = 1;      // damage of ballistic weapons: guns, autocannons, railguns, artillery
    float energy = 1;      // damage of lasers
    float missile = 1;     // damage of rockets and missiles
    float power = 1;       // reactor output
    float speed = 1;       // top speed
    float turn = 1;        // leg and torso turn rate
    float cooling = 1;     // heat dissipation
    float accuracy = 1;    // fire control: tighter spread, better target lead
    float range = 1;       // weapon range
    float cost = 1;        // requisition cost (cheaper factions field more walkers for the same budget)
    float regen = 0;       // armour self-repair, fraction of max per second (field repair crews)
    float deathBlast = 0;  // damage dealt around the wreck when it dies (unstable reactors)
    float homing = 1;      // missile guidance
    bool orbital = false;  // can call an orbital strike
    bool airSupport = false;   // can call an air strike
};

struct Faction {
    FactionId id;
    const char* name;
    const char* shortName;     // for the HUD
    const char* tagline;
    const char* lore;
    const char* strengths;
    const char* weaknesses;
    int techLevel;             // 1..10, for show
    TechProfile tech;
    float primary[3], secondary[3], accent[3];   // default livery, 0..1
    const char* signatureWeapon;                 // WeaponDef id only this faction can build
};

const Faction& faction(FactionId id);
const Faction& faction(int id);
