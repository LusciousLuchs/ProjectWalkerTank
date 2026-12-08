#include "factions.hpp"

// Region, membership and identity follow the owner's design workbook (see factions.hpp). The prose is a first pass:
// the campaign stories themselves are still to be written.
static const Faction TABLE[FACTION_COUNT] = {
    {
        FactionId::Tianxia, "The Tianxia Compact", "Tianxia",
        "All under heaven.",
        "East Asia and Russia: China, North Korea, Mongolia and Russia.",
        "Beijing calls the order it has built Tianxia: all under heaven. From the Pacific coast to the Urals, the "
        "Compact's factories never go dark, and its walkers fight inside a storm of noise. Tianxia commanders win the "
        "battle in the spectrum first: enemy sensors go blind, guided missiles wander, and by the time a Tianxia column "
        "shows on anyone's screen it is already close enough to fire.",
        Trait::Jamming, "Electronic warfare",
        "Tianxia walkers only show on enemy sensors inside 160 m, or for a moment after they fire. Guided missiles "
        "aimed at them steer badly.",
        {"Manchurian plain", "Siberian taiga", "Mongolian steppe", "The Urals"},
        {},
        {0.62f, 0.14f, 0.12f}, {0.20f, 0.20f, 0.22f}, {0.95f, 0.78f, 0.20f}
    },
    {
        FactionId::Tahaluf, "Tahaluf Alhilal", "Tahaluf",
        "The Alliance of the Crescent.",
        "The Middle East.",
        "The nations of the Middle East, sworn together as the Alliance of the Crescent. They answer to no bloc and trust "
        "none: every border is a front. What the Tahaluf lack in shield technology they make up for in reach. Their "
        "walkers are missile carriers first, and the Saqr, the Falcon, is the most feared guided missile on any "
        "battlefield.",
        Trait::Missiles, "Missile doctrine",
        "Only the Tahaluf build the Saqr (Falcon) guided anti-tank missile, and their missile arsenal grows with "
        "every tier.",
        {"The Levant", "Mesopotamia", "The Arabian sands", "The Zagros"},
        {},
        {0.80f, 0.68f, 0.42f}, {0.20f, 0.36f, 0.28f}, {0.95f, 0.95f, 0.90f}
    },
    {
        FactionId::Pact, "The Brussels Pact", "Pact",
        "What is left of the old alliance, and it is still enough.",
        "North America and Western Europe: the United States, Britain, France, Germany and Poland.",
        "The remains of the old Atlantic alliance, held together from Brussels by will and logistics. The Pact cannot "
        "match its enemies' factories, so it out-sees them: satellites, drones and listening posts feed every walker "
        "a picture of the battlefield before the first shot. Its walkers open with rotary cannons and close with the "
        "heaviest guns in the West.",
        Trait::Recon, "Recon uplink",
        "For the first 30 seconds of a battle the Pact sees every enemy on the map.",
        {"The Rhine valley", "The Baltic coast", "The Alpine passes", "The Atlantic seaboard"},
        {},
        {0.22f, 0.32f, 0.52f}, {0.75f, 0.76f, 0.78f}, {0.85f, 0.15f, 0.18f}
    },
    {
        FactionId::Sankofa, "The Sankofa League", "Sankofa",
        "Go back and fetch what was taken.",
        "Africa.",
        "The nations of Africa, united under an old Akan word: Sankofa, go back and fetch what was taken. They stand "
        "alone against every empire that ever wanted their continent. League engineers fight with heat: incendiary "
        "rockets set the ground alight, and a walker caught in the fire cooks inside its own armour. Their scientists "
        "are chasing something hotter still.",
        Trait::Thermal, "Fire and heat",
        "Sankofa rockets are incendiary: they leave the ground burning, and walkers in the fire take damage and heat "
        "up until they cannot shoot.",
        {"The Sahel", "The Congo basin", "The Rift valley", "The Cape"},
        {},
        {0.18f, 0.50f, 0.22f}, {0.90f, 0.72f, 0.12f}, {0.80f, 0.15f, 0.12f}
    },
    {
        FactionId::GranColombia, "Confederación de Gran Colombia", "Gran Colombia",
        "The Liberator's dream, finished at last.",
        "South America.",
        "Bolívar's old dream of a single South American state, carried to its end by conquest. The Confederation "
        "trusts steel and velocity over anything that glows: it builds no energy weapons at all. Its foundries turn "
        "out fast, hard-hitting cannons, and its laboratories are racing to put a working railgun on a walker.",
        Trait::Kinetic, "Kinetic doctrine",
        "Gran Colombia builds no lasers or plasma. It is the only faction with railguns: experimental at tier 3, "
        "advanced at tier 4.",
        {"The Andes", "The Amazon", "The Pampas", "The Darién"},
        {},
        {0.55f, 0.74f, 0.88f}, {0.92f, 0.92f, 0.88f}, {0.90f, 0.72f, 0.10f}
    },
    {
        FactionId::Empire, "The Grand Empire of the Rising Sun", "Empire",
        "The sun does not set on the shield.",
        "Japan, South Korea and Oceania.",
        "An island empire stretched across the Pacific, from the Korean peninsula to the Australian coast. Surrounded "
        "by enemies on every side, the Empire poured its science into protection: its walkers carried rechargeable "
        "energy shields while every other army was still bolting on steel. Its gunners favour light, precise "
        "chain guns and, later, the big Western-pattern cannons.",
        Trait::Shields, "Shield doctrine",
        "The most advanced shields in the world: the Empire researches shields a tier before everyone else, and only it builds the Bulwark array (tier 3) and the Kagami mirror array (tier 4), which lasers and plasma glance off.",
        {"The Korean peninsula", "The home islands", "The Coral Sea", "The Australian outback"},
        {},
        {0.88f, 0.88f, 0.86f}, {0.16f, 0.18f, 0.24f}, {0.78f, 0.10f, 0.14f}
    },
};

const Faction& faction(FactionId id) { return TABLE[(int)id]; }
const Faction& faction(int id) { if (id < 0 || id >= FACTION_COUNT) id = 0; return TABLE[id]; }
