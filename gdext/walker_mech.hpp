// Project Walker (Godot) - WalkerMech: one walker, drawn by the game's own model code (mechgfx) into a mesh every frame,
// walking on the spot (the workshop's treadmill) or standing still.
#pragma once
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include "mechgfx.hpp"

namespace walker {
class WalkerMech : public godot::MeshInstance3D {
    GDCLASS(WalkerMech, godot::MeshInstance3D)
    MechDesign design;
    MechVis vis;
    godot::Ref<godot::ArrayMesh> mesh;
    float walkZ = 0, time = 0, torsoYaw = 0;
    bool walking = true, still = false, plateView = false;
protected:
    static void _bind_methods();
public:
    WalkerMech();
    void _process(double delta) override;
    void set_design_json(const godot::String& json);
    godot::String get_design_json() const;
    void set_walking(bool w) { walking = w; }
    bool get_walking() const { return walking; }
    void set_torso_yaw(float y) { torsoYaw = y; }
    float get_torso_yaw() const { return torsoYaw; }
    void set_still(bool s) { still = s; }
    bool get_still() const { return still; }
    void set_plate_view(bool v) { plateView = v; }
    bool get_plate_view() const { return plateView; }
    float hull_height() const;     // the hull's middle above the ground
    float height() const;          // the whole walker
};
}
