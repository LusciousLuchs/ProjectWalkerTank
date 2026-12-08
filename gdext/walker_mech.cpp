#include "walker_mech.hpp"
#include <algorithm>
#include <godot_cpp/core/class_db.hpp>
#include "convert.hpp"

using namespace godot;

namespace walker {
WalkerMech::WalkerMech() { design = starterDesign(0); mesh.instantiate(); set_mesh(mesh); }

void WalkerMech::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_design_json", "json"), &WalkerMech::set_design_json);
    ClassDB::bind_method(D_METHOD("get_design_json"), &WalkerMech::get_design_json);
    ClassDB::bind_method(D_METHOD("set_walking", "on"), &WalkerMech::set_walking);
    ClassDB::bind_method(D_METHOD("get_walking"), &WalkerMech::get_walking);
    ClassDB::bind_method(D_METHOD("set_torso_yaw", "yaw"), &WalkerMech::set_torso_yaw);
    ClassDB::bind_method(D_METHOD("get_torso_yaw"), &WalkerMech::get_torso_yaw);
    ClassDB::bind_method(D_METHOD("set_still", "on"), &WalkerMech::set_still);
    ClassDB::bind_method(D_METHOD("get_still"), &WalkerMech::get_still);
    ClassDB::bind_method(D_METHOD("set_plate_view", "on"), &WalkerMech::set_plate_view);
    ClassDB::bind_method(D_METHOD("get_plate_view"), &WalkerMech::get_plate_view);
    ClassDB::bind_method(D_METHOD("hull_height"), &WalkerMech::hull_height);
    ClassDB::bind_method(D_METHOD("height"), &WalkerMech::height);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "design_json", PROPERTY_HINT_MULTILINE_TEXT), "set_design_json", "get_design_json");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "walking"), "set_walking", "get_walking");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "torso_yaw"), "set_torso_yaw", "get_torso_yaw");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "still"), "set_still", "get_still");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "plate_view"), "set_plate_view", "get_plate_view");
}

void WalkerMech::set_design_json(const String& json) {
    MechDesign d;
    if (!designFromJson(json.utf8().get_data(), d)) return;
    bool sameFrame = d.legType == design.legType && d.size == design.size;   // (keep the gait going through small edits)
    design = d;
    if (!sameFrame) vis = MechVis();
}
String WalkerMech::get_design_json() const { return String::utf8(designToJson(design).c_str()); }
float WalkerMech::hull_height() const { return chassisOf(design).hullY; }
float WalkerMech::height() const { return chassisOf(design).height; }

void WalkerMech::_process(double delta) {
    float dt = (float)std::min(delta, 0.05);
    time += dt;
    MechPose p; p.time = time; p.legYaw = 0; p.torsoYaw = torsoYaw; p.still = still; p.plateView = plateView;
    MechStats st = computeStats(design);
    float sp = walking && !still ? std::min(st.speed, 8.5f) : 0;
    p.vz = sp; p.speed = sp; walkZ += sp * dt;
    if (walkZ > 300) { for (auto& f : vis.feet) { f.planted.z -= 300; f.from.z -= 300; f.to.z -= 300; } walkZ -= 300; }
    p.z = walkZ; p.walkDist = walkZ;
    updateGait(vis, design, p, dt);
    std::vector<bool> none; p.hpDestroyed = &none;
    g3::reset(); g3::sink().clear();
    drawMech(design, vis, p);
    sinkToMesh(mesh.ptr(), {0, 0, -walkZ});   // (the treadmill: the walker stays where the node is)
}
}
