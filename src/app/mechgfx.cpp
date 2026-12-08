#include <string>
#include "mechgfx.hpp"
#include <cmath>
#include <algorithm>
#include <functional>

using namespace g3;
static const float PI = 3.14159265f;
// materials: painted plate, bare polished steel, dark worn metal
#define PAINT() setMaterial(0.15f, 0.5f)
#define METAL() setMaterial(0.9f, 0.3f)
#define DARKM() setMaterial(0.55f, 0.55f)
// a box with its edges cut, the bevel scaled to its smallest side
static void bbox(float w, float h, float l, Col c) { bevelBox(w, h, l, std::min(0.25f, std::min({w, h, l}) * 0.16f), c); }

// ---------------------------------------------------------------- leg layout
struct LegSlot { float side, zf; };   // side -1/0/+1, zf -1 (rear) .. +1 (front)
static std::vector<LegSlot> legLayout(int n) {
    std::vector<LegSlot> r;
    if (n == 3) return { {-1, 0.55f}, {1, 0.55f}, {0, -0.8f} };
    int pairs = n / 2;
    for (int i = 0; i < pairs; i++) {
        float zf = pairs == 1 ? 0.0f : 1.0f - 2.0f * i / (pairs - 1);
        r.push_back({-1, zf}); r.push_back({1, zf});
    }
    return r;
}

static V3 legFrame(const MechPose& p, float lx, float lz) {   // leg-frame (x right, z forward) to world ground point
    float s = std::sin(p.legYaw), c = std::cos(p.legYaw);
    return { p.x + lx * c + lz * s, 0, p.z - lx * s + lz * c };
}
static void hipRest(const Chassis& c, const MechPose& p, const LegSlot& L, V3& hip, V3& rest) {
    float hipY = c.hullY - c.hullH * 0.38f;
    float hx = L.side * c.hullW * 0.36f, hz = L.zf * c.hullL * 0.40f;
    hip = legFrame(p, hx, hz); hip.y = hipY;
    float spread = L.side == 0 ? 0 : L.side * (c.hullW * 0.5f + c.legLen * 0.30f);
    float rz = L.zf * c.hullL * 0.50f;
    rest = legFrame(p, spread, rz);
}

void updateGait(MechVis& v, const MechDesign& d, const MechPose& p, float dt) {
    const Chassis& c = chassisOf(d);
    auto lay = legLayout(c.legs);
    if (!v.init || v.feet.size() != lay.size()) {
        v.feet.assign(lay.size(), Foot());
        for (size_t i = 0; i < lay.size(); i++) { V3 h, r; hipRest(c, p, lay[i], h, r); v.feet[i].planted = r; }
        v.init = true;
    }
    if (p.wreck) return;
    float sp = std::hypot(p.vx, p.vz);
    float stride = std::max(c.stride, sp * 0.40f);
    float stepTime = std::clamp(stride * 0.9f / std::max(sp, 1.5f), 0.16f, 0.55f);
    V3 dirv = sp > 0.3f ? V3{p.vx / sp, 0, p.vz / sp} : V3{0, 0, 0};
    int maxStep = std::max(1, (c.legs + 2) / 3);
    int stepping = 0;
    for (auto& f : v.feet) if (f.stepping) stepping++;
    // advance steps in flight
    for (size_t i = 0; i < v.feet.size(); i++) {
        Foot& f = v.feet[i];
        V3 h, r; hipRest(c, p, lay[i], h, r);
        if (f.stepping) {
            f.to = r + dirv * (stride * 0.45f);
            f.t += dt / stepTime;
            if (f.t >= 1) { f.t = 1; f.stepping = false; f.planted = f.to; }
        }
    }
    // pick feet that have fallen behind, most stretched first
    for (int guard = 0; guard < (int)v.feet.size(); guard++) {
        int best = -1; float bs = 0;
        for (size_t i = 0; i < v.feet.size(); i++) {
            Foot& f = v.feet[i]; if (f.stepping) continue;
            V3 h, r; hipRest(c, p, lay[i], h, r);
            float s = std::hypot(f.planted.x - r.x, f.planted.z - r.z);
            if (s > bs) { bs = s; best = (int)i; }
        }
        if (best < 0) break;
        bool forced = bs > stride * 1.5f;
        if (bs > stride * 0.55f && (stepping < maxStep || forced)) {
            Foot& f = v.feet[best]; V3 h, r; hipRest(c, p, lay[best], h, r);
            f.from = f.planted; f.to = r + dirv * (stride * 0.45f); f.t = 0; f.stepping = true; stepping++;
        } else break;
    }
}

// ---------------------------------------------------------------- weapons
static const Col DARK = {0.10f, 0.10f, 0.12f};
static void barrelRing(float r, float len, Col c, int n = 8) {
    push(); METAL(); rotX(PI / 2); frustum(r, r, len, n < 8 ? 10 : n, c); pop();
}
void drawWeaponModel(const WeaponDef& w, Col pri, Col sec, Col dark, float glow) {
    float s = w.size == 0 ? 0.7f : w.size == 1 ? 1.0f : 1.5f;
    Col glowC = {w.color[0], w.color[1], w.color[2]};
    switch (w.kind) {
        case FireKind::Bullet: {
            bool shot = w.count > 2 && w.spread > 3;
            bbox(0.7f * s, 0.7f * s, 1.3f * s, sec);
            if (std::string(w.id).rfind("rotary", 0) == 0) {   // a rotary cannon: a ring of barrels
                push(); translate(0, 0, 1.0f * s); barrelRing(0.3f * s, 0.4f * s, dark, 10); pop();
                for (int k = 0; k < 6; k++) { float a = k * PI / 3; push(); translate(std::cos(a) * 0.17f * s, std::sin(a) * 0.17f * s, 2.0f * s); barrelRing(0.06f * s, 2.4f * s, dark, 5); pop(); }
                push(); translate(0, 0, 3.0f * s); barrelRing(0.28f * s, 0.15f * s, sec, 10); pop();
            } else if (w.size == 0) {   // twin MG barrels
                for (int k = -1; k <= 1; k += 2) { push(); translate(0.18f * k * s, 0, 1.2f * s); barrelRing(0.08f * s, 1.6f * s, dark, 6); pop(); }
            } else if (shot) {   // wide scattergun muzzle
                push(); translate(0, 0, 1.3f * s); bbox(0.9f * s, 0.55f * s, 1.5f * s, dark); translate(0, 0, 0.9f * s); bbox(1.1f * s, 0.7f * s, 0.3f * s, pri); pop();
            } else {
                push(); translate(0, 0, 1.7f * s); barrelRing(0.17f * s, 2.8f * s, dark, 8); translate(0, 0, 1.45f * s); bbox(0.5f * s, 0.5f * s, 0.35f * s, sec); pop();
            }
            break; }
        case FireKind::Beam: {
            bbox(0.8f * s, 0.8f * s, 1.5f * s, sec);
            push(); translate(0, 0, 1.2f * s); rotX(PI / 2); frustum(0.28f * s, 0.14f * s, 1.4f * s, 6, dark); pop();
            setEmissive(true); push(); translate(0, 0, 1.95f * s); ellipsoid(0.15f * s, 0.15f * s, 0.12f * s, 3, 6, mixc(glowC, {1, 1, 1}, 0.3f + glow * 0.4f)); pop(); setEmissive(false);
            if (w.size == 2) for (int k = -1; k <= 1; k += 2) { push(); translate(0.55f * k, 0, 0.7f); bbox(0.25f, 0.4f, 1.8f, pri); pop(); }
            break; }
        case FireKind::Rail: {
            bbox(1.0f * s, 0.9f * s, 2.0f * s, sec);
            for (int k = -1; k <= 1; k += 2) { push(); translate(0.32f * s * k, 0, 2.0f * s); bbox(0.22f * s, 0.28f * s, 3.6f * s, dark); pop(); }
            setEmissive(true);
            for (int i = 0; i < 4; i++) { push(); translate(0, 0, (1.0f + i * 0.8f) * s); bbox(0.9f * s, 0.12f * s, 0.14f * s, mixc(glowC, {1, 1, 1}, 0.2f + glow * 0.5f)); pop(); }
            setEmissive(false);
            break; }
        case FireKind::Rocket: case FireKind::Missile: {
            float ang = w.kind == FireKind::Missile ? -0.25f : -0.08f;
            push(); rotX(ang);
            float bw = (w.size == 0 ? 1.1f : w.size == 1 ? 1.5f : 2.4f), bh = (w.size == 0 ? 0.8f : w.size == 1 ? 1.1f : 1.5f);
            bbox(bw, bh, 1.8f * s, sec);
            int cols = w.size == 0 ? 3 : w.size == 1 ? 4 : 6, rows = w.size == 2 ? 3 : 2;
            for (int i = 0; i < cols; i++) for (int j = 0; j < rows; j++) {
                push(); translate((i - (cols - 1) / 2.0f) * bw / cols, (j - (rows - 1) / 2.0f) * bh / rows, 0.92f * s);
                bbox(bw / cols * 0.8f, bh / rows * 0.8f, 0.08f, dark); pop();
            }
            push(); translate(0, bh * 0.5f + 0.06f, 0); bbox(bw * 0.9f, 0.1f, 1.6f * s, pri); pop();
            pop();
            break; }
        case FireKind::Grenade: {   // a stubby launcher with a drum magazine
            bbox(0.8f * s, 0.7f * s, 1.2f * s, sec);
            push(); translate(0, -0.45f * s, -0.1f * s); rotZ(PI / 2); barrelRing(0.4f * s, 0.6f * s, dark, 10); pop();
            push(); translate(0, 0.05f * s, 1.2f * s); barrelRing(0.22f * s, 1.4f * s, dark, 8); pop();
            break; }
        case FireKind::Melee: {     // a hydraulic ram: piston and a wedged striking head
            bbox(0.9f * s, 0.9f * s, 1.2f * s, sec);
            push(); translate(0, 0, 1.4f * s); barrelRing(0.2f * s, 1.8f * s, {0.6f, 0.6f, 0.62f}, 8); pop();
            push(); translate(0, 0, 2.5f * s); bbox(1.3f * s, 1.1f * s, 0.6f * s, dark);
            translate(0, 0, 0.5f * s); prismY({-0.65f * s, -0.3f * s, 0.65f * s, -0.3f * s, 0, 0.45f * s}, 1.0f * s, pri); pop();
            break; }
        case FireKind::Plasma: {    // a bulbous containment chamber with glowing coils
            bbox(0.9f * s, 0.9f * s, 1.3f * s, sec);
            push(); translate(0, 0, 1.2f * s); ellipsoid(0.55f * s, 0.55f * s, 0.75f * s, 5, 10, dark); pop();
            setEmissive(true);
            for (int i = 0; i < 3; i++) { push(); translate(0, 0, (0.8f + i * 0.35f) * s); barrelRing(0.58f * s, 0.08f * s, mixc(glowC, {1, 1, 1}, 0.2f + glow * 0.5f), 10); pop(); }
            push(); translate(0, 0, 2.05f * s); ellipsoid(0.2f * s, 0.2f * s, 0.15f * s, 3, 6, mixc(glowC, {1, 1, 1}, 0.4f + glow * 0.4f)); pop();
            setEmissive(false);
            push(); translate(0, 0, 2.2f * s); barrelRing(0.3f * s, 0.6f * s, dark, 8); pop();
            break; }
        case FireKind::Flak: {      // a twin-gun anti-aircraft mount with a radar dish, barrels raised
            bbox(1.1f * s, 0.6f * s, 1.2f * s, sec);
            push(); translate(0, 0.5f * s, 0); rotX(-0.5f);
            for (int k = -1; k <= 1; k += 2) { push(); translate(0.3f * k * s, 0, 1.4f * s); barrelRing(0.09f * s, 2.8f * s, dark, 6); pop(); }
            bbox(0.8f * s, 0.5f * s, 0.9f * s, pri);
            pop();
            push(); translate(0, 0.75f * s, -0.5f * s); rotX(-0.3f); frustum(0.5f * s, 0.15f * s, 0.12f * s, 8, {0.75f, 0.75f, 0.75f}); pop();
            break; }
        case FireKind::Sam: {       // two canisters pointed skyward
            push(); rotX(-0.6f);
            for (int k = -1; k <= 1; k += 2) { push(); translate(0.3f * k * s, 0, 0.6f * s); barrelRing(0.24f * s, 2.0f * s, sec, 8); translate(0, 0, 1.0f * s); barrelRing(0.18f * s, 0.06f * s, dark, 8); pop(); }
            push(); translate(0, -0.3f * s, 0.2f * s); bbox(1.1f * s, 0.25f * s, 1.4f * s, pri); pop();
            pop();
            break; }
        case FireKind::Artillery: {
            push(); bbox(1.6f * s, 1.0f * s, 2.0f * s, sec);
            translate(0, 0.4f * s, 0); rotX(-0.62f);
            push(); translate(0, 0, 2.6f * s); barrelRing(0.42f * s, 5.2f * s, dark, 10); translate(0, 0, 2.5f * s); barrelRing(0.55f * s, 0.5f * s, sec, 10); pop();
            pop();
            break; }
    }
}

// ---------------------------------------------------------------- emblems and digits
using Tri2 = std::array<float, 6>;
static std::vector<Tri2> emblemTris(int e) {
    std::vector<Tri2> t;
    auto P = [](float a) { return std::pair<float, float>{std::cos(a), std::sin(a)}; };
    if (e == 1) {   // star
        for (int i = 0; i < 10; i++) {
            float a0 = PI / 2 + i * PI / 5, a1 = a0 + PI / 5;
            float r0 = i % 2 ? 0.42f : 1.0f, r1 = i % 2 ? 1.0f : 0.42f;
            t.push_back({0, 0, std::cos(a0) * r0, std::sin(a0) * r0, std::cos(a1) * r1, std::sin(a1) * r1});
        }
    } else if (e == 2) {   // crescent
        int N = 12; float a0 = 0.8f, a1 = 2 * PI - 0.8f;
        for (int i = 0; i < N; i++) {
            float u0 = a0 + (a1 - a0) * i / N, u1 = a0 + (a1 - a0) * (i + 1) / N;
            auto o0 = P(u0), o1 = P(u1);
            float i0x = std::cos(u0) * 0.70f + 0.38f, i0y = std::sin(u0) * 0.70f, i1x = std::cos(u1) * 0.70f + 0.38f, i1y = std::sin(u1) * 0.70f;
            t.push_back({o0.first, o0.second, o1.first, o1.second, i0x, i0y});
            t.push_back({o1.first, o1.second, i1x, i1y, i0x, i0y});
        }
    } else if (e == 3) {   // hexagon
        for (int i = 0; i < 6; i++) { auto a = P(i * PI / 3), b = P((i + 1) * PI / 3); t.push_back({0, 0, a.first, a.second, b.first, b.second}); }
    } else if (e == 4) {   // chevrons
        for (int k = 0; k < 2; k++) {
            float dy = -0.62f * k + 0.3f;
            float T[3][2] = {{-1, 0.55f}, {0, 0.95f}, {1, 0.55f}}, B[3][2] = {{-1, 0.15f}, {0, 0.55f}, {1, 0.15f}};
            for (int i = 0; i < 2; i++) {
                t.push_back({T[i][0], T[i][1] + dy, T[i + 1][0], T[i + 1][1] + dy, B[i][0], B[i][1] + dy});
                t.push_back({T[i + 1][0], T[i + 1][1] + dy, B[i + 1][0], B[i + 1][1] + dy, B[i][0], B[i][1] + dy});
            }
        }
    } else if (e == 5) {   // ring and dot
        for (int i = 0; i < 14; i++) {
            auto a = P(i * 2 * PI / 14), b = P((i + 1) * 2 * PI / 14);
            t.push_back({a.first, a.second, b.first, b.second, a.first * 0.62f, a.second * 0.62f});
            t.push_back({b.first, b.second, b.first * 0.62f, b.second * 0.62f, a.first * 0.62f, a.second * 0.62f});
            t.push_back({0, 0, a.first * 0.3f, a.second * 0.3f, b.first * 0.3f, b.second * 0.3f});
        }
    }
    return t;
}
static const unsigned short FONT[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};  // 3x5 glyphs

// ---------------------------------------------------------------- the mech
void drawMech(const MechDesign& d, const MechVis& v, const MechPose& p) {
    const Chassis& c = chassisOf(d);
    float wreck = p.wreck ? 0.22f : 1.0f;
    float fl = p.flash > 0 ? std::min(1.0f, p.flash * 6.0f) * 0.7f : 0.0f;
    auto K = [&](Col col) { col = mulc(col, wreck); return mixc(col, {1, 1, 1}, fl); };
    Col pri = K(colOf(d.primary)), sec = K(colOf(d.secondary)), acc = K(colOf(d.accent));
    Col dark = K(DARK), steel = K({0.32f, 0.33f, 0.36f});
    float hw = c.hullW, hh = c.hullH, hl = c.hullL;
    float hullY = c.hullY;

    // bob with the walk
    float bob = 0;
    if (p.still) {}
    else if (!p.wreck) {
        float st = std::max(c.stride, 1.0f);
        bob = std::fabs(std::sin(p.walkDist * PI / st)) * std::min(1.0f, std::hypot(p.vx, p.vz) / 3.0f) * hh * 0.06f;
        bob += std::sin(p.time * 1.6f) * 0.015f * hh;
    } else hullY = hh * 0.5f + 0.5f;

    // ---------- legs
    auto lay = legLayout(c.legs);
    float t = c.legLen * 0.065f;
    float reach = c.legLen * 1.12f, l1 = reach * 0.52f, l2 = reach * 0.54f;
    if (d.legStyle == 1) { l1 = reach * 0.5f; l2 = reach * 0.52f; }
    if (!p.wreck) for (size_t i = 0; i < lay.size() && i < v.feet.size(); i++) {
        V3 hip, rest; hipRest(c, p, lay[i], hip, rest);
        hip.y += -bob;
        V3 foot = v.feet[i].planted;
        if (v.feet[i].stepping) {
            float u = v.feet[i].t, e = u * u * (3 - 2 * u);
            foot = v.feet[i].from + (v.feet[i].to - v.feet[i].from) * e;
            foot.y = std::sin(u * PI) * std::min(c.legLen * 0.22f, 1.6f + c.stride * 0.25f);
        }
        foot.y += t * 0.6f;
        V3 dv = foot - hip; float D = len3(dv);
        if (D > l1 + l2 - 0.01f) { dv = dv * ((l1 + l2 - 0.01f) / D); foot = hip + dv; D = l1 + l2 - 0.01f; }
        V3 dn = dv * (1.0f / std::max(D, 0.001f));
        float a = (l1 * l1 - l2 * l2 + D * D) / (2 * D), h = std::sqrt(std::max(0.0f, l1 * l1 - a * a));
        V3 mid = hip + dn * a;
        float sd = lay[i].side == 0 ? 1.0f : lay[i].side;
        float sy = std::sin(p.legYaw), cy = std::cos(p.legYaw);
        V3 outv = {cy * sd, 0, -sy * sd}, fwdv = {sy, 0, cy};
        V3 pole = d.legStyle == 2 ? V3{outv.x * 0.5f, 1.0f, outv.z * 0.5f} : d.legStyle == 1 ? V3{outv.x * 0.8f + fwdv.x * 0.3f, 0.35f, outv.z * 0.8f + fwdv.z * 0.3f}
                                                                                              : V3{outv.x * 0.7f + fwdv.x * 0.2f, 0.75f, outv.z * 0.7f + fwdv.z * 0.2f};
        // perpendicular to the leg axis
        float pd = pole.x * dn.x + pole.y * dn.y + pole.z * dn.z;
        pole = norm3({pole.x - dn.x * pd, pole.y - dn.y * pd, pole.z - dn.z * pd});
        V3 knee = mid + pole * h;
        bool thin = d.legStyle == 2;
        float tw = thin ? t * 0.9f : d.legStyle == 1 ? t * 2.0f : t * 1.6f, th = thin ? t * 0.9f : d.legStyle == 1 ? t * 1.7f : t * 1.4f;
        Col legC = (i % 2) ? sec : mixc(sec, steel, 0.3f);
        V3 side = pole;   // local x of the leg's frames: toward the knee's point
        V3 sideX = {outv.x, 0, outv.z};
        // hip: a ball joint in a housing
        push(); METAL(); translate(hip.x, hip.y, hip.z); ellipsoid(t * 1.5f, t * 1.5f, t * 1.5f, 5, 10, steel); pop();
        push(); along(hip - sideX * (t * 1.2f), hip + sideX * (t * 1.2f), fwdv); bevelBox(t * 2.4f, t * 2.4f, t * 1.6f, t * 0.4f, mixc(sec, dark, 0.3f)); pop();
        if (thin) {   // insect legs: smooth tubes with collars at the joints
            push(); METAL(); rod(hip, knee, t * 0.55f, t * 0.45f, 10, legC); rod(knee, foot, t * 0.42f, t * 0.22f, 10, legC);
            V3 kd = norm3(knee - hip);
            rod(knee - kd * (t * 0.6f), knee + kd * (t * 0.2f), t * 0.75f, t * 0.75f, 10, dark); pop();
        } else {
            V3 th0 = hip + (knee - hip) * 0.08f, th1 = knee - (knee - hip) * 0.06f;
            // thigh: an armoured casing with a plate on its outer face
            push(); along(th0, th1, side); bevelBox(th * 1.15f, tw * 1.1f, l1 * 0.86f, std::min(tw, th) * 0.25f, legC);
            float outS = (toWorldDir({0, 1, 0}).x * sideX.x + toWorldDir({0, 1, 0}).z * sideX.z) >= 0 ? 1.0f : -1.0f;
            translate(0, outS * tw * 0.6f, -l1 * 0.05f); bevelBox(th * 0.85f, tw * 0.18f, l1 * 0.62f, tw * 0.06f, mixc(pri, legC, 0.3f)); pop();
            // shin: an armoured upper half and a bare steel strut down to the ankle
            V3 sk = knee + (foot - knee) * 0.04f, sm = knee + (foot - knee) * 0.62f, sf = foot + (knee - foot) * 0.08f;
            Col shinC = mixc(legC, pri, 0.25f);
            push(); along(sk, sm, side); bevelBox(th * 1.0f, tw * 0.95f, len3(sm - sk), std::min(tw, th) * 0.22f, shinC); pop();
            push(); METAL(); rod(sm, sf, t * 0.42f, t * 0.36f, 10, steel); pop();
            // a hydraulic ram behind the knee: a cylinder and its polished rod
            V3 pa = hip + (knee - hip) * 0.35f - pole * (th * 0.75f), pb = knee + (foot - knee) * 0.45f - pole * (th * 0.7f);
            V3 pm = pa + (pb - pa) * 0.55f;
            push(); DARKM(); rod(pa, pm, t * 0.34f, t * 0.34f, 10, dark); pop();
            push(); METAL(); rod(pm - (pb - pa) * 0.05f, pb, t * 0.2f, t * 0.2f, 10, {0.78f, 0.78f, 0.80f}); pop();
            if (d.legStyle == 1) {   // heavy legs: a second ram on the outside
                V3 qa = hip + (knee - hip) * 0.3f + sideX * (tw * 0.75f), qb = knee + (foot - knee) * 0.4f + sideX * (tw * 0.7f);
                push(); METAL(); rod(qa, qb, t * 0.22f, t * 0.22f, 10, steel); pop();
            }
        }
        // knee: a joint drum and an armoured cap
        push(); METAL(); translate(knee.x, knee.y, knee.z); ellipsoid(t * 1.05f, t * 1.05f, t * 1.05f, 5, 10, dark); pop();
        if (!thin) { push(); along(knee - norm3(knee - hip) * (t * 0.9f), knee + norm3(foot - knee) * (t * 0.9f), side); translate(t * 0.85f, 0, 0); bevelBox(t * 0.5f, tw * 1.0f, t * 1.8f, t * 0.2f, pri); pop(); }
        // ankle and foot: a solid armoured pad with a sloped nose, like a machine's foot (toes only with the Toes detail)
        push(); METAL(); translate(foot.x, foot.y + t * 0.5f, foot.z); ellipsoid(t * 0.75f, t * 0.75f, t * 0.75f, 4, 8, dark); pop();
        push(); translate(foot.x, std::max(0.0f, foot.y - t * 0.2f), foot.z); rotY(p.legYaw);
        DARKM(); bevelBox(t * 2.8f, t * 0.8f, t * 3.4f, t * 0.25f, dark);
        push(); translate(0, t * 0.45f, -t * 0.2f); bevelBox(t * 2.0f, t * 0.4f, t * 2.4f, t * 0.12f, mixc(dark, legC, 0.4f)); pop();
        push(); translate(0, t * 0.1f, 0); prismX({t * 1.7f, -t * 0.4f, t * 2.15f, -t * 0.4f, t * 1.7f, t * 0.45f}, t * 2.6f, mixc(dark, legC, 0.25f)); pop();
        if (d.details & D_TOES)
            for (int k = -1; k <= 1; k++) { push(); translate(k * t * 0.95f, -t * 0.1f, t * 2.0f); rotY(k * 0.3f); translate(0, 0, t * 0.5f); bevelBox(t * 0.7f, t * 0.6f, t * 1.4f, t * 0.2f, steel); pop(); }
        pop();
    }

    // ---------- pelvis (turns with the legs)
    push(); translate(p.x, hullY - hh * 0.38f - bob, p.z); rotY(p.legYaw);
    bbox(hw * 0.86f, hh * 0.30f, hl * 0.80f, mixc(sec, steel, 0.35f));
    if (d.details & D_SKIRTS) {
        for (int k = -1; k <= 1; k += 2) { push(); translate(k * hw * 0.5f, -hh * 0.1f, 0); bbox(0.2f, hh * 0.5f, hl * 0.78f, sec); pop(); }
    }
    pop();

    // ---------- torso (turns with the aim)
    push();
    translate(p.x, hullY - bob, p.z); rotY(p.torsoYaw);
    if (p.wreck) rotZ(0.25f);
    float topY = hh * 0.5f;
    bool shaped = !d.hull.empty();
    if (shaped) {   // the player's own hull: its plates, welded along every edge
        const HullShape& H = d.hull;
        std::vector<V3> pos, nrm;
        for (int pl = 0; pl < H.plates(); pl++) {
            pos.clear(); nrm.clear();
            V3 n = toWorldDir(plateNormal(H, pl));
            for (auto& t : hullTriangles(H)) if (t.plate == pl) for (V3 q : {t.a, t.b, t.c}) { pos.push_back(toWorld(q)); nrm.push_back(n); }
            Col pc = p.plateView ? plateColour(H.thick(pl)) : pri;
            if (p.plateView) setMaterial(0.1f, 0.8f); else PAINT();
            trisN(pos, nrm, pc);
        }
        DARKM();
        float er = std::clamp(std::min(hw, hh) * 0.012f, 0.015f, 0.05f);
        for (int r = 0; r < H.rings(); r++) for (int j = 0; j < H.P; j++) {
            rod(toWorld(H.at(r, j)), toWorld(H.at(r, j + 1)), er, er, 4, dark);
            if (r + 1 < H.rings()) rod(toWorld(H.at(r, j)), toWorld(H.at(r + 1, j)), er, er, 4, dark);
        }
        PAINT();
        V3 lo, hi; hullBounds(H, lo, hi);
        hw = std::max(hi.x, -lo.x) * 2; hh = std::max(hi.y, -lo.y) * 2; hl = std::max(hi.z, -lo.z) * 2; topY = hi.y;
    } else switch (d.hullStyle) {
        case 0: {   // angular: sloped nose
            std::vector<float> poly = { -hl * 0.5f, -hh * 0.5f,   hl * 0.5f, -hh * 0.5f,   hl * 0.5f, -hh * 0.05f,   hl * 0.22f, hh * 0.5f,   -hl * 0.5f, hh * 0.5f };
            prismX(poly, hw, pri);
            push(); translate(0, hh * 0.5f + hh * 0.10f, -hl * 0.12f); prismX({-hl * 0.30f, -hh * 0.1f, hl * 0.30f, -hh * 0.1f, hl * 0.18f, hh * 0.1f, -hl * 0.22f, hh * 0.1f}, hw * 0.62f, mixc(pri, sec, 0.45f)); pop();
            topY = hh * 0.5f + hh * 0.2f; break; }
        case 1: {   // rounded
            ellipsoid(hw * 0.5f, hh * 0.52f, hl * 0.52f, 5, 10, pri);
            push(); translate(0, -hh * 0.2f, 0); bbox(hw * 0.7f, hh * 0.3f, hl * 0.8f, mixc(pri, sec, 0.5f)); pop();
            topY = hh * 0.52f; break; }
        case 2: {   // slab: a block with armoured cheeks
            prismX({-hl * 0.5f, -hh * 0.38f,  -hl * 0.38f, -hh * 0.5f,  hl * 0.40f, -hh * 0.5f,  hl * 0.5f, -hh * 0.30f,  hl * 0.5f, hh * 0.12f,
                    hl * 0.28f, hh * 0.5f,  -hl * 0.42f, hh * 0.5f,  -hl * 0.5f, hh * 0.38f}, hw, pri);
            // panel seams round the hull and a roof hatch
            DARKM();
            for (int k = -1; k <= 1; k += 2) { push(); translate(k * (hw * 0.5f + 0.01f), 0, -hl * 0.12f); box(0.03f, hh * 0.86f, 0.06f, dark); pop();
                push(); translate(k * (hw * 0.5f + 0.01f), -hh * 0.08f, 0); box(0.03f, 0.06f, hl * 0.9f, dark); pop(); }
            push(); translate(0, hh * 0.5f + 0.06f, -hl * 0.22f); frustum(hw * 0.17f, hw * 0.15f, 0.14f, 14, mixc(pri, dark, 0.4f));
            translate(0, 0.08f, 0); frustum(hw * 0.12f, hw * 0.1f, 0.06f, 14, dark); pop();
            PAINT();
            for (int k = -1; k <= 1; k += 2) { push(); translate(k * hw * 0.52f, 0, hl * 0.1f); bbox(0.3f, hh * 0.9f, hl * 0.7f, sec); pop(); }
            push(); translate(0, 0, hl * 0.52f); bbox(hw * 0.9f, hh * 0.8f, 0.4f, mixc(pri, sec, 0.5f)); pop();
            break; }
        default: {  // wedge: pointed prow in plan
            std::vector<float> poly = { -hw * 0.5f, -hl * 0.5f,   hw * 0.5f, -hl * 0.5f,   hw * 0.5f, hl * 0.1f,   0, hl * 0.55f,   -hw * 0.5f, hl * 0.1f };
            prismY(poly, hh, pri);
            push(); translate(0, hh * 0.5f + 0.15f, -hl * 0.1f); prismY({-hw * 0.35f, -hl * 0.3f, hw * 0.35f, -hl * 0.3f, hw * 0.25f, hl * 0.25f, -hw * 0.25f, hl * 0.25f}, 0.3f, mixc(pri, sec, 0.5f)); pop();
            topY = hh * 0.5f + 0.3f; break; }
    }
    // armour plating
    for (int k = 0; k < (shaped ? 0 : d.plating); k++) {
        push(); translate(0, topY * 0.55f + k * 0.12f, -hl * 0.15f); bbox(hw * (0.7f - 0.12f * k), 0.18f, hl * (0.55f - 0.08f * k), mixc(sec, steel, 0.2f)); pop();
        for (int s2 = -1; s2 <= 1; s2 += 2) { push(); translate(s2 * (hw * 0.5f + 0.06f * (k + 1)), -hh * 0.1f + k * hh * 0.18f, hl * 0.1f); bbox(0.16f, hh * 0.3f, hl * (0.45f - 0.07f * k), sec); pop(); }
    }
    // paint patterns
    float hx = hw * 0.5f + 0.02f;
    if (shaped) {}
    else if (d.pattern == 1) {
        for (int k = -1; k <= 1; k += 2) { push(); translate(k * (hw * 0.5f + 0.03f), -hh * 0.28f, 0); box(0.08f, hh * 0.4f, hl * 1.01f, sec); pop(); }
    } else if (d.pattern == 2) {
        for (int k = -1; k <= 1; k += 2) { push(); translate(k * hw * 0.16f, topY + 0.02f, -hl * 0.1f); box(hw * 0.1f, 0.04f, hl * 0.7f, acc); pop(); }
    } else if (d.pattern == 3) {
        unsigned hsh = 2166136261u; for (char ch : d.name) hsh = (hsh ^ (unsigned char)ch) * 16777619u;
        Rng r(hsh);
        for (int k = 0; k < 7; k++) {
            float sx = r.range(-hw * 0.4f, hw * 0.4f), sz = r.range(-hl * 0.4f, hl * 0.4f);
            push(); translate(sx, topY + 0.02f, sz); prismY({-0.6f, -0.4f, 0.5f, -0.6f, 0.7f, 0.2f, -0.2f, 0.6f}, 0.04f, mixc(sec, dark, 0.35f)); pop();
            int side = k % 2 ? 1 : -1;
            push(); translate(side * hx, r.range(-hh * 0.3f, hh * 0.25f), r.range(-hl * 0.3f, hl * 0.3f)); prismX({-0.5f, -0.3f, 0.6f, -0.35f, 0.4f, 0.4f, -0.4f, 0.35f}, 0.04f, mixc(sec, dark, 0.35f)); pop();
        }
    } else if (d.pattern == 4) {
        for (int k = -1; k <= 1; k += 2) for (int j = 0; j < 6; j++) {
            push(); translate(k * hx, -hh * 0.42f, -hl * 0.42f + j * hl * 0.16f); box(0.05f, hh * 0.12f, hl * 0.09f, (j % 2) ? acc : dark); pop();
        }
    }
    // emblem on each flank and a number on the roof / flank
    if (d.emblem > 0 && !shaped) {
        auto tris = emblemTris(d.emblem);
        float es = std::min(hh, hl) * 0.28f;
        for (int k = -1; k <= 1; k += 2) {
            push(); translate(k * hx, hh * 0.05f, hl * 0.12f);
            for (auto& tr : tris) {
                std::vector<float> pts = {tr[0] * es, tr[1] * es, tr[2] * es, tr[3] * es, tr[4] * es, tr[5] * es};
                if (k > 0) poly(pts, {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, acc); else poly(pts, {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, acc);
            }
            pop();
        }
    }
    if (!d.number.empty() && !shaped) {
        float cs = hh * 0.05f;
        int n = (int)std::min<size_t>(d.number.size(), 3);
        for (int ch = 0; ch < n; ch++) {
            int dg = d.number[ch] - '0'; if (dg < 0 || dg > 9) continue;
            for (int r = 0; r < 5; r++) for (int q = 0; q < 3; q++) if (FONT[dg] & (1 << (14 - (r * 3 + q)))) {
                push(); translate(topY * 0 + (q - 1 + (ch - (n - 1) / 2.0f) * 4.0f) * cs, topY + 0.015f, -hl * 0.18f + (2 - r) * cs);
                box(cs * 0.9f, 0.03f, cs * 0.9f, acc); pop();
            }
        }
    }
    // cockpit at the front
    float cz = hl * (d.hullStyle == 3 ? 0.18f : 0.30f);
    Col glass = {0.10f, 0.28f, 0.34f};
    if (shaped) {   // a visor set into the upper half of the front plate
        const HullShape& H = d.hull;
        int fp = H.frontPlate();
        V3 m = plateCentre(H, fp), n = plateNormal(H, fp);
        auto cs = H.plateCorners(fp);
        V3 lo{1e9f, 1e9f, 0}, hi{-1e9f, -1e9f, 0};
        for (int k : cs) { lo.y = std::min(lo.y, H.pts[k].y); hi.y = std::max(hi.y, H.pts[k].y); }
        std::vector<V3> pos, nrm;
        V3 wn = toWorldDir(n);
        for (size_t i = 0; i < cs.size(); i++) {   // the plate's outline shrunk toward a point high on it
            V3 anchor = {m.x, m.y + (hi.y - m.y) * 0.45f, m.z};
            V3 a = H.pts[cs[i]], b = H.pts[cs[(i + 1) % cs.size()]];
            a = anchor + (a - anchor) * 0.55f; b = anchor + (b - anchor) * 0.55f;
            a.y = std::max(a.y, anchor.y - (hi.y - lo.y) * 0.08f); b.y = std::max(b.y, anchor.y - (hi.y - lo.y) * 0.08f);
            for (V3 q : {anchor, a, b}) { pos.push_back(toWorld(q + n * 0.04f)); nrm.push_back(wn); }
        }
        setEmissive(true); trisN(pos, nrm, mulc(d.cockpit >= 2 ? mixc(K(colOf(d.accent)), {0.1f, 0.1f, 0.1f}, 0.2f) : glass, 1.4f * wreck)); setEmissive(false);
    } else switch (d.cockpit) {
        case 0: push(); translate(0, hh * 0.28f, hl * 0.50f - 0.05f); rotX(-0.35f); setEmissive(true); box(hw * 0.7f, hh * 0.20f, 0.12f, mulc(glass, 1.4f * wreck)); setEmissive(false); pop(); break;
        case 1: push(); translate(0, topY * 0.92f, cz); ellipsoid(hw * 0.26f, hh * 0.24f, hl * 0.16f, 4, 8, K(glass)); pop(); break;
        case 2: push(); translate(0, hh * 0.18f, hl * 0.5f); setEmissive(true); box(hw * 0.55f, hh * 0.07f, 0.15f, mixc(K(colOf(d.accent)), {0.1f, 0.1f, 0.1f}, 0.2f)); setEmissive(false); pop(); break;
        default: for (int k = -1; k <= 1; k += 2) { push(); translate(k * hw * 0.2f, hh * 0.22f, hl * 0.5f); setEmissive(true); box(hw * 0.14f, hh * 0.10f, 0.15f, K(colOf(d.accent))); setEmissive(false); pop(); } break;
    }
    // optional extras
    if (d.details & D_SHOULDER) for (int k = -1; k <= 1; k += 2) { push(); translate(k * (hw * 0.5f + 0.35f), hh * 0.35f, 0); rotZ(-k * 0.35f); bbox(0.5f, hh * 0.28f, hl * 0.45f, sec); pop(); }
    if (d.details & D_ANTENNA) for (int k = -1; k <= 1; k += 2) { V3 a = toWorld({k * hw * 0.38f, topY, -hl * 0.4f}), b = toWorld({k * hw * 0.38f + k * 0.2f, topY + hh * 1.0f, -hl * 0.45f}); rod(a, b, 0.05f, 0.02f, 4, dark); }
    if (d.details & D_EXHAUST) for (int k = -1; k <= 1; k += 2) { push(); translate(k * hw * 0.28f, topY + 0.3f, -hl * 0.46f); frustum(hh * 0.12f, hh * 0.10f, hh * 0.6f, 8, dark); translate(0, hh * 0.3f, 0); setEmissive(true); frustum(hh * 0.08f, hh * 0.08f, 0.05f, 8, {0.8f * wreck, 0.3f * wreck, 0.1f * wreck}); setEmissive(false); pop(); }
    if (d.details & D_MAST) { V3 a = toWorld({0, topY, -hl * 0.25f}), b = toWorld({0, topY + hh * 1.3f, -hl * 0.25f}); rod(a, b, 0.07f, 0.05f, 5, steel); push(); translate(0, topY + hh * 1.3f, -hl * 0.25f); bbox(hw * 0.28f, 0.2f, 0.35f, dark); translate(0, 0.14f, 0); bbox(hw * 0.1f, 0.12f, 0.12f, acc); pop(); }
    if (d.details & D_VENTS) for (int k = -1; k <= 1; k += 2) for (int j = 0; j < 4; j++) { push(); translate(k * (hw * 0.5f + 0.02f), hh * 0.15f - j * hh * 0.11f, -hl * 0.3f); bbox(0.06f, hh * 0.05f, hl * 0.22f, dark); pop(); }
    if (d.details & D_SPIKES) for (int k = -1; k <= 1; k += 2) for (int j = 0; j < 3; j++) { push(); translate(k * (hw * 0.5f + 0.5f), hh * 0.5f, (j - 1) * hl * 0.2f); rotZ(-k * PI / 2.0f); frustum(0.18f, 0.0f, 0.7f, 5, steel); pop(); }
    if (d.details & D_FLOODLIGHT) for (int k = -1; k <= 1; k += 2) { push(); translate(k * hw * 0.42f, topY * 0.8f, hl * 0.4f); bbox(0.3f, 0.2f, 0.25f, dark); setEmissive(true); translate(0, 0, 0.13f); bbox(0.22f, 0.14f, 0.03f, {1.0f * wreck, 0.95f * wreck, 0.7f * wreck}); setEmissive(false); pop(); }
    if (d.details & D_CAGE) for (int k = -2; k <= 2; k++) { V3 a = toWorld({k * hw * 0.18f, topY * 0.7f, cz - hl * 0.2f}), b = toWorld({k * hw * 0.18f, topY * 0.7f, cz + hl * 0.2f}); rod(a, b, 0.04f, 0.04f, 4, steel); }

    // weapons on their hardpoints
    for (auto& m : d.mounts) {
        const WeaponDef* w = findWeapon(m.weapon);
        if (!w || m.hardpoint < 0 || m.hardpoint >= (int)c.hardpoints.size()) continue;
        if (p.hpDestroyed && m.hardpoint < (int)p.hpDestroyed->size() && (*p.hpDestroyed)[m.hardpoint]) continue;
        Hardpoint h = hardpointOf(d, m.hardpoint);
        push(); translate(h.x, h.y, h.z);
        // a side mount sits on a short pylon so it clears the hull
        if (std::fabs(h.x) > 1.0f) { push(); translate(-h.x * 0.12f, 0, -0.3f); box(0.45f, 0.45f, 1.2f, steel); pop(); }
        drawWeaponModel(*w, pri, sec, dark, p.heat01);
        pop();
    }
    pop();
}
void drawEmblemPreview(int) {}
Col plateColour(float mm) {
    static const float K[5] = {10, 30, 45, 80, 140};
    static const Col C[5] = {{0.85f, 0.12f, 0.10f}, {0.90f, 0.45f, 0.10f}, {0.92f, 0.80f, 0.20f}, {0.30f, 0.75f, 0.35f}, {0.20f, 0.45f, 0.90f}};
    if (mm <= K[0]) return C[0];
    for (int i = 1; i < 5; i++) if (mm <= K[i]) return mixc(C[i - 1], C[i], (mm - K[i - 1]) / (K[i] - K[i - 1]));
    return C[4];
}
