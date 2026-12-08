#include "walker_rules.hpp"
#include <cmath>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include "mech.hpp"
#include "factions.hpp"
#include "version.hpp"
#include "walker_design.hpp"

using namespace godot;

namespace walker {
static String S(const char* s) { return String::utf8(s ? s : ""); }
static Color C(const float* c) { return Color(c[0], c[1], c[2]); }

void WalkerRules::_bind_methods() {
    ClassDB::bind_static_method("WalkerRules", D_METHOD("version"), &WalkerRules::version);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("factions"), &WalkerRules::factions);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("starter_design", "faction"), &WalkerRules::starter_design);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("stats", "design_json"), &WalkerRules::stats);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("legs"), &WalkerRules::legs);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("sizes", "legs"), &WalkerRules::sizes);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("weapons"), &WalkerRules::weapons);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("shields"), &WalkerRules::shields);
}
String WalkerRules::version() { return S(version::text()); }
Array WalkerRules::factions() {
    Array out;
    for (int i = 0; i < FACTION_COUNT; i++) {
        const Faction& f = faction(i);
        Dictionary d;
        d["id"] = i; d["name"] = S(f.name); d["short"] = S(f.shortName); d["tagline"] = S(f.tagline); d["region"] = S(f.region);
        d["lore"] = S(f.lore); d["trait"] = S(f.traitName); d["trait_desc"] = S(f.traitDesc);
        Array th; for (int t = 0; t < 4; t++) th.push_back(S(f.theaters[t]));
        d["theaters"] = th;
        const TechProfile& t = f.tech;   // only what differs from the baseline
        String line;
        auto add = [&](const char* n, float v) { if (std::fabs(v - 1) > 1e-3f) line += String(n) + " x" + String::num(v, 2) + "  "; };
        add("Armour", t.armor); add("Shields", t.shield); add("Cannons", t.cannon); add("Energy", t.energy); add("Missiles", t.missile);
        add("Reactor", t.power); add("Speed", t.speed); add("Turning", t.turn); add("Cooling", t.cooling); add("Fire control", t.accuracy);
        add("Range", t.range); add("Guidance", t.homing); add("Cost", t.cost);
        if (t.regen > 0) line += "Field repairs  ";
        if (t.deathBlast > 0) line += "Reactors explode  ";
        if (t.orbital) line += "Orbital strike  ";
        if (t.airSupport) line += "Air support  ";
        d["tech"] = line;
        String own;   // the weapons only this faction builds
        for (auto& w : weaponList()) {
            if (w.access == ALL_FACTIONS || !factionBuilds(w, (FactionId)i)) continue;
            int n = 0; for (int k = 0; k < FACTION_COUNT; k++) if (w.access >> k & 1) n++;
            if (n != 1) continue;
            if (!own.is_empty()) own += ", ";
            own += S(w.name);
        }
        d["own"] = own;
        d["primary"] = C(f.primary); d["secondary"] = C(f.secondary); d["accent"] = C(f.accent);
        out.push_back(d);
    }
    return out;
}
String WalkerRules::starter_design(int f) { return S(designToJson(starterDesign(f)).c_str()); }
Dictionary WalkerRules::stats(const String& json) {
    MechDesign d;
    if (!designFromJson(json.utf8().get_data(), d)) return Dictionary();
    return statsDict(d);
}
Array WalkerRules::legs() {
    Array out;
    for (int i = 0; i < CHASSIS_COUNT; i++) {
        const LegType& L = legType(i);
        Dictionary d; d["name"] = S(L.name); d["desc"] = S(L.desc); d["legs"] = L.legs;
        d["speed"] = L.speed; d["load"] = L.load; d["stability"] = L.stability; d["turn"] = L.turn; d["extra_hardpoints"] = L.extraHardpoints;
        out.push_back(d);
    }
    return out;
}
Array WalkerRules::sizes(int legs) {
    Array out;
    for (int i = 0; i < SIZE_COUNT; i++) {
        const Chassis& c = chassis(legs, i);
        Dictionary d; d["name"] = S(sizeClass(i).name); d["desc"] = S(sizeClass(i).desc); d["mass"] = c.mass; d["hardpoints"] = (int)c.hardpoints.size();
        d["max_mass"] = c.maxMass; d["armor"] = c.armor; d["speed"] = c.speed; d["power"] = c.power;
        out.push_back(d);
    }
    return out;
}
Array WalkerRules::weapons() {
    Array out;
    for (auto& w : weaponList()) {
        Dictionary d;
        d["id"] = String(w.id); d["name"] = S(w.name); d["category"] = S(w.category); d["desc"] = S(w.desc); d["size"] = w.size;
        d["kind"] = S(kindName(w.kind)); d["mass"] = w.mass; d["power"] = w.power; d["heat"] = w.heat; d["damage"] = w.damage;
        d["count"] = w.count; d["cooldown"] = w.cooldown; d["range"] = w.range; d["splash"] = w.splash; d["ammo"] = w.ammo;
        d["cost"] = w.cost; d["tier"] = w.tier; d["starter"] = w.starter;
        String who;
        if (w.access == ALL_FACTIONS) who = "Everyone";
        else {
            int n = 0; for (int i = 0; i < FACTION_COUNT; i++) if (w.access >> i & 1) n++;
            bool allBut = n == FACTION_COUNT - 1;
            String list;
            for (int i = 0; i < FACTION_COUNT; i++) if (((w.access >> i & 1) != 0) != allBut) { if (!list.is_empty()) list += ", "; list += S(faction(i).shortName); }
            who = (allBut ? "All but " : "") + list;
        }
        d["built_by"] = who;
        out.push_back(d);
    }
    return out;
}
Array WalkerRules::shields() {
    Array out; for (int i = 0; i <= MAX_SHIELD; i++) out.push_back(S(shieldName(i)));
    return out;
}
}
