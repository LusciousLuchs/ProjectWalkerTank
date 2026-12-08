#include "factions.hpp"

// Balance reset (the owner, Dec 2026: "remove all strengths and weaknesses for now"): every power uses the same,
// neutral technology until the new balance is designed. The old numbers are in git history (commit adf5f72).
static TechProfile neutral() { return TechProfile{}; }

static const Faction TABLE[FACTION_COUNT] = {
    {
        FactionId::Tianxia, "The Tianxia Compact", "Tianxia",
        "One banner from the Pacific to the Caspian.",
        "The Asian states, folded under the Chinese banner, now stand shoulder to shoulder with North Korea, Mongolia, "
        "Russia and Iran. Beijing calls the order it has built Tianxia: all under heaven. Their combined industry is the largest on Earth and their walker factories never go dark. "
        "Tianxia doctrine is mass, reach and relentless production. A rail-armed Tianxia column advances like a "
        "weather front behind a wall of shields.",
        "", "",   // strengths, weaknesses: none for now
        0, neutral(),
        {0.62f, 0.14f, 0.12f}, {0.20f, 0.20f, 0.22f}, {0.95f, 0.78f, 0.20f}, "dragon_rail"
    },
    {
        FactionId::Tahaluf, "Tahaluf Alhilal", "Tahaluf",
        "Friends of no one.",
        "The Islamic nations of the Middle East, bound together by treaty against what they see as two predatory "
        "empires: Communism from the east and Western imperialism from the west. Tahaluf walkers are not the "
        "most advanced machines in the world and they know it, so they are built heavy, cheap and hard to kill, with "
        "the deadliest rocket and missile batteries on the field.",
        "", "",   // strengths, weaknesses: none for now
        0, neutral(),
        {0.80f, 0.68f, 0.42f}, {0.20f, 0.36f, 0.28f}, {0.95f, 0.95f, 0.90f}, "sandstorm_battery"
    },
    {
        FactionId::Pact, "The Brussels Pact", "Pact",
        "What is left of the old alliance, and it is still enough.",
        "Britain, France, the United States and much of Europe, holding the barely-functioning remains of NATO "
        "together from its old headquarters in Brussels, by will and logistics. They fight on a thin supply line, but with the finest shields and fire "
        "control ever fitted to a walker, and they own the sky: a Pact pilot can call down a strike from orbit "
        "or a flight of bombers.",
        "", "",   // strengths, weaknesses: none for now
        0, neutral(),
        {0.22f, 0.32f, 0.52f}, {0.75f, 0.76f, 0.78f}, {0.85f, 0.15f, 0.18f}, "aegis_rack"
    },
    {
        FactionId::Sankofa, "The Sankofa League", "Sankofa",
        "A continent that decided to stop being someone's backyard.",
        "The nations of Africa, united against Western imperialism under an old Akan word: Sankofa, go back and fetch "
        "what was taken. Not formally part of the Tianxia Compact, but "
        "aligned with it. Their engineers are the best improvisers alive: walkers are plated in thick salvaged armour, "
        "carry the strongest missile racks on the field, and are patched up mid-battle by field crews.",
        "", "",   // strengths, weaknesses: none for now
        0, neutral(),
        {0.18f, 0.50f, 0.22f}, {0.90f, 0.72f, 0.12f}, {0.80f, 0.15f, 0.12f}, "kudu_scatter"
    },
    {
        FactionId::GranColombia, "Confederación de Gran Colombia", "Gran Colombia",
        "The Liberator's dream, finished at last.",
        "Led by Argentina and Chile, the Confederation carried Bolívar's old dream of a single South American state "
        "to its conclusion, conquered the continent, and took the name of his Gran Colombia. Its walkers are built to hit first and hit hardest: "
        "brutal cannons and lasers on light, agile frames. Glass cannons, and proud of it.",
        "", "",   // strengths, weaknesses: none for now
        0, neutral(),
        {0.55f, 0.74f, 0.88f}, {0.92f, 0.92f, 0.88f}, {0.90f, 0.72f, 0.10f}, "condor_ac"
    },
};

const Faction& faction(FactionId id) { return TABLE[(int)id]; }
const Faction& faction(int id) { if (id < 0 || id >= FACTION_COUNT) id = 0; return TABLE[id]; }
