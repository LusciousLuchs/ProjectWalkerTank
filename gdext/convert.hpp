// Project Walker (Godot) - the g3 drawing layer's captured triangles into a Godot mesh.
#pragma once
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/material.hpp>
#include "draw3d.hpp"

namespace walker {
// Replace `mesh`'s surfaces with what g3 captured (moved by `offset`). Triangles are wound the way Godot wants (front
// faces clockwise) from the normals g3 gave, so double-sided materials light both sides right. With `see` given,
// see-through triangles (alpha below 1) go in a second surface drawn with that material.
void sinkToMesh(godot::ArrayMesh* mesh, V3 offset = {0, 0, 0}, const godot::Ref<godot::Material>& solid = {},
                const godot::Ref<godot::Material>& see = {});

// Camera-facing soft sprites (particles, marks on the ground) as one surface: a quad each, UV 0..1 across it.
struct SpriteBatch {
    std::vector<float> pos, uv; std::vector<float> col;
    void clear() { pos.clear(); uv.clear(); col.clear(); }
    void quad(V3 a, V3 b, V3 c, V3 d, float r, float g, float bl, float al);
    void add(godot::ArrayMesh* mesh, const godot::Ref<godot::Material>& m) const;
};
}
