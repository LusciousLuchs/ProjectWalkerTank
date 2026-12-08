#include "campaign.hpp"
#include <algorithm>
#include <json.hpp>
using nlohmann::json;

// ====================================================================== research
// Walker classes (Walker Classes sheet: researched by every faction, biped first) spread one per tier; weapons at the
// tier the Equipment / Progression sheets give; shields a tier earlier for the Empire (Tier 2 proposed for it).
std::vector<ResearchItem> researchTree(FactionId f) {
    std::vector<ResearchItem> out;
    static const char* LEGDESC[CHASSIS_COUNT] = {
        "Two legs: scout and general purpose. Every faction starts with it.",
        "Three legs: an intermediate frame, agile and harder to flank.",
        "Four legs: the versatile platform, a stable gun mount with more payload.",
        "Six legs: heavy support. High payload and an extra hardpoint.",
        "Eight legs: the super-heavy platform. Very high payload and two extra hardpoints."};
    for (int l = 0; l < CHASSIS_COUNT; l++) {
        ResearchItem it; it.id = std::string("legs:") + legType(l).name; it.name = std::string(legType(l).name) + " frames";
        it.desc = LEGDESC[l]; it.tier = l == 0 ? 1 : l; it.kind = ResearchKind::Legs; it.ref = l; it.starter = l == 0;
        it.cost = RESEARCH_COST[it.tier];
        out.push_back(it);
    }
    for (auto& w : weaponList()) {
        if (!factionBuilds(w, f)) continue;
        ResearchItem it; it.id = std::string("weapon:") + w.id; it.name = w.name; it.desc = w.desc;
        it.tier = w.tier; it.kind = ResearchKind::Weapon; it.weapon = w.id; it.starter = w.starter; it.cost = RESEARCH_COST[w.tier];
        out.push_back(it);
    }
    bool em = f == FactionId::Empire;
    struct S { int t, tier; const char* desc; };
    std::vector<S> sh = {
        {1, em ? 2 : 3, "A rechargeable energy shield that soaks damage before the armour. Lasers burn through it, kinetic rounds glance off."},
        {2, em ? 3 : 4, "A bigger shield generator: much more shield, at more power and weight."}};
    if (em) {   // the Empire's own: at every tier its best shield outclasses anyone else's
        sh.push_back({3, 3, "The Empire's Bulwark array: more shield than any other army can build, and it recharges faster."});
        sh.push_back({4, 4, "The Empire's Kagami mirror array: as strong as the Bulwark, back up sooner and faster, and lasers and plasma glance off it instead of burning through."});
    }
    for (auto& s : sh) {
        ResearchItem it; it.id = std::string("shield:") + std::to_string(s.t); it.name = shieldName(s.t); it.desc = s.desc;
        it.tier = s.tier; it.kind = ResearchKind::Shield; it.ref = s.t; it.starter = false; it.cost = RESEARCH_COST[s.tier];
        out.push_back(it);
    }
    std::stable_sort(out.begin(), out.end(), [](const ResearchItem& a, const ResearchItem& b) { return a.tier < b.tier; });
    return out;
}

static Unlocks unlocksOf(FactionId f, const std::vector<ResearchItem>& items, const std::vector<std::string>& have, int upTo) {
    Unlocks u; u.all = false; u.legs = 0; u.maxShield = 0;
    for (auto& it : items) {
        bool got = upTo > 0 ? it.tier <= upTo : (it.starter || std::find(have.begin(), have.end(), it.id) != have.end());
        if (!got) continue;
        if (it.kind == ResearchKind::Legs) u.legs |= 1u << it.ref;
        else if (it.kind == ResearchKind::Weapon) u.weapons.push_back(it.weapon);
        else u.maxShield = std::max(u.maxShield, it.ref);
    }
    (void)f;
    return u;
}
Unlocks unlocksUpTo(FactionId f, int tier) { return unlocksOf(f, researchTree(f), {}, std::clamp(tier, 1, TIERS)); }

// ====================================================================== operations
// Placeholder structure (the workbook defers campaign plots): twelve operations, three on each of the faction's four
// fronts, against the other five factions in turn, with three kinds of objective.
const char* objectiveName(Objective o) {
    switch (o) { case Objective::Hold: return "Hold the ground"; case Objective::ThreeWay: return "Three-way battle"; default: return "Destroy"; }
}

std::vector<Operation> operations(FactionId f) {
    static const int RIVALS[FACTION_COUNT][5] = {
        {(int)FactionId::Empire, (int)FactionId::Tahaluf, (int)FactionId::Pact, (int)FactionId::Sankofa, (int)FactionId::GranColombia},
        {(int)FactionId::Sankofa, (int)FactionId::Tianxia, (int)FactionId::Pact, (int)FactionId::Empire, (int)FactionId::GranColombia},
        {(int)FactionId::Tahaluf, (int)FactionId::Tianxia, (int)FactionId::GranColombia, (int)FactionId::Sankofa, (int)FactionId::Empire},
        {(int)FactionId::Tahaluf, (int)FactionId::Pact, (int)FactionId::GranColombia, (int)FactionId::Tianxia, (int)FactionId::Empire},
        {(int)FactionId::Pact, (int)FactionId::Sankofa, (int)FactionId::Empire, (int)FactionId::Tahaluf, (int)FactionId::Tianxia},
        {(int)FactionId::Tianxia, (int)FactionId::Pact, (int)FactionId::GranColombia, (int)FactionId::Tahaluf, (int)FactionId::Sankofa}};
    static const char* NAMES[FACTION_COUNT][12] = {
        {"Jade Gate","Red Lantern","Iron Silk","Thunder Ridge","Golden Crane","Black Tortoise","Azure Dragon","White Tiger","Vermilion Bird","Heavenly Mandate","Ten Thousand Li","Great Harmony"},
        {"Falcon's Eye","Crescent Dawn","Sandstorm","Burning Wind","Desert Lance","Dune Shield","Oasis","Scimitar","Night Caravan","Sirocco","Minaret","Full Crescent"},
        {"Overwatch","Lighthouse","Bulwark","Sentinel Line","Northern Lights","Steel Rain","Longbow","Watchtower","Open Skies","Narrow Gate","Last Light","Old Guard"},
        {"Kente","Baobab","Harmattan","Black Star","Kilimanjaro","Lion's Mane","Ember","Bushfire","Savanna Heat","Great Rift","Homecoming","Sankofa"},
        {"Cóndor","Libertador","Andes Fire","Puma Strike","Llanos","Iron Gaucho","Quetzal","Volcán","Tormenta","Southern Star","Bolívar's Road","Gran Colombia"},
        {"Paper Crane","Breakwater","Typhoon","Coral Reef","Iron Lotus","Kestrel","Pacific Wall","Great Wave","Long Dawn","Jade Island","Rising Tide","Meridian"}};
    //                   rival, rival2, objective,               n, n2, air, diff
    struct P { int r, r2; Objective o; int n, n2, air, diff; };
    static const P PLAN[12] = {
        {0, -1, Objective::Destroy, 2, 0, 0, 0}, {1, -1, Objective::Destroy, 2, 0, 0, 0}, {0, -1, Objective::Hold, 3, 0, 1, 1},
        {2, -1, Objective::Destroy, 3, 0, 0, 1}, {0, 1, Objective::ThreeWay, 2, 2, 0, 1}, {1, -1, Objective::Hold, 3, 0, 2, 1},
        {3, -1, Objective::Destroy, 3, 0, 0, 1}, {2, 3, Objective::ThreeWay, 3, 2, 1, 1}, {2, -1, Objective::Hold, 4, 0, 0, 2},
        {4, -1, Objective::Destroy, 4, 0, 2, 2}, {3, 4, Objective::ThreeWay, 3, 3, 0, 2}, {0, -1, Objective::Destroy, 5, 0, 2, 2}};
    const Faction& me = faction(f);
    std::vector<Operation> ops;
    for (int i = 0; i < 12; i++) {
        const P& p = PLAN[i];
        Operation o;
        o.name = std::string("Operation ") + NAMES[(int)f][i];
        o.tier = i / 3 + 1;
        o.theater = me.theaters[i / 3];
        o.enemy = RIVALS[(int)f][p.r]; o.enemy2 = p.r2 >= 0 ? RIVALS[(int)f][p.r2] : -1;
        o.count = p.n; o.count2 = p.n2; o.difficulty = p.diff; o.objective = p.o;
        // support units: older tanks and infantry from the start, stealth helicopters from the second front, stealth
        // fighters from the second front's end; the further in, the more of them (placeholders)
        static const int TANKS[12] = {1, 2, 2, 2, 2, 3, 2, 3, 3, 3, 3, 4}, INF[12] = {2, 2, 3, 3, 2, 3, 3, 3, 4, 3, 4, 4},
                         HELI[12] = {0, 0, 1, 0, 1, 1, 1, 1, 2, 2, 1, 2}, JET[12] = {0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 2, 2};
        o.tanks = TANKS[i]; o.infantry = INF[i]; o.helis = HELI[i] + (p.air > 0 && HELI[i] == 0 ? 1 : 0); o.jets = JET[i];
        o.reward = 4 + i;
        const char* e = faction(o.enemy).name;
        switch (p.o) {
            case Objective::Destroy: o.brief = o.theater + ": " + e + " walkers have crossed into the sector. Destroy them."; break;
            case Objective::Hold: o.brief = o.theater + ": take the marked ground and hold it for 90 seconds against " + e + ", or destroy them."; break;
            case Objective::ThreeWay: o.brief = o.theater + ": " + e + " and " + faction(o.enemy2).name +
                                                " are fighting over the sector. Nobody here is a friend: destroy them both."; break;
        }
        if (o.jets) o.brief += " Stealth fighters are flying cover: they only show up close in or when they strike. Bring the best anti-air you have.";
        else if (o.helis) o.brief += " Stealth helicopters with anti-tank missiles are in the area: bring anti-air.";
        ops.push_back(o);
    }
    return ops;
}

// ====================================================================== the player's campaign
bool Campaign::has(const std::string& id) const { return std::find(researched.begin(), researched.end(), id) != researched.end(); }
int Campaign::researchedIn(int t) const {
    int n = 0;
    for (auto& it : researchTree((FactionId)faction)) if (it.tier == t && !it.starter && has(it.id)) n++;
    return n;
}
bool Campaign::tierOpen(int t) const { return t <= 1 || (t <= TIERS && tierOpen(t - 1) && researchedIn(t - 1) >= TIER_GATE); }
int Campaign::tier() const { int t = 1; while (t < TIERS && tierOpen(t + 1)) t++; return t; }
std::string Campaign::blocker(const ResearchItem& it) const {
    if (it.starter || has(it.id)) return "Researched";
    if (!tierOpen(it.tier)) return "Research " + std::to_string(TIER_GATE) + " items of tier " + std::to_string(it.tier - 1) + " first";
    if (rp < it.cost) return "Needs " + std::to_string(it.cost) + " research points";
    return "";
}
bool Campaign::research(const std::string& id) {
    for (auto& it : researchTree((FactionId)faction))
        if (it.id == id && blocker(it).empty()) { rp -= it.cost; researched.push_back(id); return true; }
    return false;
}
Unlocks Campaign::unlocks() const { return unlocksOf((FactionId)faction, researchTree((FactionId)faction), researched, 0); }
// the enemy keeps pace: everything its faction has, up to the player's research tier
Unlocks Campaign::enemyUnlocks(int e) const { return unlocksUpTo((FactionId)e, tier()); }
int Campaign::opState(int i) const {
    if (i < (int)wins.size() && wins[i] > 0) return 2;
    if (i == 0) return 1;
    return (i - 1 < (int)wins.size() && wins[i - 1] > 0) ? 1 : 0;
}
int Campaign::win(int i) {
    auto ops = operations((FactionId)faction);
    if (i < 0 || i >= (int)ops.size()) return 0;
    if ((int)wins.size() < (int)ops.size()) wins.resize(ops.size(), 0);
    int got = wins[i] == 0 ? ops[i].reward : std::max(1, ops[i].reward / 3);
    wins[i]++;
    rp += got;
    return got;
}

Campaign newCampaign(FactionId f) {
    Campaign c; c.faction = (int)f; c.rp = RESEARCH_COST[1];   // enough for a first piece of research
    c.wins.assign(operations(f).size(), 0);
    Rng r(1234 + (int)f);
    c.design = autoDesign(f, ChassisId::Biped, SizeId::Medium, r, 1, c.unlocks());
    c.design.name = std::string(faction(f).shortName) + " Biped";
    return c;
}

std::string campaignToJson(const Campaign& c) {
    json j;
    j["game"] = "ProjectWalker"; j["kind"] = "campaign"; j["version"] = 1;
    j["faction"] = c.faction; j["rp"] = c.rp; j["researched"] = c.researched; j["wins"] = c.wins;
    j["design"] = json::parse(designToJson(c.design));
    return j.dump(2);
}
bool campaignFromJson(const std::string& text, Campaign& out) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || j.value("kind", "") != "campaign") return false;
    Campaign c;
    c.faction = std::clamp(j.value("faction", 0), 0, FACTION_COUNT - 1);
    c.rp = std::max(0, j.value("rp", 0));
    if (j.contains("researched") && j["researched"].is_array()) for (auto& s : j["researched"]) if (s.is_string()) c.researched.push_back(s);
    if (j.contains("wins") && j["wins"].is_array()) for (auto& w : j["wins"]) if (w.is_number_integer()) c.wins.push_back(w);
    c.wins.resize(operations((FactionId)c.faction).size(), 0);
    if (!j.contains("design") || !designFromJson(j["design"].dump(), c.design)) return false;
    out = c;
    return true;
}
