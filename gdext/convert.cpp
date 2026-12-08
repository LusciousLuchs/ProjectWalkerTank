#include "convert.hpp"
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>

using namespace godot;

namespace walker {
void sinkToMesh(ArrayMesh* mesh, V3 off) {
    mesh->clear_surfaces();
    const g3::Sink& S = g3::sink();
    int n = (int)(S.pos.size() / 3);
    n -= n % 3;
    if (n == 0) return;
    PackedVector3Array P, N; PackedVector2Array UV; PackedColorArray C;
    P.resize(n); N.resize(n); UV.resize(n); C.resize(n);
    Vector3* pp = P.ptrw(); Vector3* np = N.ptrw(); Vector2* up = UV.ptrw(); Color* cp = C.ptrw();
    for (int t = 0; t < n; t += 3) {
        int idx[3] = {t, t + 1, t + 2};
        Vector3 a(S.pos[t * 3], S.pos[t * 3 + 1], S.pos[t * 3 + 2]), b(S.pos[t * 3 + 3], S.pos[t * 3 + 4], S.pos[t * 3 + 5]),
                c(S.pos[t * 3 + 6], S.pos[t * 3 + 7], S.pos[t * 3 + 8]);
        Vector3 nn(0, 0, 0);
        for (int k = 0; k < 3; k++) nn += Vector3(S.nrm[(t + k) * 3], S.nrm[(t + k) * 3 + 1], S.nrm[(t + k) * 3 + 2]);
        if ((b - a).cross(c - a).dot(nn) > 0) std::swap(idx[1], idx[2]);   // Godot: clockwise from the front
        for (int k = 0; k < 3; k++) {
            int i = idx[k], o = t + k;
            pp[o] = Vector3(S.pos[i * 3] + off.x, S.pos[i * 3 + 1] + off.y, S.pos[i * 3 + 2] + off.z);
            np[o] = Vector3(S.nrm[i * 3], S.nrm[i * 3 + 1], S.nrm[i * 3 + 2]);
            up[o] = Vector2(S.uv[i * 2], S.uv[i * 2 + 1]);
            cp[o] = Color(S.col[i * 4] / 255.0f, S.col[i * 4 + 1] / 255.0f, S.col[i * 4 + 2] / 255.0f, S.col[i * 4 + 3] / 255.0f);
        }
    }
    Array arrays; arrays.resize(Mesh::ARRAY_MAX);
    arrays[Mesh::ARRAY_VERTEX] = P; arrays[Mesh::ARRAY_NORMAL] = N; arrays[Mesh::ARRAY_TEX_UV] = UV; arrays[Mesh::ARRAY_COLOR] = C;
    mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
}
}
