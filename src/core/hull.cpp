#include "hull.hpp"
#include <algorithm>
#include <cmath>
#include <json.hpp>
using nlohmann::json;

float& HullShape::thick(int plate) {
    if (plate == backPlate()) return back;
    if (plate == frontPlate()) return front;
    return side[std::clamp(plate, 0, (int)side.size() - 1)];
}
float HullShape::thick(int plate) const { return const_cast<HullShape*>(this)->thick(plate); }

std::vector<int> HullShape::plateCorners(int plate) const {
    std::vector<int> v;
    int R = rings();
    if (plate == backPlate()) { for (int j = P - 1; j >= 0; j--) v.push_back(j); return v; }
    if (plate == frontPlate()) { for (int j = 0; j < P; j++) v.push_back((R - 1) * P + j); return v; }
    int r = plate / P, j = plate % P, j1 = (j + 1) % P;
    return {r * P + j, r * P + j1, (r + 1) * P + j1, (r + 1) * P + j};
}

// ---------------------------------------------------------------- the starting shapes
namespace {
struct Ring { float z; std::vector<std::pair<float, float>> xy; };
// four corners: left top, right top, right bottom, left bottom (x is the walker's left)
Ring rect(float z, float hw, float yTop, float yBot) { return {z, {{hw, yTop}, {-hw, yTop}, {-hw, yBot}, {hw, yBot}}}; }
// eight corners: a box with its edges cut by c
Ring octa(float z, float hw, float hh, float c) {
    return {z, {{hw - c, hh}, {-hw + c, hh}, {-hw, hh - c}, {-hw, -hh + c}, {-hw + c, -hh}, {hw - c, -hh}, {hw, -hh + c}, {hw, hh - c}}};
}
HullShape fromRings(const std::vector<Ring>& rs, float mm) {
    HullShape s; s.P = (int)rs[0].xy.size();
    for (auto& r : rs) for (auto& p : r.xy) s.pts.push_back({p.first, p.second, r.z});
    s.side.assign((rs.size() - 1) * s.P, mm); s.back = s.front = mm;
    return s;
}
}

const char* hullStartName(int style) {
    static const char* N[HULL_STARTS] = {"Angular", "Rounded", "Slab", "Wedge", "Box"};
    return N[std::clamp(style, 0, HULL_STARTS - 1)];
}

HullShape makeHull(int style, float w, float h, float l, float mm) {
    float hw = w * 0.5f, hh = h * 0.5f, L = l;
    switch (style) {
        case 0: return fromRings({rect(-L * 0.5f, hw, hh, -hh), rect(L * 0.22f, hw, hh, -hh), rect(L * 0.5f, hw, -hh * 0.10f, -hh)}, mm);
        case 1: { float c = std::min(hw, hh) * 0.55f;
            return fromRings({octa(-L * 0.5f, hw * 0.72f, hh * 0.72f, c * 0.72f), octa(-L * 0.3f, hw, hh, c), octa(L * 0.3f, hw, hh, c),
                              octa(L * 0.5f, hw * 0.72f, hh * 0.72f, c * 0.72f)}, mm); }
        case 2: return fromRings({rect(-L * 0.5f, hw, hh * 0.76f, -hh * 0.76f), rect(-L * 0.40f, hw, hh, -hh), rect(L * 0.28f, hw, hh, -hh),
                                  rect(L * 0.40f, hw, hh * 0.54f, -hh), rect(L * 0.5f, hw, hh * 0.24f, -hh * 0.60f)}, mm);
        case 3: return fromRings({rect(-L * 0.5f, hw, hh, -hh), rect(L * 0.1f, hw, hh, -hh), rect(L * 0.55f, hw * 0.12f, hh, -hh)}, mm);
        default: return fromRings({rect(-L * 0.5f, hw, hh, -hh), rect(L * 0.5f, hw, hh, -hh)}, mm);
    }
}

// ---------------------------------------------------------------- measurements
static V3 newell(const HullShape& s, const std::vector<int>& c) {   // area-weighted normal of a (maybe bent) polygon
    V3 n;
    for (size_t i = 0; i < c.size(); i++) {
        const V3& a = s.pts[c[i]]; const V3& b = s.pts[c[(i + 1) % c.size()]];
        n.x += (a.y - b.y) * (a.z + b.z); n.y += (a.z - b.z) * (a.x + b.x); n.z += (a.x - b.x) * (a.y + b.y);
    }
    return n * 0.5f;
}
// +1 if the corner order runs the way that makes normals point out, -1 if the other way
static float windingSign(const HullShape& s) {
    float v = 0;
    for (int p = 0; p < s.plates(); p++) {
        auto c = s.plateCorners(p);
        V3 n = newell(s, c), m;
        for (int k : c) m = m + s.pts[k];
        m = m * (1.0f / c.size());
        v += dot3(m, n);
    }
    return v >= 0 ? 1.0f : -1.0f;
}
V3 plateCentre(const HullShape& s, int plate) {
    auto c = s.plateCorners(plate); V3 m;
    for (int k : c) m = m + s.pts[k];
    return m * (1.0f / std::max<size_t>(1, c.size()));
}
V3 plateNormal(const HullShape& s, int plate) { return norm3(newell(s, s.plateCorners(plate)) * windingSign(s)); }
float plateArea(const HullShape& s, int plate) { return len3(newell(s, s.plateCorners(plate))); }
float hullArea(const HullShape& s) { float a = 0; for (int p = 0; p < s.plates(); p++) a += plateArea(s, p); return a; }
float plateVolume(const HullShape& s) { float v = 0; for (int p = 0; p < s.plates(); p++) v += plateArea(s, p) * s.thick(p); return v; }

std::vector<HullTri> hullTriangles(const HullShape& s) {
    std::vector<HullTri> out;
    if (s.empty()) return out;
    bool flip = windingSign(s) < 0;
    auto add = [&](V3 a, V3 b, V3 c, int p) { if (flip) std::swap(b, c); out.push_back({a, b, c, p}); };
    for (int p = 0; p < s.plates(); p++) {
        auto c = s.plateCorners(p);
        if (c.size() == 4) { add(s.pts[c[0]], s.pts[c[1]], s.pts[c[2]], p); add(s.pts[c[0]], s.pts[c[2]], s.pts[c[3]], p); continue; }
        V3 m = plateCentre(s, p);
        for (size_t i = 0; i < c.size(); i++) add(m, s.pts[c[i]], s.pts[c[(i + 1) % c.size()]], p);
    }
    return out;
}
float hullVolume(const HullShape& s) {
    float v = 0;
    for (auto& t : hullTriangles(s)) v += dot3(t.a, cross3(t.b, t.c)) / 6.0f;
    return std::fabs(v);
}
void hullBounds(const HullShape& s, V3& lo, V3& hi) {
    lo = {1e9f, 1e9f, 1e9f}; hi = {-1e9f, -1e9f, -1e9f};
    for (auto& p : s.pts) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    if (s.pts.empty()) lo = hi = V3{};
}
int hullRaycast(const HullShape& s, V3 o, V3 d, float& tBest) {
    int best = -1; tBest = 1e9f;
    for (auto& t : hullTriangles(s)) {   // Moller-Trumbore, either side
        V3 e1 = t.b - t.a, e2 = t.c - t.a, pv = cross3(d, e2);
        float det = dot3(e1, pv);
        if (std::fabs(det) < 1e-9f) continue;
        float inv = 1.0f / det;
        V3 tv = o - t.a;
        float u = dot3(tv, pv) * inv; if (u < 0 || u > 1) continue;
        V3 qv = cross3(tv, e1);
        float v = dot3(d, qv) * inv; if (v < 0 || u + v > 1) continue;
        float tt = dot3(e2, qv) * inv;
        if (tt > 1e-4f && tt < tBest) { tBest = tt; best = t.plate; }
    }
    return best;
}

// ---------------------------------------------------------------- mirroring
int mirrorCorner(const HullShape& s, int k) {
    if (k < 0 || k >= (int)s.pts.size()) return -1;
    int r = k / s.P; const V3& p = s.pts[k];
    if (std::fabs(p.x) < 1e-3f) return k;
    for (int j = 0; j < s.P; j++) {
        const V3& q = s.pts[r * s.P + j];
        if (std::fabs(q.x + p.x) < 2e-3f && std::fabs(q.y - p.y) < 2e-3f && std::fabs(q.z - p.z) < 2e-3f) return r * s.P + j;
    }
    return -1;
}
int mirrorPlate(const HullShape& s, int plate) {
    if (plate == s.backPlate() || plate == s.frontPlate()) return plate;
    int r = plate / s.P, j = plate % s.P;
    int a = mirrorCorner(s, r * s.P + j), b = mirrorCorner(s, r * s.P + (j + 1) % s.P);
    if (a < 0 || b < 0) return -1;
    a %= s.P; b %= s.P;
    if ((b + 1) % s.P == a) return r * s.P + b;
    return -1;
}

// ---------------------------------------------------------------- editing
void extrudeEnd(HullShape& s, bool front, float dist) {
    int R = s.rings(), P = s.P;
    int plate = front ? s.frontPlate() : s.backPlate();
    V3 n = plateNormal(s, plate) * dist;
    std::vector<V3> ring(s.pts.begin() + (front ? (R - 1) * P : 0), s.pts.begin() + (front ? R * P : P));
    for (auto& p : ring) p = p + n;
    std::vector<float> row(s.side.begin() + (front ? (R - 2) * P : 0), s.side.begin() + (front ? (R - 1) * P : P));
    if (front) { s.pts.insert(s.pts.end(), ring.begin(), ring.end()); s.side.insert(s.side.end(), row.begin(), row.end()); }
    else { s.pts.insert(s.pts.begin(), ring.begin(), ring.end()); s.side.insert(s.side.begin(), row.begin(), row.end()); }
}
void cutRing(HullShape& s, int r, float at) {
    int R = s.rings(), P = s.P;
    if (r < 0 || r >= R - 1) return;
    std::vector<V3> ring(P);
    for (int j = 0; j < P; j++) ring[j] = s.at(r, j) + (s.at(r + 1, j) - s.at(r, j)) * at;
    std::vector<float> row(s.side.begin() + r * P, s.side.begin() + (r + 1) * P);
    s.pts.insert(s.pts.begin() + (r + 1) * P, ring.begin(), ring.end());
    s.side.insert(s.side.begin() + (r + 1) * P, row.begin(), row.end());
}
static void cutOne(HullShape& s, int j) {   // a corner between j and j+1 in every ring
    int R = s.rings(), P = s.P;
    std::vector<V3> pts; std::vector<float> side;
    for (int r = 0; r < R; r++) for (int k = 0; k < P; k++) {
        pts.push_back(s.at(r, k));
        if (k == j) pts.push_back((s.at(r, j) + s.at(r, j + 1)) * 0.5f);
    }
    for (int r = 0; r < R - 1; r++) for (int k = 0; k < P; k++) {
        side.push_back(s.side[r * P + k]);
        if (k == j) side.push_back(s.side[r * P + k]);
    }
    s.pts = pts; s.side = side; s.P = P + 1;
}
void cutEdge(HullShape& s, int j, bool mirror) {
    j = ((j % s.P) + s.P) % s.P;
    int other = -1;
    if (mirror) {
        int a = mirrorCorner(s, j), b = mirrorCorner(s, (j + 1) % s.P);
        if (a >= 0 && b >= 0 && (b + 1) % s.P == a && b != j) other = b;
    }
    if (other > j) { cutOne(s, other); cutOne(s, j); }
    else { cutOne(s, j); if (other >= 0) cutOne(s, other); }
}
bool removeRing(HullShape& s, int r) {
    int R = s.rings(), P = s.P;
    if (R < 3 || r < 0 || r >= R) return false;
    s.pts.erase(s.pts.begin() + r * P, s.pts.begin() + (r + 1) * P);
    int row = std::min(r, R - 2);
    s.side.erase(s.side.begin() + row * P, s.side.begin() + (row + 1) * P);
    return true;
}
static void removeOne(HullShape& s, int j) {
    int R = s.rings(), P = s.P;
    std::vector<V3> pts; std::vector<float> side;
    for (int r = 0; r < R; r++) for (int k = 0; k < P; k++) if (k != j) pts.push_back(s.at(r, k));
    for (int r = 0; r < R - 1; r++) for (int k = 0; k < P; k++) if (k != j) side.push_back(s.side[r * P + k]);
    s.pts = pts; s.side = side; s.P = P - 1;
}
bool removeCorner(HullShape& s, int j, bool mirror) {
    j = ((j % s.P) + s.P) % s.P;
    int other = mirror ? mirrorCorner(s, j) : -1;
    if (other == j) other = -1;
    int need = other >= 0 ? 5 : 4;
    if (s.P < need) return false;
    if (other > j) { removeOne(s, other); removeOne(s, j); }
    else { removeOne(s, j); if (other >= 0) removeOne(s, other); }
    return true;
}
void scaleHull(HullShape& s, float sx, float sy, float sz) { for (auto& p : s.pts) p = {p.x * sx, p.y * sy, p.z * sz}; }
void setAllPlates(HullShape& s, float mm) { for (auto& t : s.side) t = mm; s.back = s.front = mm; }

// ---------------------------------------------------------------- saving
std::string hullToJson(const HullShape& s) {
    json j; j["P"] = s.P;
    json p = json::array(); for (auto& v : s.pts) { p.push_back(std::round(v.x * 1000) / 1000); p.push_back(std::round(v.y * 1000) / 1000); p.push_back(std::round(v.z * 1000) / 1000); }
    j["pts"] = p; j["side"] = s.side; j["back"] = s.back; j["front"] = s.front;
    return j.dump();
}
bool hullFromJson(const std::string& text, HullShape& out) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return false;
    HullShape s;
    try {
        s.P = j.at("P").get<int>();
        auto p = j.at("pts").get<std::vector<float>>();
        for (size_t i = 0; i + 2 < p.size(); i += 3) s.pts.push_back({p[i], p[i + 1], p[i + 2]});
        s.side = j.at("side").get<std::vector<float>>();
        s.back = j.value("back", 45.0f); s.front = j.value("front", 45.0f);
    } catch (...) { return false; }
    if (s.P < 3 || s.pts.size() % s.P || s.rings() < 2 || (int)s.side.size() != (s.rings() - 1) * s.P) return false;
    out = s;
    return true;
}
