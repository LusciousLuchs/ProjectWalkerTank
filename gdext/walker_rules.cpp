#include "walker_rules.hpp"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include "mech.hpp"
#include "factions.hpp"
#include "version.hpp"

using namespace godot;

namespace walker {
static String S(const char* s) { return String::utf8(s ? s : ""); }
static Color C(const float* c) { return Color(c[0], c[1], c[2]); }

void WalkerRules::_bind_methods() {
    ClassDB::bind_static_method("WalkerRules", D_METHOD("version"), &WalkerRules::version);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("factions"), &WalkerRules::factions);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("starter_design", "faction"), &WalkerRules::starter_design);
    ClassDB::bind_static_method("WalkerRules", D_METHOD("stats", "design_json"), &WalkerRules::stats);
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
    MechDesign d; Dictionary out;
    if (!designFromJson(json.utf8().get_data(), d)) return out;
    MechStats s = computeStats(d);
    out["mass"] = s.mass; out["max_mass"] = s.maxMass; out["armor"] = s.armor; out["structure"] = s.structure;
    out["shield"] = s.shield; out["speed"] = s.speed; out["turn"] = s.turn; out["power"] = s.power; out["power_use"] = s.powerUse;
    out["heat_per_sec"] = s.heatPerSec; out["cooling"] = s.cooling; out["dps"] = s.dps; out["alpha"] = s.alpha;
    out["range"] = s.maxRange; out["cost"] = s.cost; out["weapons"] = s.weapons;
    out["frame"] = S(chassisOf(d).name.c_str());
    Array w; for (auto& x : s.warnings) w.push_back(S(x.c_str()));
    out["warnings"] = w;
    return out;
}
}
