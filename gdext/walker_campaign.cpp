#include "walker_campaign.hpp"
#include <algorithm>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace walker {
static String S(const std::string& s) { return String::utf8(s.c_str()); }

void WalkerCampaign::_bind_methods() {
    ClassDB::bind_method(D_METHOD("begin", "faction"), &WalkerCampaign::begin);
    ClassDB::bind_method(D_METHOD("load_json", "json"), &WalkerCampaign::load_json);
    ClassDB::bind_method(D_METHOD("to_json"), &WalkerCampaign::to_json);
    ClassDB::bind_method(D_METHOD("faction"), &WalkerCampaign::faction);
    ClassDB::bind_method(D_METHOD("rp"), &WalkerCampaign::rp);
    ClassDB::bind_method(D_METHOD("tier"), &WalkerCampaign::tier);
    ClassDB::bind_method(D_METHOD("won_count"), &WalkerCampaign::won_count);
    ClassDB::bind_method(D_METHOD("research_tree"), &WalkerCampaign::research_tree);
    ClassDB::bind_method(D_METHOD("research", "id"), &WalkerCampaign::research);
    ClassDB::bind_method(D_METHOD("tier_open", "tier"), &WalkerCampaign::tier_open);
    ClassDB::bind_method(D_METHOD("researched_in", "tier"), &WalkerCampaign::researched_in);
    ClassDB::bind_method(D_METHOD("operations"), &WalkerCampaign::operations);
    ClassDB::bind_method(D_METHOD("battle_config", "op"), &WalkerCampaign::battle_config);
    ClassDB::bind_method(D_METHOD("win", "op"), &WalkerCampaign::win);
    ClassDB::bind_method(D_METHOD("design_json"), &WalkerCampaign::design_json);
    ClassDB::bind_method(D_METHOD("set_design_json", "json"), &WalkerCampaign::set_design_json);
    ClassDB::bind_method(D_METHOD("leg_ok", "leg_type"), &WalkerCampaign::leg_ok);
    ClassDB::bind_method(D_METHOD("weapon_ok", "id"), &WalkerCampaign::weapon_ok);
    ClassDB::bind_method(D_METHOD("shield_ok", "tier"), &WalkerCampaign::shield_ok);
    ClassDB::bind_method(D_METHOD("locked_parts", "design_json"), &WalkerCampaign::locked_parts);
}

void WalkerCampaign::begin(int f) { c = newCampaign((FactionId)std::clamp(f, 0, FACTION_COUNT - 1)); }
bool WalkerCampaign::load_json(const String& json) {
    Campaign n;
    if (!campaignFromJson(json.utf8().get_data(), n)) return false;
    c = n; return true;
}
String WalkerCampaign::to_json() const { return S(campaignToJson(c)); }
int WalkerCampaign::won_count() const { int n = 0; for (int w : c.wins) if (w > 0) n++; return n; }

Array WalkerCampaign::research_tree() const {
    Array out;
    for (auto& it : researchTree((FactionId)c.faction)) {
        Dictionary d;
        d["id"] = S(it.id); d["name"] = S(it.name); d["desc"] = S(it.desc); d["tier"] = it.tier; d["cost"] = it.cost;
        d["kind"] = (int)it.kind; d["weapon"] = S(it.weapon);
        std::string why = c.blocker(it);
        d["done"] = why == "Researched"; d["blocker"] = S(why);
        out.push_back(d);
    }
    return out;
}
bool WalkerCampaign::research(const String& id) { return c.research(id.utf8().get_data()); }

Array WalkerCampaign::operations() const {
    Array out;
    auto ops = ::operations((FactionId)c.faction);
    for (int i = 0; i < (int)ops.size(); i++) {
        const Operation& o = ops[i];
        Dictionary d;
        d["name"] = S(o.name); d["theater"] = S(o.theater); d["brief"] = S(o.brief); d["tier"] = o.tier;
        d["enemy"] = o.enemy; d["enemy2"] = o.enemy2; d["count"] = o.count; d["count2"] = o.count2;
        d["tanks"] = o.tanks; d["infantry"] = o.infantry; d["helis"] = o.helis; d["jets"] = o.jets;
        d["difficulty"] = o.difficulty; d["objective"] = String(objectiveName(o.objective)); d["reward"] = o.reward;
        d["state"] = c.opState(i);
        out.push_back(d);
    }
    return out;
}
Dictionary WalkerCampaign::battle_config(int i) const {
    auto ops = ::operations((FactionId)c.faction);
    Dictionary d;
    if (i < 0 || i >= (int)ops.size()) return d;
    const Operation& o = ops[i];
    d["design"] = design_json();
    d["enemy_faction"] = o.enemy; d["enemy_count"] = o.count; d["enemy_faction2"] = o.enemy2; d["enemy_count2"] = o.count2;
    d["enemy_tier"] = c.tier();
    d["tanks"] = o.tanks; d["infantry"] = o.infantry; d["helis"] = o.helis; d["jets"] = o.jets;
    d["hold"] = o.objective == Objective::Hold; d["hold_seconds"] = HOLD_SECONDS; d["hold_radius"] = HOLD_RADIUS;
    d["budget"] = false; d["difficulty"] = o.difficulty;
    d["seed"] = 1000 + c.faction * 100 + i * 7 + (i < (int)c.wins.size() ? c.wins[i] : 0);
    d["campaign_op"] = i;
    return d;
}
String WalkerCampaign::design_json() const { return S(designToJson(c.design)); }
void WalkerCampaign::set_design_json(const String& json) { MechDesign d; if (designFromJson(json.utf8().get_data(), d)) c.design = d; }
bool WalkerCampaign::weapon_ok(const String& id) const {
    const WeaponDef* w = findWeapon(id.utf8().get_data());
    return w && c.unlocks().weapon(*w);
}
Array WalkerCampaign::locked_parts(const String& json) const {
    Array out; MechDesign d;
    if (!designFromJson(json.utf8().get_data(), d)) return out;
    for (auto& x : lockedParts(d, c.unlocks())) out.push_back(S(x));
    return out;
}
}
