#include "walker_rules.hpp"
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
        d["speed"] = L.speed; d["load"] = L.load; d["stability"] = L.stability;
        out.push_back(d);
    }
    return out;
}
Array WalkerRules::sizes(int legs) {
    Array out;
    for (int i = 0; i < SIZE_COUNT; i++) {
        const Chassis& c = chassis(legs, i);
        Dictionary d; d["name"] = S(sizeClass(i).name); d["desc"] = S(sizeClass(i).desc); d["mass"] = c.mass; d["hardpoints"] = (int)c.hardpoints.size();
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
        d["cost"] = w.cost; d["tier"] = w.tier;
        out.push_back(d);
    }
    return out;
}
Array WalkerRules::shields() {
    Array out; for (int i = 0; i <= MAX_SHIELD; i++) out.push_back(S(shieldName(i)));
    return out;
}
}
