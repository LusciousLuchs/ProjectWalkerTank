#pragma once
#include <string>
#include <vector>

// The six powers, from the owner's design workbook (Project_Walker_Complete_Design.xlsx, Dec 2026):
//   All six are hostile to one another: no allies.
//   Brussels Pact      North America and Western Europe (US, Britain, France, Germany, Poland). Information advantage:
//                      a temporary map reveal at the start of a battle. Rotary autocannon at tier 1; 105/120 mm cannons;
//                      advanced lasers later (proposed).
//   Tianxia            East Asia and Russia (China, North Korea, Mongolia). Electronic warfare. 125 mm cannons.
//   Gran Colombia      South America. Kinetic cannons and railguns; no energy weapons. 60 mm cannon at tier 2, an
//                      experimental railgun at tier 3, advanced railguns at tier 4.
//   Sankofa League     Africa (the Akan concept of Sankofa). Fire and heat area control: incendiary rockets replace the
//                      standard ones; 125 mm cannons; plasma late.
//   Tahaluf Alhilal  The Middle East, the Alliance of the Crescent. Missiles: the exclusive Saqr (Falcon) ATGM; 125 mm.
//   Grand Empire of    Japan, South Korea, Oceania. Rechargeable energy shields earlier than anyone. A 25 mm chain gun
//   the Rising Sun     at tier 1 (proposed); 105/120 mm cannons.
// Every faction starts with a biped; no faction has leg restrictions. Numbers (damage, costs, unlock timings) are not
// final: the ones in the code are placeholders.
//
// Stat multipliers (TechProfile) are all neutral since the balance reset ("remove all strengths and weaknesses for
// now"): factions differ by their equipment and their trait, not by multipliers.
enum class FactionId { Tianxia = 0, Tahaluf, Pact, Sankofa, GranColombia, Empire, COUNT };
constexpr int FACTION_COUNT = (int)FactionId::COUNT;

struct TechProfile {
    float armor = 1;       // armour points
    float shield = 1;      // shield generator capacity and recharge
    float cannon = 1;      // damage of ballistic weapons: guns, autocannons, railguns, artillery
    float energy = 1;      // damage of lasers and plasma
    float missile = 1;     // damage of rockets and missiles
    float power = 1;       // reactor output
    float speed = 1;       // top speed
    float turn = 1;        // leg and torso turn rate
    float cooling = 1;     // heat dissipation
    float accuracy = 1;    // fire control: tighter spread, better target lead
    float range = 1;       // weapon range
    float cost = 1;        // requisition cost (cheaper factions field more walkers for the same budget)
    float regen = 0;       // armour self-repair, fraction of max per second
    float deathBlast = 0;  // damage dealt around the wreck when it dies
    float homing = 1;      // missile guidance
    bool orbital = false;  // can call an orbital strike (unused since the reset; kept for later)
    bool airSupport = false;   // can call an air strike (unused since the reset)
};

// what each faction does differently in battle (its "gameplay identity" in the workbook)
enum class Trait { Recon, Jamming, Kinetic, Thermal, Missiles, Shields };

struct Faction {
    FactionId id;
    const char* name;
    const char* shortName;     // for the HUD
    const char* tagline;
    const char* region;        // where, and who
    const char* lore;
    Trait trait;
    const char* traitName;     // e.g. "Recon uplink"
    const char* traitDesc;     // what it does, in game terms
    const char* theaters[4];   // the campaign's fronts, one per research tier
    TechProfile tech;
    float primary[3], secondary[3], accent[3];   // default livery, 0..1
};

const Faction& faction(FactionId id);
const Faction& faction(int id);

// Trait numbers (placeholders: the workbook leaves them open)
constexpr float SENSOR_RANGE = 320;     // m: how far any walker's sensors see an enemy (radar, markers, AI awareness)
constexpr float RECON_REVEAL = 30;      // s: the Brussels Pact sees every enemy at the start of a battle
constexpr float JAM_RANGE = 160;        // m: Tianxia walkers only show up on enemy sensors this close...
constexpr float JAM_FIRE_REVEAL = 2.5f; // s: ...or for this long after they fire
constexpr float JAM_HOMING = 0.5f;      // guided missiles chasing a Tianxia walker turn this much worse
