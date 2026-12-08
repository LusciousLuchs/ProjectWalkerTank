#include "hulledit.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include "imgui.h"
#include "raylib.h"
#include "rlImGui.h"
#include "game.hpp"
#include "mechgfx.hpp"

namespace hulledit {
namespace {
enum class Pick { Corners = 0, Plates, Weapons };
struct Snap { HullShape hull; std::vector<HpPlace> hp; };
struct State {
    bool active = false, seen = false, mirror = true, plateView = false, snap = true;
    Pick mode = Pick::Plates;
    std::vector<int> corners, plates;   // the picked ones
    int hp = -1;                        // the hardpoint being placed (Weapons)
    int hoverCorner = -1, hoverPlate = -1, hoverArrow = -1;
    // a drag of an arrow
    int dragAxis = -1; Vector2 press{}; Vector2 scrDir{}; float pxPerM = 1; V3 axis; HullShape start;
    std::vector<Snap> undo, redo;
    std::string note;
};
State S;

const float SNAP = 0.05f;   // metres
V3 origin(const MechDesign& d) { return {0, chassisOf(d).hullY, G.hWalkZ}; }
Vector2 toScreen(const MechDesign& d, V3 local) { V3 o = origin(d); return GetWorldToScreen({o.x + local.x, o.y + local.y, o.z + local.z}, G.cam); }
ImVec2 ui(Vector2 p) { float k = rlImGuiGetContentScale(); return ImVec2(p.x / k, p.y / k); }
float segDist(Vector2 p, Vector2 a, Vector2 b) {
    float vx = b.x - a.x, vy = b.y - a.y, l2 = vx * vx + vy * vy;
    float t = l2 > 0 ? std::clamp(((p.x - a.x) * vx + (p.y - a.y) * vy) / l2, 0.0f, 1.0f) : 0;
    return std::hypot(p.x - a.x - vx * t, p.y - a.y - vy * t);
}

HullShape& ensure(MechDesign& d) { if (d.hull.empty()) d.hull = hullOf(d); return d.hull; }
void remember(MechDesign& d) {
    S.undo.push_back({d.hull, d.hpPlace});
    if (S.undo.size() > 100) S.undo.erase(S.undo.begin());
    S.redo.clear();
}
void restore(MechDesign& d, std::vector<Snap>& from, std::vector<Snap>& to) {
    if (from.empty()) return;
    to.push_back({d.hull, d.hpPlace});
    d.hull = from.back().hull; d.hpPlace = from.back().hp; from.pop_back();
    S.corners.clear(); S.plates.clear();
}

// the corners an arrow moves: the picked corners, or the picked plates' corners
std::vector<int> moving(const HullShape& h) {
    std::set<int> c(S.corners.begin(), S.corners.end());
    if (S.mode == Pick::Plates) for (int p : S.plates) if (p < h.plates()) for (int k : h.plateCorners(p)) c.insert(k);
    return std::vector<int>(c.begin(), c.end());
}
V3 selCentre(const HullShape& h) {
    auto m = moving(h); V3 c;
    for (int k : m) c = c + h.pts[k];
    return m.empty() ? c : c * (1.0f / m.size());
}
V3 selNormal(const HullShape& h) {
    V3 n; for (int p : S.plates) if (p < h.plates()) n = n + plateNormal(h, p);
    return norm3(n);
}
// the arrows: x red, y green, z blue, and out of the picked plates (amber)
int arrowCount() { return S.mode == Pick::Plates && !S.plates.empty() ? 4 : 3; }
V3 arrowDir(const HullShape& h, int a) { return a == 0 ? V3{1, 0, 0} : a == 1 ? V3{0, 1, 0} : a == 2 ? V3{0, 0, 1} : selNormal(h); }
const float ARROW_PX = 80;
void arrowEnds(const MechDesign& d, const HullShape& h, int a, Vector2& from, Vector2& to) {
    V3 c = selCentre(h);
    from = toScreen(d, c);
    Vector2 t = toScreen(d, c + arrowDir(h, a) * 1.0f);
    float dx = t.x - from.x, dy = t.y - from.y, l = std::hypot(dx, dy);
    float k = rlImGuiGetContentScale();
    if (l < 1e-3f) { to = from; return; }
    to = {from.x + dx / l * ARROW_PX * k, from.y + dy / l * ARROW_PX * k};
}
bool hasSelection() { return (S.mode == Pick::Corners && !S.corners.empty()) || (S.mode == Pick::Plates && !S.plates.empty()); }

void applyDrag(MechDesign& d, float metres) {
    HullShape& h = d.hull;
    h = S.start;
    V3 v = S.axis * metres;
    std::map<int, V3> disp;
    for (int k : moving(S.start)) {
        if (disp.count(k)) continue;
        disp[k] = v;
        if (!S.mirror) continue;
        int tw = mirrorCorner(S.start, k);
        if (tw == k) disp[k].x = 0;
        else if (tw >= 0 && !disp.count(tw)) disp[tw] = {-v.x, v.y, v.z};
    }
    for (auto& [k, dv] : disp) h.pts[k] = h.pts[k] + dv;
}

void place(MechDesign& d, int hp, V3 at, V3 n) {
    const Chassis& c = chassisOf(d);
    if (hp < 0 || hp >= (int)c.hardpoints.size()) return;
    remember(d);
    if (d.hpPlace.size() < c.hardpoints.size()) d.hpPlace.resize(c.hardpoints.size());
    V3 p = at + n * 0.3f;
    d.hpPlace[hp] = {true, p.x, p.y, p.z};
    if (S.mirror && std::fabs(p.x) > 0.2f) {   // the hardpoint at the same place on the other side, if there is one
        for (int i = 0; i < (int)c.hardpoints.size(); i++) {
            if (i == hp) continue;
            const Hardpoint& me = c.hardpoints[hp];
            if (c.hardpoints[i].size == me.size && std::fabs(c.hardpoints[i].x + me.x) < 0.05f && std::fabs(c.hardpoints[i].z - me.z) < 0.05f && std::fabs(c.hardpoints[i].y - me.y) < 0.05f) {
                d.hpPlace[i] = {true, -p.x, p.y, p.z}; break;
            }
        }
    }
}
}   // namespace

bool active() { return S.active; }
bool plateView() { return S.active && S.plateView; }
void beginFrame() { S.seen = false; }
void endFrame() {
    if (S.active && !S.seen) { S.dragAxis = -1; }
    S.active = S.seen;
}

// ---------------------------------------------------------------- the panel
void panel(MechDesign& d) {
    S.seen = true;
    const HullShape view = hullOf(d);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Pick corners or plates in the view and drag the arrows (Alt: no snapping). Drag empty space or use the right mouse to turn the view.");
    ImGui::PopStyleColor();
    ImGui::Spacing();
    int m = (int)S.mode;
    ImGui::RadioButton("Corners", &m, 0); ImGui::SameLine(); ImGui::RadioButton("Plates", &m, 1); ImGui::SameLine(); ImGui::RadioButton("Weapons", &m, 2);
    if (m != (int)S.mode) { S.mode = (Pick)m; S.corners.clear(); S.plates.clear(); S.hp = -1; }
    ImGui::Checkbox("Mirror both sides", &S.mirror); ImGui::SameLine(); ImGui::Checkbox("Snap 5 cm", &S.snap);
    ImGui::Checkbox("Show plate thickness", &S.plateView);
    if (S.plateView) {   // the colours' key
        ImGui::SameLine();
        ImVec2 p = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, hgt = ImGui::GetFrameHeight();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int i = 0; i < 40; i++) {
            Col c = plateColour(5 + i * 4.0f);
            dl->AddRectFilled(ImVec2(p.x + w * i / 40, p.y + 4), ImVec2(p.x + w * (i + 1) / 40 + 1, p.y + hgt - 4), IM_COL32((int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255), 255));
        }
        dl->AddText(ImVec2(p.x + 3, p.y + 3), IM_COL32(0, 0, 0, 220), "5");
        dl->AddText(ImVec2(p.x + w - 30, p.y + 3), IM_COL32(255, 255, 255, 230), "160");
        ImGui::Dummy(ImVec2(w, hgt));
    }
    if (ImGui::Button("Undo") || (ImGui::IsKeyPressed(ImGuiKey_Z) && ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyShift)) restore(d, S.undo, S.redo);
    ImGui::SameLine();
    if (ImGui::Button("Redo") || (ImGui::GetIO().KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Y) || (ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))))) restore(d, S.redo, S.undo);
    ImGui::SameLine(); ImGui::TextDisabled("%d", (int)S.undo.size());
    ImGui::Separator();

    if (S.mode == Pick::Plates) {
        S.plates.erase(std::remove_if(S.plates.begin(), S.plates.end(), [&](int p) { return p >= view.plates(); }), S.plates.end());
        if (S.plates.empty()) ImGui::TextDisabled("Click a plate (Shift: more than one).");
        else {
            float mm = view.thick(S.plates[0]), area = 0;
            for (int p : S.plates) area += plateArea(view, p);
            ImGui::Text("%d plate%s, %.1f m2", (int)S.plates.size(), S.plates.size() == 1 ? "" : "s", area);
            ImGui::SetNextItemWidth(-90);
            Snap before{d.hull, d.hpPlace};
            bool changed = ImGui::SliderFloat("Thickness", &mm, 5, 200, "%.0f mm");
            if (ImGui::IsItemActivated()) { S.undo.push_back(before); S.redo.clear(); }
            if (changed) {
                HullShape& h = ensure(d);
                for (int p : S.plates) { h.thick(p) = mm; if (S.mirror) { int mp = mirrorPlate(h, p); if (mp >= 0) h.thick(mp) = mm; } }
            }
            int p0 = S.plates[0];
            bool end = p0 == view.backPlate() || p0 == view.frontPlate();
            if (end) {
                if (ImGui::Button("Push out a new section  (E)") || ImGui::IsKeyPressed(ImGuiKey_E)) {
                    remember(d); HullShape& h = ensure(d);
                    bool front = p0 == h.frontPlate();
                    V3 lo, hi; hullBounds(h, lo, hi);
                    extrudeEnd(h, front, std::max(0.3f, (hi.z - lo.z) * 0.2f));
                    S.plates = {front ? h.frontPlate() : h.backPlate()};
                }
            } else {
                if (ImGui::Button("Cut a ring round here")) { remember(d); HullShape& h = ensure(d); cutRing(h, p0 / h.P); S.plates.clear(); }
                ImGui::SameLine();
                if (ImGui::Button("Cut along here")) { remember(d); HullShape& h = ensure(d); cutEdge(h, p0 % h.P, S.mirror); S.plates.clear(); }
                if (ImGui::Button("Remove this ring")) {
                    remember(d); HullShape& h = ensure(d);
                    int r = p0 / h.P; if (!removeRing(h, r + 1 < h.rings() - 1 ? r + 1 : r)) S.note = "A hull needs two rings at least."; S.plates.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Remove this edge")) {
                    remember(d); HullShape& h = ensure(d);
                    if (!removeCorner(h, p0 % h.P, S.mirror)) S.note = "Each ring needs three corners at least."; S.plates.clear();
                }
            }
        }
    } else if (S.mode == Pick::Corners) {
        S.corners.erase(std::remove_if(S.corners.begin(), S.corners.end(), [&](int k) { return k >= (int)view.pts.size(); }), S.corners.end());
        if (S.corners.empty()) ImGui::TextDisabled("Click a corner (Shift: more than one).");
        else {
            V3 c = selCentre(view);
            float xyz[3] = {c.x, c.y, c.z};
            ImGui::Text("%d corner%s", (int)S.corners.size(), S.corners.size() == 1 ? "" : "s");
            ImGui::SetNextItemWidth(-90);
            Snap before{d.hull, d.hpPlace};
            bool changed = ImGui::DragFloat3("Where (m)", xyz, 0.02f, -30, 30, "%.2f");
            if (ImGui::IsItemActivated()) { S.undo.push_back(before); S.redo.clear(); }
            if (changed) {
                ensure(d);
                S.start = d.hull;
                for (int a = 0; a < 3; a++) {
                    float dv = xyz[a] - (a == 0 ? c.x : a == 1 ? c.y : c.z);
                    if (std::fabs(dv) < 1e-6f) continue;
                    S.axis = arrowDir(view, a); applyDrag(d, dv); S.start = d.hull;
                }
            }
        }
    } else {
        const Chassis& c = chassisOf(d);
        ImGui::TextDisabled("Pick a hardpoint, then click the hull where it goes.");
        for (int i = 0; i < (int)c.hardpoints.size(); i++) {
            const WeaponDef* w = mountWeapon(d, i);
            char lab[128]; snprintf(lab, sizeof lab, "%s  %s", c.hardpoints[i].label.c_str(), w ? w->name : "(empty)");
            if (ImGui::Selectable(lab, S.hp == i)) S.hp = S.hp == i ? -1 : i;
        }
        if (ImGui::Button("Put them all on the hull")) {   // each hardpoint out along the line from the middle
            remember(d);
            HullShape h = hullOf(d);
            d.hpPlace.resize(c.hardpoints.size());
            for (int i = 0; i < (int)c.hardpoints.size(); i++) {
                Hardpoint hp = hardpointOf(d, i);
                V3 dir = norm3({hp.x, hp.y * 0.5f, hp.z * 0.3f});
                float t; int pl = hullRaycast(h, {0, hp.y * 0.5f, hp.z}, dir, t);
                if (pl < 0) continue;
                V3 at = V3{0, hp.y * 0.5f, hp.z} + dir * t + plateNormal(h, pl) * 0.3f;
                d.hpPlace[i] = {true, at.x, at.y, at.z};
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Back where they were")) { remember(d); d.hpPlace.clear(); }
    }
    if (!S.note.empty()) { ImGui::TextColored(ImVec4(1, 0.6f, 0.3f, 1), "%s", S.note.c_str()); }

    ImGui::Separator();
    MechStats st = computeStats(d);
    float area = hullArea(view), mm = plateVolume(view) / std::max(0.01f, area);
    ImGui::Text("Inside %.1f m3   Outside %.1f m2", hullVolume(view), area);
    ImGui::Text("Plates %.0f mm on average, %.1f t", mm, st.armorMass);
    ImGui::Text("%d rings x %d corners", view.rings(), view.P);
    ImGui::Separator();
    ImGui::TextUnformatted("Start again from");
    for (int s = 0; s < HULL_STARTS; s++) {
        if (s) ImGui::SameLine();
        if (ImGui::SmallButton(hullStartName(s))) {
            remember(d);
            const Chassis& c = chassisOf(d);
            d.hull = makeHull(s, c.hullW, c.hullH, c.hullL, TIER_MM[std::clamp(d.armorTier, 0, 3)]);
            if (s < 4) d.hullStyle = s;
            S.corners.clear(); S.plates.clear();
        }
    }
    if (!d.hull.empty() && ImGui::SmallButton("Back to the frame's own hull")) { remember(d); d.hull = HullShape(); S.corners.clear(); S.plates.clear(); }
}

// ---------------------------------------------------------------- the mouse
bool input(MechDesign& d, bool overUi) {
    if (!S.active) return false;
    HullShape view = hullOf(d);
    Vector2 mp = GetMousePosition();
    float k = rlImGuiGetContentScale();
    // dragging an arrow
    if (S.dragAxis >= 0) {
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { S.dragAxis = -1; return true; }
        float along = ((mp.x - S.press.x) * S.scrDir.x + (mp.y - S.press.y) * S.scrDir.y) / S.pxPerM;
        if (S.snap && !IsKeyDown(KEY_LEFT_ALT)) along = std::round(along / SNAP) * SNAP;
        applyDrag(d, along);
        return true;
    }
    S.hoverCorner = S.hoverPlate = S.hoverArrow = -1;
    if (overUi) return false;
    // the arrows first
    if (hasSelection()) {
        for (int a = 0; a < arrowCount(); a++) {
            Vector2 f, t; arrowEnds(d, view, a, f, t);
            if (segDist(mp, f, t) < 9 * k) S.hoverArrow = a;
        }
    }
    // what's under the mouse
    Ray ray = GetScreenToWorldRay(mp, G.cam);
    V3 o = origin(d), ro = {ray.position.x - o.x, ray.position.y - o.y, ray.position.z - o.z}, rd = {ray.direction.x, ray.direction.y, ray.direction.z};
    float tHit; int plate = hullRaycast(view, ro, rd, tHit);
    if (S.hoverArrow < 0) {
        if (S.mode == Pick::Corners) {
            float best = 12 * k;
            for (int i = 0; i < (int)view.pts.size(); i++) {
                Vector2 s = toScreen(d, view.pts[i]);
                float dd = std::hypot(s.x - mp.x, s.y - mp.y);
                // (a corner hidden behind the hull only counts if nothing nearer is under the mouse)
                V3 w = view.pts[i] - ro; float dist = len3(w);
                if (plate >= 0 && dist > tHit + 0.05f) dd += 6 * k;
                if (dd < best) { best = dd; S.hoverCorner = i; }
            }
        } else S.hoverPlate = plate;
    }
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return false;
    bool add = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (S.hoverArrow >= 0) {   // start a drag
        remember(d);
        ensure(d);
        view = d.hull;
        Vector2 f, t; arrowEnds(d, view, S.hoverArrow, f, t);
        V3 c = selCentre(view);
        S.axis = arrowDir(view, S.hoverArrow);
        Vector2 one = toScreen(d, c + S.axis * 1.0f), zero = toScreen(d, c);
        float dx = one.x - zero.x, dy = one.y - zero.y, l = std::hypot(dx, dy);
        S.pxPerM = std::max(1.0f, l); S.scrDir = l > 0 ? Vector2{dx / l, dy / l} : Vector2{1, 0};
        S.press = mp; S.start = view; S.dragAxis = S.hoverArrow; S.note.clear();
        return true;
    }
    if (S.mode == Pick::Weapons) {
        if (S.hp >= 0 && plate >= 0) { place(d, S.hp, ro + rd * tHit, plateNormal(view, plate)); return true; }
        return false;
    }
    auto pickInto = [&](std::vector<int>& sel, int what) {
        if (what < 0) { if (!add) sel.clear(); return false; }
        auto it = std::find(sel.begin(), sel.end(), what);
        if (add) { if (it != sel.end()) sel.erase(it); else sel.push_back(what); }
        else sel = {what};
        return true;
    };
    S.note.clear();
    if (S.mode == Pick::Corners) return pickInto(S.corners, S.hoverCorner);
    return pickInto(S.plates, S.hoverPlate);
}

// ---------------------------------------------------------------- drawing over the view
void overlay(const MechDesign& d) {
    if (!S.active) return;
    HullShape h = hullOf(d);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    auto P = [&](V3 q) { return ui(toScreen(d, q)); };
    ImU32 edge = IM_COL32(110, 220, 255, 110), amber = IM_COL32(255, 200, 80, 255);
    auto fillPlate = [&](int p, ImU32 c) {
        for (auto& t : hullTriangles(h)) if (t.plate == p) dl->AddTriangleFilled(P(t.a), P(t.b), P(t.c), c);
    };
    if (S.mode != Pick::Corners) {
        if (S.hoverPlate >= 0 && S.hoverPlate < h.plates()) fillPlate(S.hoverPlate, IM_COL32(110, 220, 255, 50));
        if (S.mode == Pick::Plates) for (int p : S.plates) if (p < h.plates()) {
            fillPlate(p, IM_COL32(255, 200, 80, 70));
            if (S.mirror) { int mp = mirrorPlate(h, p); if (mp >= 0 && mp != p) fillPlate(mp, IM_COL32(255, 200, 80, 30)); }
        }
    }
    for (int r = 0; r < h.rings(); r++) for (int j = 0; j < h.P; j++) {
        dl->AddLine(P(h.at(r, j)), P(h.at(r, j + 1)), edge, 1.2f);
        if (r + 1 < h.rings()) dl->AddLine(P(h.at(r, j)), P(h.at(r + 1, j)), edge, 1.2f);
    }
    if (S.mode == Pick::Corners) {
        for (int i = 0; i < (int)h.pts.size(); i++) dl->AddCircleFilled(P(h.pts[i]), i == S.hoverCorner ? 6.0f : 3.5f, i == S.hoverCorner ? IM_COL32(255, 255, 255, 240) : IM_COL32(110, 220, 255, 200));
        for (int i : S.corners) if (i < (int)h.pts.size()) {
            dl->AddCircleFilled(P(h.pts[i]), 6, amber);
            int tw = S.mirror ? mirrorCorner(h, i) : -1;
            if (tw >= 0 && tw != i) dl->AddCircle(P(h.pts[tw]), 6, amber, 12, 1.5f);
        }
    }
    if (S.mode == Pick::Weapons) {
        const Chassis& c = chassisOf(d);
        for (int i = 0; i < (int)c.hardpoints.size(); i++) {
            Hardpoint hp = hardpointOf(d, i);
            ImVec2 s = P({hp.x, hp.y, hp.z});
            ImU32 col = i == S.hp ? amber : IM_COL32(110, 220, 255, 230);
            dl->AddCircle(s, 9, col, 16, 2);
            dl->AddText(ImVec2(s.x + 11, s.y - 8), col, c.hardpoints[i].label.c_str());
        }
    }
    if (hasSelection()) {   // the arrows
        static const ImU32 AC[4] = {IM_COL32(235, 70, 60, 255), IM_COL32(90, 220, 90, 255), IM_COL32(70, 130, 255, 255), IM_COL32(255, 190, 60, 255)};
        for (int a = 0; a < arrowCount(); a++) {
            Vector2 f, t; arrowEnds(d, h, a, f, t);
            ImVec2 A = ui(f), B = ui(t);
            float dx = B.x - A.x, dy = B.y - A.y, l = std::hypot(dx, dy);
            if (l < 4) continue;
            dx /= l; dy /= l;
            bool hot = a == S.hoverArrow || a == S.dragAxis;
            float w = hot ? 4.0f : 2.5f;
            dl->AddLine(A, B, AC[a], w);
            dl->AddTriangleFilled(ImVec2(B.x + dx * 12, B.y + dy * 12), ImVec2(B.x - dy * 6, B.y + dx * 6), ImVec2(B.x + dy * 6, B.y - dx * 6), AC[a]);
        }
        if (S.dragAxis >= 0) {
            V3 c0 = selCentre(S.start), c1 = selCentre(h);
            float m = len3(c1 - c0);
            char t[32]; snprintf(t, sizeof t, "%.2f m", m);
            ImVec2 at = ui(GetMousePosition());
            dl->AddText(ImVec2(at.x + 16, at.y + 10), IM_COL32(255, 255, 255, 230), t);
        }
    }
}
void demo(MechDesign& d, int what) {
    const Chassis& c = chassisOf(d);
    HullShape h = makeHull(0, c.hullW, c.hullH, c.hullL, 45);
    extrudeEnd(h, true, c.hullL * 0.25f);
    int R = h.rings();
    for (int j = 0; j < h.P; j++) { V3& q = h.at(R - 1, j); q.x *= 0.55f; q.y = q.y * 0.6f - c.hullH * 0.12f; }   // a narrow sloped nose
    cutEdge(h, 0, true);                                                                                           // a ridge along the roof
    for (int r = 0; r < h.rings(); r++) h.at(r, 1).y += c.hullH * 0.18f;
    for (int p = 0; p < h.plates(); p++) { V3 n = plateNormal(h, p); h.thick(p) = n.z > 0.5f ? 110 : n.y > 0.5f ? 30 : 55; }
    d.hull = h;
    S.mode = what == 2 ? Pick::Corners : what == 3 ? Pick::Weapons : Pick::Plates;
    S.plateView = what == 1;
    S.plates.clear(); S.corners.clear();
    if (what == 0) S.plates = {h.frontPlate()};
    if (what == 2) S.corners = {(R - 1) * h.P + 1};
    if (what == 3) S.hp = 0;
}
}   // namespace hulledit
