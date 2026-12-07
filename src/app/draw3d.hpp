#pragma once
#include <vector>
#include "sim.hpp"

// A tiny flat-shaded, low-poly drawing layer over raylib's immediate mode (PolyGun's look: faceted, lit by one sun).
// Everything is built from convex solids with a transform stack, so a mech is a few hundred calls.
struct Col { float r, g, b; };
inline Col mulc(Col c, float k) { return {c.r * k, c.g * k, c.b * k}; }
inline Col mixc(Col a, Col b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Col colOf(const float* c) { return {c[0], c[1], c[2]}; }

namespace g3 {
void reset();                         // identity transform, empty stack
void push(); void pop();
void translate(float x, float y, float z);
void rotY(float rad); void rotX(float rad); void rotZ(float rad);   // applied in the current local frame
V3   toWorld(V3 local);               // local point to world
void setEmissive(bool on);            // unlit (glow) drawing
void setAlpha(float a);
void box(float w, float h, float l, Col c);                           // centred on the origin
void prismX(const std::vector<float>& zy, float width, Col c);       // polygon in (z,y) pairs extruded along x, centred
void prismY(const std::vector<float>& xz, float height, Col c);      // polygon in (x,z) pairs extruded along y, centred
void frustum(float rBottom, float rTop, float h, int n, Col c);      // along y, centred
void ellipsoid(float rx, float ry, float rz, int rings, int segs, Col c);
void limb(V3 a, V3 b, float w, float h, Col c);                      // world-space box from a to b
void rod(V3 a, V3 b, float r0, float r1, int n, Col c);              // world-space tapered cylinder
void quad(float cx, float cy, float cz, float ux, float uy, float uz, float vx, float vy, float vz, Col c); // flat panel (local)
void poly(const std::vector<float>& pts2, V3 origin, V3 ax, V3 ay, Col c);   // flat convex polygon in local space
void ground(float cx, float cz, float halfSize, float cell, Col a, Col b, float seed);
}
