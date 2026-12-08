// Project Walker (Godot) - WalkerDesign: the walker in the workshop, edited through the game's own rules (frame changes
// scale a shaped hull and drop weapons that no longer fit; livery; armour sets every plate of a shaped hull).
#pragma once
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/array.hpp>
#include "mech.hpp"

namespace walker {
godot::Dictionary statsDict(const MechDesign& d);

class WalkerDesign : public godot::RefCounted {
    GDCLASS(WalkerDesign, godot::RefCounted)
protected:
    static void _bind_methods();
public:
    MechDesign d;
    WalkerDesign() { d = starterDesign(0); }
    bool load_json(const godot::String& json);
    godot::String to_json() const;
    godot::Variant get_field(const godot::String& key) const;   // name, faction, leg_type, size, armor_tier, ...
    void set_field(const godot::String& key, const godot::Variant& v);
    void set_frame(int legType, int size);
    godot::Array hardpoints() const;           // {label, size, weapon, weapon_name, group, desc}
    void set_mount(int hardpoint, const godot::String& weaponId);
    void set_group(int hardpoint, int group);
    void strip();
    void apply_livery(int faction);
    void set_armor(int tier);
    bool has_hull() const { return !d.hull.empty(); }
    void reset_hull() { d.hull = HullShape(); d.hpPlace.clear(); }
    godot::Dictionary stats() const { return statsDict(d); }
    godot::Dictionary frame() const;           // the resolved frame's numbers
};
}
