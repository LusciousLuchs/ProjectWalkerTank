// Project Walker (Godot) - WalkerCampaign: a player's campaign (one faction): research points, what's researched, the
// operations won, the walker they take in. Saved as the same JSON as the raylib game's.
#pragma once
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/array.hpp>
#include "campaign.hpp"

namespace walker {
class WalkerDesign;
class WalkerCampaign : public godot::RefCounted {
    GDCLASS(WalkerCampaign, godot::RefCounted)
protected:
    static void _bind_methods();
public:
    Campaign c;
    void begin(int faction);                       // a fresh campaign
    bool load_json(const godot::String& json);
    godot::String to_json() const;
    int faction() const { return c.faction; }
    int rp() const { return c.rp; }
    int tier() const { return c.tier(); }
    int won_count() const;
    godot::Array research_tree() const;            // {id, name, desc, tier, cost, kind, weapon, blocker, done}
    bool research(const godot::String& id);
    bool tier_open(int t) const { return c.tierOpen(t); }
    int researched_in(int t) const { return c.researchedIn(t); }
    godot::Array operations() const;               // {name, theater, brief, tier, enemy, enemy2, count, count2, ...}
    godot::Dictionary battle_config(int op) const; // for WalkerBattle.start
    int win(int op) { return c.win(op); }
    godot::String design_json() const;
    void set_design_json(const godot::String& json);
    // what the player may build
    bool leg_ok(int legType) const { return c.unlocks().legOk(legType); }
    bool weapon_ok(const godot::String& id) const;
    bool shield_ok(int tier) const { return c.unlocks().shieldOk(tier); }
    godot::Array locked_parts(const godot::String& design_json) const;
};
}
