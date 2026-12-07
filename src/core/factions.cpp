#include "factions.hpp"

static TechProfile coalition() {
    TechProfile t; t.armor = 0.80f; t.shield = 1.30f; t.cannon = 1.15f; t.energy = 1.0f; t.missile = 1.15f;
    t.power = 1.15f; t.speed = 0.98f; t.turn = 0.95f; t.accuracy = 1.0f; t.cost = 0.95f; return t;
}
static TechProfile tahaluf() {
    TechProfile t; t.armor = 1.45f; t.shield = 0.50f; t.cannon = 1.0f; t.energy = 0.75f; t.missile = 1.40f;
    t.power = 0.90f; t.speed = 1.02f; t.cooling = 1.35f; t.accuracy = 0.95f; t.cost = 0.80f; t.deathBlast = 140.0f; return t;
}
static TechProfile concord() {
    TechProfile t; t.armor = 0.75f; t.shield = 1.30f; t.cannon = 1.0f; t.energy = 1.0f; t.missile = 1.12f;
    t.power = 1.05f; t.turn = 1.05f; t.cooling = 1.05f; t.accuracy = 1.05f; t.range = 1.05f; t.cost = 1.15f; t.homing = 1.15f;
    t.orbital = true; t.airSupport = true; return t;
}
static TechProfile africanUnion() {
    TechProfile t; t.armor = 1.35f; t.shield = 0.50f; t.cannon = 1.0f; t.energy = 0.75f; t.missile = 1.40f;
    t.power = 0.90f; t.speed = 1.12f; t.turn = 1.05f; t.accuracy = 0.95f; t.cost = 0.75f; t.regen = 0.006f; return t;
}
static TechProfile bolivarian() {
    TechProfile t; t.armor = 0.80f; t.shield = 0.65f; t.cannon = 1.35f; t.energy = 1.40f; t.missile = 0.95f;
    t.power = 1.05f; t.speed = 1.02f; t.turn = 1.10f; t.accuracy = 1.05f; t.cost = 0.95f; return t;
}

// Working names are marked (working name) so they are easy to find and change.
static const Faction TABLE[FACTION_COUNT] = {
    {
        FactionId::Coalition, "The Eastern Coalition", "Coalition",
        "One banner from the Pacific to the Caspian.",
        "The Asian states, folded under the Chinese banner, now stand shoulder to shoulder with North Korea, Mongolia, "
        "Russia and Iran. Their combined industry is the largest on Earth and their walker factories never go dark. "
        "Coalition doctrine is mass, reach and relentless production. A rail-armed Coalition column advances like a "
        "weather front behind a wall of shields.",
        "Strong shields. The hardest-hitting cannons. The only railguns in the world. Strong missiles. Best reactors.",
        "Thin armour once the shields fall.",
        10, coalition(),
        {0.62f, 0.14f, 0.12f}, {0.20f, 0.20f, 0.22f}, {0.95f, 0.78f, 0.20f}, "dragon_rail"
    },
    {
        FactionId::Tahaluf, "Tahaluf Alhilal", "Tahaluf",
        "Friends of no one.",
        "The Islamic nations of the Middle East, bound together by treaty against what they see as two predatory "
        "empires: Communism from the east and Western imperialism from the west. Tahaluf walkers are not the "
        "most advanced machines in the world and they know it, so they are built heavy, cheap and hard to kill, with "
        "the deadliest rocket and missile batteries on the field.",
        "Heavy armour. The strongest missiles and rockets. Superb cooling. Cheap, so they field more walkers. "
        "Unstable reactors blow up when a mech is destroyed.",
        "Weak shields. Weak energy weapons. Weaker reactors.",
        6, tahaluf(),
        {0.80f, 0.68f, 0.42f}, {0.20f, 0.36f, 0.28f}, {0.95f, 0.95f, 0.90f}, "sandstorm_battery"
    },
    {
        FactionId::Concord, "The Atlantic Concord (working name)", "NATO",
        "What is left of the old alliance, and it is still enough.",
        "Britain, France, the United States and much of Europe, holding the barely-functioning remains of NATO "
        "together by will and logistics. They fight on a thin supply line, but with the finest shields and fire "
        "control ever fitted to a walker, and they own the sky: a Concord pilot can call down a strike from orbit "
        "or a flight of bombers.",
        "Strong shields. Strong guided missiles. Orbital strikes and air support. Best fire control.",
        "Thin armour. Cannons only middle of the road. Expensive, so they field fewer walkers.",
        10, concord(),
        {0.22f, 0.32f, 0.52f}, {0.75f, 0.76f, 0.78f}, {0.85f, 0.15f, 0.18f}, "aegis_rack"
    },
    {
        FactionId::Union, "The African Union", "Union",
        "A continent that decided to stop being someone's backyard.",
        "The nations of Africa, united against Western imperialism. Not formally part of the Eastern Coalition, but "
        "aligned with it. Their engineers are the best improvisers alive: walkers are plated in thick salvaged armour, "
        "carry the strongest missile racks on the field, and are patched up mid-battle by field crews.",
        "Heavy armour. The strongest missiles and rockets. Fast. Cheapest to field. Field repairs slowly rebuild armour.",
        "Weak shields. Weak energy weapons. Modest reactors.",
        6, africanUnion(),
        {0.18f, 0.50f, 0.22f}, {0.90f, 0.72f, 0.12f}, {0.80f, 0.15f, 0.12f}, "kudu_scatter"
    },
    {
        FactionId::Bolivarian, "The Bolivarian Confederation", "Bolivar",
        "The Liberator's dream, finished at last.",
        "Led by Argentina and Chile, the Confederation carried Bolivar's old dream of a single South American state "
        "to its conclusion and conquered the continent. Its walkers are built to hit first and hit hardest: "
        "brutal cannons and lasers on light, agile frames. Glass cannons, and proud of it.",
        "The strongest cannons and energy weapons. Agile.",
        "Weak armour and weak shields: they cannot take a beating.",
        8, bolivarian(),
        {0.55f, 0.74f, 0.88f}, {0.92f, 0.92f, 0.88f}, {0.90f, 0.72f, 0.10f}, "condor_ac"
    },
};

const Faction& faction(FactionId id) { return TABLE[(int)id]; }
const Faction& faction(int id) { if (id < 0 || id >= FACTION_COUNT) id = 0; return TABLE[id]; }
