// Project Walker (Godot) - the g3 drawing layer's captured triangles into a Godot mesh.
#pragma once
#include <godot_cpp/classes/array_mesh.hpp>
#include "draw3d.hpp"

namespace walker {
// Replace `mesh`'s surfaces with what g3 captured (moved by `offset`). Triangles are wound the way Godot wants (front
// faces clockwise) from the normals g3 gave, so double-sided materials light both sides right.
void sinkToMesh(godot::ArrayMesh* mesh, V3 offset = {0, 0, 0});
}
