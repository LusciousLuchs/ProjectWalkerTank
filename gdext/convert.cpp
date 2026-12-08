#include "convert.hpp"
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>

using namespace godot;

namespace walker {
static void addSurface(ArrayMesh* mesh, const PackedVector3Array& P, const PackedVector3Array* N, const PackedVector2Array& UV,
                       const PackedColorArray& C, const Ref<Material>& m) {
    if (P.size() == 0) return;
    Array arrays; arrays.resize(Mesh::ARRAY_MAX);
    arrays[Mesh::ARRAY_VERTEX] = P; if (N) arrays[Mesh::ARRAY_NORMAL] = *N;
    arrays[Mesh::ARRAY_TEX_UV] = UV; arrays[Mesh::ARRAY_COLOR] = C;
    mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
    if (m.is_valid()) mesh->surface_set_material(mesh->get_surface_count() - 1, m);
}

void sinkToMesh(ArrayMesh* mesh, V3 off, const Ref<Material>& solid, const Ref<Material>& see) {
    mesh->clear_surfaces();
    const g3::Sink& S = g3::sink();
    int n = (int)(S.pos.size() / 3);
    n -= n % 3;
    if (n == 0) return;
    PackedVector3Array P[2], N[2]; PackedVector2Array UV[2]; PackedColorArray C[2];
    int cnt[2] = {0, 0};
    bool split = see.is_valid();
    for (int t = 0; t < n; t += 3) cnt[split && S.col[t * 4 + 3] < 255 ? 1 : 0] += 3;
    for (int k = 0; k < 2; k++) { P[k].resize(cnt[k]); N[k].resize(cnt[k]); UV[k].resize(cnt[k]); C[k].resize(cnt[k]); }
    int o[2] = {0, 0};
    for (int t = 0; t < n; t += 3) {
        int s = split && S.col[t * 4 + 3] < 255 ? 1 : 0;
        int idx[3] = {t, t + 1, t + 2};
        Vector3 a(S.pos[t * 3], S.pos[t * 3 + 1], S.pos[t * 3 + 2]), b(S.pos[t * 3 + 3], S.pos[t * 3 + 4], S.pos[t * 3 + 5]),
                c(S.pos[t * 3 + 6], S.pos[t * 3 + 7], S.pos[t * 3 + 8]);
        Vector3 nn(0, 0, 0);
        for (int k = 0; k < 3; k++) nn += Vector3(S.nrm[(t + k) * 3], S.nrm[(t + k) * 3 + 1], S.nrm[(t + k) * 3 + 2]);
        if ((b - a).cross(c - a).dot(nn) > 0) std::swap(idx[1], idx[2]);   // Godot: clockwise from the front
        Vector3* pp = P[s].ptrw(); Vector3* np = N[s].ptrw(); Vector2* up = UV[s].ptrw(); Color* cp = C[s].ptrw();
        for (int k = 0; k < 3; k++) {
            int i = idx[k], w = o[s]++;
            pp[w] = Vector3(S.pos[i * 3] + off.x, S.pos[i * 3 + 1] + off.y, S.pos[i * 3 + 2] + off.z);
            np[w] = Vector3(S.nrm[i * 3], S.nrm[i * 3 + 1], S.nrm[i * 3 + 2]);
            up[w] = Vector2(S.uv[i * 2], S.uv[i * 2 + 1]);
            cp[w] = Color(S.col[i * 4] / 255.0f, S.col[i * 4 + 1] / 255.0f, S.col[i * 4 + 2] / 255.0f, S.col[i * 4 + 3] / 255.0f);
        }
    }
    addSurface(mesh, P[0], &N[0], UV[0], C[0], solid);
    addSurface(mesh, P[1], &N[1], UV[1], C[1], see);
}

void SpriteBatch::quad(V3 a, V3 b, V3 c, V3 d, float r, float g, float bl, float al) {
    V3 q[6] = {a, c, b, a, d, c};   // (clockwise seen from the camera)
    float u[6][2] = {{0, 1}, {1, 0}, {1, 1}, {0, 1}, {0, 0}, {1, 0}};
    for (int k = 0; k < 6; k++) {
        pos.insert(pos.end(), {q[k].x, q[k].y, q[k].z});
        uv.insert(uv.end(), {u[k][0], u[k][1]});
        col.insert(col.end(), {r, g, bl, al});
    }
}
void SpriteBatch::add(ArrayMesh* mesh, const Ref<Material>& m) const {
    int n = (int)pos.size() / 3;
    if (n == 0) return;
    PackedVector3Array P; PackedVector2Array UV; PackedColorArray C;
    P.resize(n); UV.resize(n); C.resize(n);
    for (int i = 0; i < n; i++) {
        P.set(i, Vector3(pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]));
        UV.set(i, Vector2(uv[i * 2], uv[i * 2 + 1]));
        C.set(i, Color(col[i * 4], col[i * 4 + 1], col[i * 4 + 2], col[i * 4 + 3]));
    }
    addSurface(mesh, P, nullptr, UV, C, m);
}
}
