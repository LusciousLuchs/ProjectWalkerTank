// Project Walker (Godot) - WalkerRules: the game's rules for the screens (GDScript): factions, starting designs, stats.
#pragma once
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace walker {
class WalkerRules : public godot::Object {
    GDCLASS(WalkerRules, godot::Object)
protected:
    static void _bind_methods();
public:
    static godot::String version();
    static godot::Array factions();
    static godot::String starter_design(int faction);
    static godot::Dictionary stats(const godot::String& design_json);
    static godot::Array legs();                 // leg layouts: name, desc, legs, speed, load, stability
    static godot::Array sizes(int legs);        // sizes for a leg layout: name, desc, mass, hardpoints
    static godot::Array weapons();              // the whole roster
    static godot::Array shields();              // shield generator names by tier
};
}
