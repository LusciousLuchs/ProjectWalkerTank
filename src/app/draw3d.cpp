#include "draw3d.hpp"
#include <cmath>
#include <algorithm>
#ifdef WALKER_G3_SINK
// (the Godot build) no raylib: every vertex goes into g3::sink() for the engine to turn into a mesh
namespace g3 {
static Sink gSink;
Sink& sink() { return gSink; }
void Sink::clear() { pos.clear(); nrm.clear(); uv.clear(); col.clear(); }
}
#define RL_TRIANGLES 4
static float sN[3], sUV[2]; static unsigned char sC[4] = {255, 255, 255, 255};
static inline void rlBegin(int) {}
static inline void rlEnd() {}
static inline bool rlCheckRenderBatchLimit(int) { return false; }
static inline void rlColor4ub(unsigned char r, unsigned char g, unsigned char b, unsigned char a) { sC[0] = r; sC[1] = g; sC[2] = b; sC[3] = a; }
static inline void rlNormal3f(float x, float y, float z) { sN[0] = x; sN[1] = y; sN[2] = z; }
static inline void rlTexCoord2f(float u, float v) { sUV[0] = u; sUV[1] = v; }
static inline void rlVertex3f(float x, float y, float z) {
    auto& S = g3::gSink;
    S.pos.insert(S.pos.end(), {x, y, z}); S.nrm.insert(S.nrm.end(), {sN[0], sN[1], sN[2]});
    S.uv.insert(S.uv.end(), {sUV[0], sUV[1]}); S.col.insert(S.col.end(), {sC[0], sC[1], sC[2], sC[3]});
}
#else
#include "raylib.h"
#include "rlgl.h"
#endif

namespace g3 {
struct Xf { float r[3][3]; float t[3]; float metal, rough; int special; };
static Xf cur;
static std::vector<Xf> stack;
static bool emissive = false, cpuLit = false;
static float glow = 1, alpha = 1;
static const V3 SUN = norm3({-0.45f, 0.85f, 0.40f});

static Xf identity() { Xf x{}; x.r[0][0] = x.r[1][1] = x.r[2][2] = 1; x.metal = 0.25f; x.rough = 0.5f; x.special = 0; return x; }
void reset() { cur = identity(); stack.clear(); emissive = false; alpha = 1; glow = 1; }
void push() { stack.push_back(cur); }
void pop() { if (!stack.empty()) { cur = stack.back(); stack.pop_back(); } }
void setEmissive(bool on, float b) { emissive = on; glow = b; }
void setAlpha(float a) { alpha = a; }
void setMaterial(float metal, float rough) { cur.metal = metal; cur.rough = rough; }
void setSpecial(int code) { cur.special = code; }
void setCpuLighting(bool on) { cpuLit = on; }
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
V3 toWorldDir(V3 p) {
    return {cur.r[0][0] * p.x + cur.r[0][1] * p.y + cur.r[0][2] * p.z,
            cur.r[1][0] * p.x + cur.r[1][1] * p.y + cur.r[1][2] * p.z,
            cur.r[2][0] * p.x + cur.r[2][1] * p.y + cur.r[2][2] * p.z};
}
V3 toWorld(V3 p) { V3 d = toWorldDir(p); return {d.x + cur.t[0], d.y + cur.t[1], d.z + cur.t[2]}; }
void frameAt(V3 o, V3 ex, V3 ey, V3 ez) {
    V3 ax[3] = {ex, ey, ez};
    for (int i = 0; i < 3; i++) { cur.r[0][i] = ax[i].x; cur.r[1][i] = ax[i].y; cur.r[2][i] = ax[i].z; }
    cur.t[0] = o.x; cur.t[1] = o.y; cur.t[2] = o.z;
}
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static unsigned char u8(float v) { return (unsigned char)std::clamp(v * 255.0f, 0.0f, 255.0f); }
// the material code every vertex carries (see draw3d.hpp)
static void material() {
    if (emissive) rlTexCoord2f(0, 2 + glow);
    else if (cur.special) rlTexCoord2f(-(float)cur.special, cur.rough);
    else rlTexCoord2f(cur.metal, cur.rough);
}
static void vert(V3 p, V3 n, Col col) {
    if (cpuLit) {
        float k = 1.0f;
        if (!emissive) { float diff = std::max(0.0f, dot(n, SUN)); k = 0.50f + 0.60f * diff + 0.10f * n.y; }
        rlColor4ub(u8(col.r * k), u8(col.g * k), u8(col.b * k), u8(alpha));
    } else rlColor4ub(u8(col.r), u8(col.g), u8(col.b), u8(alpha));
    rlNormal3f(n.x, n.y, n.z);
    material();
    rlVertex3f(p.x, p.y, p.z);
}
// a flat triangle in world space. `inside` is a point inside the solid: the normal faces away from it.
static void tri(V3 a, V3 b, V3 c, V3 inside, Col col) {
    V3 n = cross(b - a, c - a);
    float l = len3(n);
    if (l < 1e-9f) return;
    n = n * (1.0f / l);
    V3 mid = (a + b + c) * (1.0f / 3.0f);
    if (dot(n, mid - inside) < 0) n = n * -1.0f;
    vert(a, n, col); vert(b, n, col); vert(c, n, col);
}
// a smooth triangle: each corner its own normal
static void triN(V3 a, V3 na, V3 b, V3 nb, V3 c, V3 nc, Col col) { vert(a, na, col); vert(b, nb, col); vert(c, nc, col); }

struct Mesh { std::vector<V3> v; std::vector<int> f; };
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
// a box with its twelve edges cut off: 26 faces, each lit on its own, so edges catch the light like real plate
void bevelBox(float w, float h, float l, float b, Col c) {
    b = std::min({b, w * 0.45f, h * 0.45f, l * 0.45f});
    if (b <= 0.001f) { box(w, h, l, c); return; }
    float X = w / 2, Y = h / 2, Z = l / 2;
    // the 24 corners of the cut box: each original corner becomes three points, one on each face it touches
    std::vector<V3> P;
    for (int i = 0; i < 8; i++) {
        float sx = i & 1 ? 1.f : -1.f, sy = i & 2 ? 1.f : -1.f, sz = i & 4 ? 1.f : -1.f;
        P.push_back(toWorld({sx * X, sy * (Y - b), sz * (Z - b)}));   // on the x face
        P.push_back(toWorld({sx * (X - b), sy * Y, sz * (Z - b)}));   // on the y face
        P.push_back(toWorld({sx * (X - b), sy * (Y - b), sz * Z}));   // on the z face
    }
    V3 ctr = toWorld({0, 0, 0});
    auto id = [](int sx, int sy, int sz, int k) { return (((sx > 0) ? 1 : 0) | ((sy > 0) ? 2 : 0) | ((sz > 0) ? 4 : 0)) * 3 + k; };
    rlCheckRenderBatchLimit(26 * 6);
    rlBegin(RL_TRIANGLES);
    auto q4 = [&](int a, int b2, int c2, int d) { tri(P[a], P[b2], P[c2], ctr, c); tri(P[a], P[c2], P[d], ctr, c); };
    for (int s = -1; s <= 1; s += 2) {
        q4(id(s, -1, -1, 0), id(s, 1, -1, 0), id(s, 1, 1, 0), id(s, -1, 1, 0));   // x faces
        q4(id(-1, s, -1, 1), id(1, s, -1, 1), id(1, s, 1, 1), id(-1, s, 1, 1));   // y faces
        q4(id(-1, -1, s, 2), id(1, -1, s, 2), id(1, 1, s, 2), id(-1, 1, s, 2));   // z faces
    }
    for (int s = -1; s <= 1; s += 2) for (int t = -1; t <= 1; t += 2) {
        q4(id(s, t, -1, 0), id(s, t, 1, 0), id(s, t, 1, 1), id(s, t, -1, 1));     // edges along z
        q4(id(s, -1, t, 0), id(s, 1, t, 0), id(s, 1, t, 2), id(s, -1, t, 2));     // edges along y
        q4(id(-1, s, t, 1), id(1, s, t, 1), id(1, s, t, 2), id(-1, s, t, 2));     // edges along x
    }
    for (int i = 0; i < 8; i++) tri(P[i * 3], P[i * 3 + 1], P[i * 3 + 2], ctr, c);   // corner triangles
    rlEnd();
}
static void extrude(const std::vector<V3>& a, const std::vector<V3>& b, Col c) {   // two parallel caps, same vertex count
    Mesh m; int n = (int)a.size();
    for (auto& p : a) m.v.push_back(p);
    for (auto& p : b) m.v.push_back(p);
    for (int i = 1; i + 1 < n; i++) { m.f.push_back(0); m.f.push_back(i); m.f.push_back(i + 1); m.f.push_back(n); m.f.push_back(n + i); m.f.push_back(n + i + 1); }
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; m.f.push_back(i); m.f.push_back(j); m.f.push_back(n + j); m.f.push_back(i); m.f.push_back(n + j); m.f.push_back(n + i); }
    drawMesh(m, c);
}
// a round solid between two rings: flat caps, sides shaded smooth (normals from the cone's slope)
static void smoothTube(V3 a, V3 b, V3 ex, V3 ey, float r0, float r1, int n, Col c) {
    V3 ax = b - a; float h = len3(ax); V3 ez = ax * (1.0f / std::max(h, 1e-6f));
    float slope = (r0 - r1) / std::max(h, 1e-6f);
    rlCheckRenderBatchLimit(n * 12 + 6);
    rlBegin(RL_TRIANGLES);
    V3 ctr = (a + b) * 0.5f;
    for (int i = 0; i < n; i++) {
        float t0 = 6.2831853f * i / n, t1 = 6.2831853f * (i + 1) / n;
        V3 d0 = ex * std::sin(t0) + ey * std::cos(t0), d1 = ex * std::sin(t1) + ey * std::cos(t1);
        V3 n0 = norm3(d0 + ez * slope), n1 = norm3(d1 + ez * slope);
        V3 A0 = a + d0 * r0, A1 = a + d1 * r0, B0 = b + d0 * r1, B1 = b + d1 * r1;
        triN(A0, n0, A1, n1, B1, n1, c); triN(A0, n0, B1, n1, B0, n0, c);
        if (r0 > 1e-4f) tri(a, A0, A1, ctr, c);
        if (r1 > 1e-4f) tri(b, B0, B1, ctr, c);
    }
    rlEnd();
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
    if (n >= 8) { smoothTube(toWorld({0, -h / 2, 0}), toWorld({0, h / 2, 0}), toWorldDir({1, 0, 0}), toWorldDir({0, 0, 1}), r0, r1, n, c); return; }
    std::vector<V3> a, b;
    for (int i = 0; i < n; i++) {
        float t = 6.2831853f * i / n, s = std::sin(t), co = std::cos(t);
        a.push_back(toWorld({s * r0, -h / 2, co * r0})); b.push_back(toWorld({s * r1, h / 2, co * r1}));
    }
    extrude(a, b, c);
}
void ellipsoid(float rx, float ry, float rz, int rings, int segs, Col c) {
    // smooth: the normal of an ellipsoid at a point is its position divided by each radius squared
    std::vector<V3> P, N;
    for (int i = 0; i <= rings; i++) {
        float p = 3.14159265f * i / rings, sy = std::cos(p), r = std::sin(p);
        for (int j = 0; j < segs; j++) {
            float t = 6.2831853f * j / segs;
            V3 l = {std::sin(t) * r * rx, sy * ry, std::cos(t) * r * rz};
            P.push_back(toWorld(l));
            N.push_back(norm3(toWorldDir({l.x / (rx * rx + 1e-9f), l.y / (ry * ry + 1e-9f), l.z / (rz * rz + 1e-9f)})));
        }
    }
    rlCheckRenderBatchLimit(rings * segs * 6 + 6);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < rings; i++) for (int j = 0; j < segs; j++) {
        int a = i * segs + j, b = i * segs + (j + 1) % segs, c2 = (i + 1) * segs + j, d = (i + 1) * segs + (j + 1) % segs;
        triN(P[a], N[a], P[c2], N[c2], P[b], N[b], c); triN(P[b], N[b], P[c2], N[c2], P[d], N[d], c);
    }
    rlEnd();
}
static void basis(V3 a, V3 b, V3& ex, V3& ey, V3& ez) {
    ez = norm3(b - a);
    V3 up = std::fabs(ez.y) > 0.95f ? V3{1, 0, 0} : V3{0, 1, 0};
    ex = norm3(cross(up, ez)); ey = cross(ez, ex);
}
void along(V3 a, V3 b, V3 side) {
    V3 ez = norm3(b - a);
    V3 ex = side - ez * dot(side, ez);
    if (len3(ex) < 1e-3f) { V3 ey; basis(a, b, ex, ey, ez); }
    ex = norm3(ex);
    frameAt((a + b) * 0.5f, ex, cross(ez, ex), ez);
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
    if (n >= 8) { smoothTube(a, b, ex, ey, r0, r1, n, c); return; }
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
    // a flat panel: lit from the side u x v points to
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
    V3 ctr{0, 0, 0}; for (auto& p : w) ctr = ctr + p; ctr = ctr * (1.0f / n);
    // seen from the side ax x ay points to
    V3 dirOut = cross(toWorldDir(ax), toWorldDir(ay));
    rlCheckRenderBatchLimit(3 * n);
    rlBegin(RL_TRIANGLES);
    for (int i = 1; i + 1 < n; i++) tri(w[0], w[i], w[i + 1], ctr - dirOut, c);
    rlEnd();
}
void ground(float cx, float cz, float half, float cell, Col a, Col b, float seed) {
    int n = (int)(half * 2 / cell);
    float x0 = cx - half;
    V3 up{0, 1, 0};
    for (int i = 0; i < n; i++) {
        rlCheckRenderBatchLimit(6 * n);
        rlBegin(RL_TRIANGLES);
        for (int j = 0; j < n; j++) {
            float x = x0 + i * cell, z = cz - half + j * cell;
            float h = std::sin((i * 12.9898f + j * 78.233f + seed) * 43758.5453f); h = h - std::floor(h);
            Col c = mixc(a, b, h);
            vert({x, 0, z}, up, c); vert({x, 0, z + cell}, up, c); vert({x + cell, 0, z + cell}, up, c);
            vert({x, 0, z}, up, c); vert({x + cell, 0, z + cell}, up, c); vert({x + cell, 0, z}, up, c);
        }
        rlEnd();
    }
}
void trisN(const std::vector<V3>& P, const std::vector<V3>& N, Col c) {
    for (size_t i = 0; i + 2 < P.size(); i += 3) {
        if (i % 3000 == 0) { if (i) rlEnd(); rlCheckRenderBatchLimit(3000); rlBegin(RL_TRIANGLES); }
        triN(P[i], N[i], P[i + 1], N[i + 1], P[i + 2], N[i + 2], c);
    }
    if (!P.empty()) rlEnd();
}
void flat(float cx, float cz, float half, float cell, float y, Col c) {
    int n = std::max(1, (int)(half * 2 / cell));
    float x0 = cx - half, z0 = cz - half;
    V3 up{0, 1, 0};
    for (int i = 0; i < n; i++) {
        rlCheckRenderBatchLimit(6 * n);
        rlBegin(RL_TRIANGLES);
        for (int j = 0; j < n; j++) {
            float x = x0 + i * cell, z = z0 + j * cell;
            vert({x, y, z}, up, c); vert({x, y, z + cell}, up, c); vert({x + cell, y, z + cell}, up, c);
            vert({x, y, z}, up, c); vert({x + cell, y, z + cell}, up, c); vert({x + cell, y, z}, up, c);
        }
        rlEnd();
    }
}
}
