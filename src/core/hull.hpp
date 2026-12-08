// Project Walker - a walker's hull as the player shapes it (the Sprocket-style designer).
//
// The hull is a row of rings from the back to the front, every ring with the same number of corners: neighbouring
// rings are joined by four-cornered plates, and the first and last rings are closed by a back and a front plate.
// Every plate has its own armour thickness (mm). The player drags corners and plates, pushes the end plates out into new
// sections, cuts rings and edges in, and sets each plate's thickness. Hull-local metres, as hardpoints: x is the
// walker's LEFT, y up, z forward, from the hull centre. Mirroring (on by default) moves a corner's twin across x = 0.
#pragma once
#include <string>
#include <vector>
#include "vec.hpp"

struct HullShape {
    int P = 0;                       // corners per ring
    std::vector<V3> pts;             // ring r, corner j at pts[r * P + j]; ring 0 is the back
    std::vector<float> side;         // the side plates' thickness, mm: plate (r, j) joins corners j, j+1 of rings r, r+1
    float back = 45, front = 45;     // the end plates' thickness, mm

    bool empty() const { return pts.empty() || P < 3; }
    int rings() const { return P ? (int)pts.size() / P : 0; }
    V3& at(int r, int j) { return pts[r * P + ((j % P) + P) % P]; }
    const V3& at(int r, int j) const { return pts[r * P + ((j % P) + P) % P]; }
    // plates: 0 .. (rings-1)*P - 1 are the sides, then the back, then the front
    int plates() const { return (rings() - 1) * P + 2; }
    int backPlate() const { return (rings() - 1) * P; }
    int frontPlate() const { return (rings() - 1) * P + 1; }
    float& thick(int plate);
    float thick(int plate) const;
    std::vector<int> plateCorners(int plate) const;     // corner indexes into pts, in order round the plate
};

// the plate shapes the walker's styles start from: 0 angular, 1 rounded, 2 slab, 3 wedge, 4 a plain box
HullShape makeHull(int style, float w, float h, float l, float mm);
constexpr int HULL_STARTS = 5;
const char* hullStartName(int style);

// measurements
V3 plateCentre(const HullShape& s, int plate);
V3 plateNormal(const HullShape& s, int plate);         // pointing out of the hull
float plateArea(const HullShape& s, int plate);         // m^2
float hullArea(const HullShape& s);
float hullVolume(const HullShape& s);                   // m^3
float plateVolume(const HullShape& s);                  // sum of area x thickness (m^2 mm)
void hullBounds(const HullShape& s, V3& lo, V3& hi);
// the outside as triangles (three corners each, wound outward), with the plate each came from
struct HullTri { V3 a, b, c; int plate; };
std::vector<HullTri> hullTriangles(const HullShape& s);
// the first plate a ray (hull-local) meets: -1 if none; t is the distance along dir (unit)
int hullRaycast(const HullShape& s, V3 from, V3 dir, float& t);

// mirroring: the corner at the same place on the other side (itself if it lies on the middle line), -1 if none
int mirrorCorner(const HullShape& s, int corner);
int mirrorPlate(const HullShape& s, int plate);

// editing (each keeps the shape closed; plates keep their thickness)
void extrudeEnd(HullShape& s, bool front, float dist);  // a new ring beyond the front (or back) plate
void cutRing(HullShape& s, int r, float at = 0.5f);     // a new ring between rings r and r+1
void cutEdge(HullShape& s, int j, bool mirror);         // a new corner between corners j and j+1 in every ring
bool removeRing(HullShape& s, int r);                   // (needs 3 rings or more)
bool removeCorner(HullShape& s, int j, bool mirror);    // the corner in every ring (needs 4 corners or more)
void scaleHull(HullShape& s, float sx, float sy, float sz);
void setAllPlates(HullShape& s, float mm);

std::string hullToJson(const HullShape& s);             // (a JSON object)
bool hullFromJson(const std::string& text, HullShape& out);
