#include "draw3d.hpp"
#include <cmath>
#include <algorithm>
#include "raylib.h"
#include "rlgl.h"

namespace g3 {
struct Xf { float r[3][3]; float t[3]; };
static Xf cur;
static std::vector<Xf> stack;
static bool emissive = false;
static float alpha = 1;
static const V3 SUN = norm3({-0.45f, 0.85f, 0.40f});

static Xf identity() { Xf x{}; x.r[0][0] = x.r[1][1] = x.r[2][2] = 1; return x; }
void reset() { cur = identity(); stack.clear(); emissive = false; alpha = 1; }
void push() { stack.push_back(cur); }
void pop() { if (!stack.empty()) { cur = stack.back(); stack.pop_back(); } }
void setEmissive(bool on) { emissive = on; }
void setAlpha(float a) { alpha = a; }
static void mulRot(const float m[3][3]) {
    float o[3][3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o[i][j] = cur.r[i][0] * m[0][j] + cur.r[i][1] * m[1][j] + cur.r[i][2] * m[2][j];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) cur.r[i][j] = o[i][j];
}
void translate(float x, float y, float z) {
    for (int i = 0; i < 3; i++) cur.t[i] += cur.r[i][0] * x + cur.r[i][1] * y + cur.r[i][2] * z;
}
void rotY(float a) { float c = std::cos(a), s = std::sin(a); float m[3][3] = {{c, 0, s}, {0, 1, 0}, {-s, 0, c}}; mulRot(m); }
void rotX(float a) { float c = std::cos(a), s = std::sin(a); float m[3][3] = {{1, 0, 0}, {0, c, -s}, {0, s, c}}; mulRot(m); }
void rotZ(float a) { float c = std::cos(a), s = std::sin(a); float m[3][3] = {{c, -s, 0}, {s, c, 0}, {0, 0, 1}}; mulRot(m); }
V3 toWorld(V3 p) {
    return {cur.r[0][0] * p.x + cur.r[0][1] * p.y + cur.r[0][2] * p.z + cur.t[0],
            cur.r[1][0] * p.x + cur.r[1][1] * p.y + cur.r[1][2] * p.z + cur.t[1],
            cur.r[2][0] * p.x + cur.r[2][1] * p.y + cur.r[2][2] * p.z + cur.t[2]};
}
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static unsigned char u8(float v) { return (unsigned char)std::clamp(v * 255.0f, 0.0f, 255.0f); }
// Emit a triangle in world space. `inside` is a point inside the solid: the normal is flipped to face away from it.
static void tri(V3 a, V3 b, V3 c, V3 inside, Col col) {
    V3 n = cross(b - a, c - a);
    float l = len3(n);
    if (l < 1e-9f) return;
    n = n * (1.0f / l);
    V3 mid = (a + b + c) * (1.0f / 3.0f);
    if (dot(n, mid - inside) < 0) n = n * -1.0f;
    float k = 1.0f;
    if (!emissive) {
        float diff = std::max(0.0f, dot(n, SUN));
        k = 0.50f + 0.60f * diff + 0.10f * n.y;
    }
    unsigned char A = (unsigned char)(alpha * 255);
    rlColor4ub(u8(col.r * k), u8(col.g * k), u8(col.b * k), A);
    rlVertex3f(a.x, a.y, a.z); rlVertex3f(b.x, b.y, b.z); rlVertex3f(c.x, c.y, c.z);
}
struct Mesh {
    std::vector<V3> v; std::vector<int> f;     // triangles by index
};
static void drawMesh(const Mesh& m, Col c) {
    V3 ctr{0, 0, 0};
    for (auto& p : m.v) ctr = ctr + p;
    ctr = ctr * (1.0f / std::max<size_t>(1, m.v.size()));
    rlCheckRenderBatchLimit((int)m.f.size() + 6);
    rlBegin(RL_TRIANGLES);
    for (size_t i = 0; i + 2 < m.f.size(); i += 3) tri(m.v[m.f[i]], m.v[m.f[i + 1]], m.v[m.f[i + 2]], ctr, c);
    rlEnd();
}

void box(float w, float h, float l, Col c) {
    Mesh m; float x = w / 2, y = h / 2, z = l / 2;
    for (int i = 0; i < 8; i++) m.v.push_back(toWorld({(i & 1 ? x : -x), (i & 2 ? y : -y), (i & 4 ? z : -z)}));
    int F[36] = {0,1,3, 0,3,2, 4,5,7, 4,7,6, 0,1,5, 0,5,4, 2,3,7, 2,7,6, 0,2,6, 0,6,4, 1,3,7, 1,7,5};
    m.f.assign(F, F + 36);
    drawMesh(m, c);
}
static void extrude(const std::vector<V3>& a, const std::vector<V3>& b, Col c) {   // two parallel caps, same vertex count
    Mesh m; int n = (int)a.size();
    for (auto& p : a) m.v.push_back(p);
    for (auto& p : b) m.v.push_back(p);
    for (int i = 1; i + 1 < n; i++) { m.f.push_back(0); m.f.push_back(i); m.f.push_back(i + 1); m.f.push_back(n); m.f.push_back(n + i); m.f.push_back(n + i + 1); }
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; m.f.push_back(i); m.f.push_back(j); m.f.push_back(n + j); m.f.push_back(i); m.f.push_back(n + j); m.f.push_back(n + i); }
    drawMesh(m, c);
}
void prismX(const std::vector<float>& zy, float width, Col c) {
    std::vector<V3> a, b;
    for (size_t i = 0; i + 1 < zy.size(); i += 2) { a.push_back(toWorld({-width / 2, zy[i + 1], zy[i]})); b.push_back(toWorld({width / 2, zy[i + 1], zy[i]})); }
    extrude(a, b, c);
}
void prismY(const std::vector<float>& xz, float height, Col c) {
    std::vector<V3> a, b;
    for (size_t i = 0; i + 1 < xz.size(); i += 2) { a.push_back(toWorld({xz[i], -height / 2, xz[i + 1]})); b.push_back(toWorld({xz[i], height / 2, xz[i + 1]})); }
    extrude(a, b, c);
}
void frustum(float r0, float r1, float h, int n, Col c) {
    std::vector<V3> a, b;
    for (int i = 0; i < n; i++) {
        float t = 6.2831853f * i / n, s = std::sin(t), co = std::cos(t);
        a.push_back(toWorld({s * r0, -h / 2, co * r0})); b.push_back(toWorld({s * r1, h / 2, co * r1}));
    }
    extrude(a, b, c);
}
void ellipsoid(float rx, float ry, float rz, int rings, int segs, Col c) {
    Mesh m;
    for (int i = 0; i <= rings; i++) {
        float p = 3.14159265f * i / rings, sy = std::cos(p), r = std::sin(p);
        for (int j = 0; j < segs; j++) {
            float t = 6.2831853f * j / segs;
            m.v.push_back(toWorld({std::sin(t) * r * rx, sy * ry, std::cos(t) * r * rz}));
        }
    }
    for (int i = 0; i < rings; i++) for (int j = 0; j < segs; j++) {
        int a = i * segs + j, b = i * segs + (j + 1) % segs, c2 = (i + 1) * segs + j, d = (i + 1) * segs + (j + 1) % segs;
        m.f.push_back(a); m.f.push_back(c2); m.f.push_back(b); m.f.push_back(b); m.f.push_back(c2); m.f.push_back(d);
    }
    drawMesh(m, c);
}
static void basis(V3 a, V3 b, V3& ex, V3& ey, V3& ez) {
    ez = norm3(b - a);
    V3 up = std::fabs(ez.y) > 0.95f ? V3{1, 0, 0} : V3{0, 1, 0};
    ex = norm3(cross(up, ez)); ey = cross(ez, ex);
}
void limb(V3 a, V3 b, float w, float h, Col c) {
    V3 ex, ey, ez; basis(a, b, ex, ey, ez);
    Mesh m;
    for (int i = 0; i < 8; i++) {
        V3 base = (i & 4) ? b : a;
        m.v.push_back(base + ex * ((i & 1 ? 0.5f : -0.5f) * w) + ey * ((i & 2 ? 0.5f : -0.5f) * h));
    }
    int F[36] = {0,1,3, 0,3,2, 4,5,7, 4,7,6, 0,1,5, 0,5,4, 2,3,7, 2,7,6, 0,2,6, 0,6,4, 1,3,7, 1,7,5};
    m.f.assign(F, F + 36);
    drawMesh(m, c);
}
void rod(V3 a, V3 b, float r0, float r1, int n, Col c) {
    V3 ex, ey, ez; basis(a, b, ex, ey, ez);
    std::vector<V3> A, B;
    for (int i = 0; i < n; i++) {
        float t = 6.2831853f * i / n, s = std::sin(t), co = std::cos(t);
        A.push_back(a + ex * (s * r0) + ey * (co * r0)); B.push_back(b + ex * (s * r1) + ey * (co * r1));
    }
    extrude(A, B, c);
}
void quad(float cx, float cy, float cz, float ux, float uy, float uz, float vx, float vy, float vz, Col c) {
    V3 p0 = toWorld({cx - ux - vx, cy - uy - vy, cz - uz - vz}), p1 = toWorld({cx + ux - vx, cy + uy - vy, cz + uz - vz}),
       p2 = toWorld({cx + ux + vx, cy + uy + vy, cz + uz + vz}), p3 = toWorld({cx - ux + vx, cy - uy + vy, cz - uz + vz});
    // flat decal: lit from a fixed normal (no inside point), so pass a point behind it
    V3 n = cross(p1 - p0, p3 - p0);
    rlCheckRenderBatchLimit(12);
    rlBegin(RL_TRIANGLES);
    tri(p0, p1, p2, (p0 + p2) * 0.5f - n, c); tri(p0, p2, p3, (p0 + p2) * 0.5f - n, c);
    rlEnd();
}
void poly(const std::vector<float>& pts, V3 o, V3 ax, V3 ay, Col c) {
    int n = (int)pts.size() / 2;
    if (n < 3) return;
    std::vector<V3> w;
    for (int i = 0; i < n; i++) w.push_back(toWorld({o.x + ax.x * pts[2 * i] + ay.x * pts[2 * i + 1], o.y + ax.y * pts[2 * i] + ay.y * pts[2 * i + 1], o.z + ax.z * pts[2 * i] + ay.z * pts[2 * i + 1]}));
    V3 nrm = cross(w[1] - w[0], w[2] - w[0]);
    V3 ctr{0, 0, 0}; for (auto& p : w) ctr = ctr + p; ctr = ctr * (1.0f / n);
    // the light sees the side we face: orient by the declared axes, assuming the viewer sits on the outward side
    V3 dirOut = cross(toWorld(ax) - toWorld({0, 0, 0}), toWorld(ay) - toWorld({0, 0, 0}));
    (void)nrm;
    rlCheckRenderBatchLimit(3 * n);
    rlBegin(RL_TRIANGLES);
    for (int i = 1; i + 1 < n; i++) tri(w[0], w[i], w[i + 1], ctr - dirOut, c);
    rlEnd();
}
void ground(float cx, float cz, float half, float cell, Col a, Col b, float seed) {
    int n = (int)(half * 2 / cell);
    float x0 = cx - half;
    rlDisableBackfaceCulling();
    for (int i = 0; i < n; i++) {
        rlCheckRenderBatchLimit(6 * n);
        rlBegin(RL_TRIANGLES);
        for (int j = 0; j < n; j++) {
            float x = x0 + i * cell, z = cz - half + j * cell;
            float h = std::sin((i * 12.9898f + j * 78.233f + seed) * 43758.5453f); h = h - std::floor(h);
            Col c = mixc(a, b, h);
            rlColor4ub(u8(c.r), u8(c.g), u8(c.b), 255);
            rlVertex3f(x, 0, z); rlVertex3f(x, 0, z + cell); rlVertex3f(x + cell, 0, z + cell);
            rlVertex3f(x, 0, z); rlVertex3f(x + cell, 0, z + cell); rlVertex3f(x + cell, 0, z);
        }
        rlEnd();
    }
}
}
