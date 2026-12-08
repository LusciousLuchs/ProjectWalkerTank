#include "walker_design.hpp"
#include <cmath>
#include <algorithm>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>

using namespace godot;

namespace walker {
static String S(const std::string& s) { return String::utf8(s.c_str()); }

Dictionary statsDict(const MechDesign& d) {
    MechStats s = computeStats(d);
    Dictionary out;
    out["mass"] = s.mass; out["max_mass"] = s.maxMass; out["load_ratio"] = s.loadRatio; out["armor"] = s.armor; out["structure"] = s.structure;
    out["shield"] = s.shield; out["speed"] = s.speed; out["turn"] = s.turn; out["stability"] = s.stability;
    out["power"] = s.power; out["power_use"] = s.powerUse; out["heat_per_sec"] = s.heatPerSec; out["cooling"] = s.cooling;
    out["dps"] = s.dps; out["alpha"] = s.alpha; out["avg_range"] = s.avgRange; out["range"] = s.maxRange; out["cost"] = s.cost;
    out["weapons"] = s.weapons; out["plate_mm"] = s.plateMM; out["hull_volume"] = s.hullVolume;
    out["frame"] = S(chassisOf(d).name);
    Array w; for (auto& x : s.warnings) w.push_back(S(x));
    out["warnings"] = w;
    return out;
}

void WalkerDesign::_bind_methods() {
    ClassDB::bind_method(D_METHOD("load_json", "json"), &WalkerDesign::load_json);
    ClassDB::bind_method(D_METHOD("to_json"), &WalkerDesign::to_json);
    ClassDB::bind_method(D_METHOD("get_field", "key"), &WalkerDesign::get_field);
    ClassDB::bind_method(D_METHOD("set_field", "key", "value"), &WalkerDesign::set_field);
    ClassDB::bind_method(D_METHOD("set_frame", "leg_type", "size"), &WalkerDesign::set_frame);
    ClassDB::bind_method(D_METHOD("hardpoints"), &WalkerDesign::hardpoints);
    ClassDB::bind_method(D_METHOD("set_mount", "hardpoint", "weapon_id"), &WalkerDesign::set_mount);
    ClassDB::bind_method(D_METHOD("set_group", "hardpoint", "group"), &WalkerDesign::set_group);
    ClassDB::bind_method(D_METHOD("strip"), &WalkerDesign::strip);
    ClassDB::bind_method(D_METHOD("apply_livery", "faction"), &WalkerDesign::apply_livery);
    ClassDB::bind_method(D_METHOD("set_armor", "tier"), &WalkerDesign::set_armor);
    ClassDB::bind_method(D_METHOD("has_hull"), &WalkerDesign::has_hull);
    ClassDB::bind_method(D_METHOD("reset_hull"), &WalkerDesign::reset_hull);
    ClassDB::bind_method(D_METHOD("stats"), &WalkerDesign::stats);
    ClassDB::bind_method(D_METHOD("frame"), &WalkerDesign::frame);
}

bool WalkerDesign::load_json(const String& json) {
    MechDesign n;
    if (!designFromJson(json.utf8().get_data(), n)) return false;
    d = n; return true;
}
String WalkerDesign::to_json() const { return S(designToJson(d)); }

static Color C(const float* c) { return Color(c[0], c[1], c[2]); }
static void setC(float* c, const Variant& v) { Color x = v; c[0] = x.r; c[1] = x.g; c[2] = x.b; }

Variant WalkerDesign::get_field(const String& k) const {
    if (k == "name") return S(d.name);
    if (k == "number") return S(d.number);
    if (k == "faction") return d.faction;
    if (k == "leg_type") return d.legType;
    if (k == "size") return d.size;
    if (k == "armor_tier") return d.armorTier;
    if (k == "reactor_tier") return d.reactorTier;
    if (k == "shield_tier") return d.shieldTier;
    if (k == "heat_sinks") return d.heatSinks;
    if (k == "hull_style") return d.hullStyle;
    if (k == "cockpit") return d.cockpit;
    if (k == "leg_style") return d.legStyle;
    if (k == "pattern") return d.pattern;
    if (k == "emblem") return d.emblem;
    if (k == "plating") return d.plating;
    if (k == "details") return d.details;
    if (k == "primary") return C(d.primary);
    if (k == "secondary") return C(d.secondary);
    if (k == "accent") return C(d.accent);
    return Variant();
}
void WalkerDesign::set_field(const String& k, const Variant& v) {
    if (k == "name") d.name = String(v).utf8().get_data();
    else if (k == "number") d.number = String(v).substr(0, 3).utf8().get_data();
    else if (k == "faction") d.faction = std::clamp((int)v, 0, FACTION_COUNT - 1);
    else if (k == "reactor_tier") d.reactorTier = std::clamp((int)v, 0, 2);
    else if (k == "shield_tier") d.shieldTier = std::clamp((int)v, 0, MAX_SHIELD);
    else if (k == "heat_sinks") d.heatSinks = std::clamp((int)v, 0, 8);
    else if (k == "hull_style") d.hullStyle = std::clamp((int)v, 0, 3);
    else if (k == "cockpit") d.cockpit = std::clamp((int)v, 0, 3);
    else if (k == "leg_style") d.legStyle = std::clamp((int)v, 0, 2);
    else if (k == "pattern") d.pattern = std::clamp((int)v, 0, 4);
    else if (k == "emblem") d.emblem = std::clamp((int)v, 0, 5);
    else if (k == "plating") d.plating = std::clamp((int)v, 0, 3);
    else if (k == "details") d.details = (int)v;
    else if (k == "primary") setC(d.primary, v);
    else if (k == "secondary") setC(d.secondary, v);
    else if (k == "accent") setC(d.accent, v);
}

void WalkerDesign::set_frame(int legType, int size) {
    const Chassis& old = chassisOf(d);
    d.legType = std::clamp(legType, 0, CHASSIS_COUNT - 1); d.size = std::clamp(size, 0, SIZE_COUNT - 1);
    fitHullToFrame(d, old);
    const Chassis& c = chassisOf(d);   // drop the weapons that no longer fit
    for (int i = (int)d.mounts.size() - 1; i >= 0; i--) {
        const WeaponDef* w = findWeapon(d.mounts[i].weapon);
        if (!w || d.mounts[i].hardpoint >= (int)c.hardpoints.size() || w->size > c.hardpoints[d.mounts[i].hardpoint].size)
            d.mounts.erase(d.mounts.begin() + i);
    }
}

Array WalkerDesign::hardpoints() const {
    Array out;
    const Chassis& c = chassisOf(d);
    for (int i = 0; i < (int)c.hardpoints.size(); i++) {
        Dictionary h;
        h["label"] = S(c.hardpoints[i].label); h["size"] = c.hardpoints[i].size;
        const WeaponDef* w = mountWeapon(d, i);
        h["weapon"] = w ? String(w->id) : String(); h["weapon_name"] = w ? String::utf8(w->name) : String();
        h["desc"] = w ? String::utf8(w->desc) : String();
        int g = 1; for (auto& m : d.mounts) if (m.hardpoint == i) g = m.group;
        h["group"] = g;
        out.push_back(h);
    }
    return out;
}
void WalkerDesign::set_mount(int hp, const String& id) { setMount(d, hp, id.utf8().get_data()); }
void WalkerDesign::set_group(int hp, int g) { for (auto& m : d.mounts) if (m.hardpoint == hp) m.group = std::clamp(g, 1, 2); }
void WalkerDesign::strip() { d.mounts.clear(); }
void WalkerDesign::apply_livery(int f) { d.faction = std::clamp(f, 0, FACTION_COUNT - 1); applyLivery(d, (FactionId)d.faction); }
void WalkerDesign::set_armor(int t) { d.armorTier = std::clamp(t, 0, 3); if (!d.hull.empty()) setAllPlates(d.hull, TIER_MM[d.armorTier]); }

Dictionary WalkerDesign::frame() const {
    const Chassis& c = chassisOf(d);
    Dictionary f;
    f["name"] = S(c.name); f["mass"] = c.mass; f["max_mass"] = c.maxMass; f["speed"] = c.speed; f["turn"] = c.turn;
    f["armor"] = c.armor; f["structure"] = c.structure; f["power"] = c.power; f["hardpoints"] = (int)c.hardpoints.size();
    f["height"] = c.height; f["hull_y"] = c.hullY;
    return f;
}
}
