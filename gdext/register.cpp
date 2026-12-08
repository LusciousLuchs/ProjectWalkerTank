// Project Walker (Godot) - the extension's entry point: the classes GDScript sees.
#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>
#include "walker_mech.hpp"
#include "walker_rules.hpp"
#include "walker_battle.hpp"
#include "walker_design.hpp"
#include "walker_campaign.hpp"

using namespace godot;

static void initialize(ModuleInitializationLevel level) {
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
    GDREGISTER_CLASS(walker::WalkerMech);
    GDREGISTER_CLASS(walker::WalkerRules);
    GDREGISTER_CLASS(walker::WalkerBattle);
    GDREGISTER_CLASS(walker::WalkerDesign);
    GDREGISTER_CLASS(walker::WalkerCampaign);
}
static void uninitialize(ModuleInitializationLevel) {}

extern "C" GDExtensionBool GDE_EXPORT walker_library_init(GDExtensionInterfaceGetProcAddress get, const GDExtensionClassLibraryPtr lib, GDExtensionInitialization* init) {
    GDExtensionBinding::InitObject o(get, lib, init);
    o.register_initializer(initialize);
    o.register_terminator(uninitialize);
    o.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return o.init();
}
