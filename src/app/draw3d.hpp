#pragma once
#include <vector>
#include "sim.hpp"

// A small drawing layer over raylib's immediate mode: convex solids with a transform stack, so a mech is a few hundred
// calls. Each vertex carries its normal and a material code in its texture coordinate, which the lit shader
// (render.cpp) turns into per-pixel light:
//   u 0..1 metalness, v 0..1 roughness     a surface
//   v >= 2                                  glowing, brightness v - 2 (unlit, blooms)
//   u = -1 the ground, -2 rock               procedural materials
// Without the shader (an old driver), g3 lights each triangle on the CPU as before (`setCpuLighting`).
struct Col { float r, g, b; };
inline Col mulc(Col c, float k) { return {c.r * k, c.g * k, c.b * k}; }
inline Col mixc(Col a, Col b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Col colOf(const float* c) { return {c[0], c[1], c[2]}; }

namespace g3 {
void reset();                         // identity transform, empty stack, default material
void push(); void pop();              // (the material is pushed and popped with the transform)
void translate(float x, float y, float z);
void rotY(float rad); void rotX(float rad); void rotZ(float rad);   // applied in the current local frame
V3   toWorld(V3 local);               // local point to world
V3   toWorldDir(V3 dir);
void frameAt(V3 origin, V3 ex, V3 ey, V3 ez);   // replace the transform with this world frame
void along(V3 a, V3 b, V3 side);  // a world frame at the middle of a-b: local z along it, local x toward `side`
void setEmissive(bool on, float brightness = 1.0f);   // unlit (glow) drawing
void setAlpha(float a);
void setMaterial(float metal, float rough);           // painted steel 0.25/0.5 by default
void setSpecial(int code);                             // 0 none, 1 ground, 2 rock
void setCpuLighting(bool on);                          // light on the CPU (no shader)
void box(float w, float h, float l, Col c);                           // centred on the origin
void bevelBox(float w, float h, float l, float bevel, Col c);         // a box with its edges cut at 45 degrees
void prismX(const std::vector<float>& zy, float width, Col c);       // polygon in (z,y) pairs extruded along x, centred
void prismY(const std::vector<float>& xz, float height, Col c);      // polygon in (x,z) pairs extruded along y, centred
void frustum(float rBottom, float rTop, float h, int n, Col c);      // along y, centred (smooth sides from 8 sides up)
void ellipsoid(float rx, float ry, float rz, int rings, int segs, Col c);   // smooth
void limb(V3 a, V3 b, float w, float h, Col c);                      // world-space box from a to b
void rod(V3 a, V3 b, float r0, float r1, int n, Col c);              // world-space tapered cylinder
void quad(float cx, float cy, float cz, float ux, float uy, float uz, float vx, float vy, float vz, Col c); // flat panel (local)
void poly(const std::vector<float>& pts2, V3 origin, V3 ax, V3 ay, Col c);   // flat convex polygon in local space
void ground(float cx, float cz, float halfSize, float cell, Col a, Col b, float seed);
void trisN(const std::vector<V3>& pos, const std::vector<V3>& nrm, Col c);   // world-space triangles, a normal per corner
void flat(float cx, float cz, float halfSize, float cell, float y, Col c);   // a flat sheet of the current material
// (the Godot build, WALKER_G3_SINK) what was drawn, as triangle lists: position, normal, material code, colour
struct Sink { std::vector<float> pos, nrm, uv; std::vector<unsigned char> col; void clear(); };
Sink& sink();
}
