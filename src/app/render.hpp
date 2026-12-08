#pragma once
#include <functional>
#include <vector>
#include "raylib.h"
#include "draw3d.hpp"

// The 3D look (render.cpp): per-pixel lighting with a sun, sky light and up to 8 point lights, sun shadows, a sky with
// clouds, height fog, procedural ground and rock, then ambient occlusion, bloom, FXAA and a colour grade.
// Every shader carries a `// @gfx2:<name>` marker and only vec4/mat4 uniforms, so the bgfx layer can swap in its
// precompiled Vulkan/Direct3D 12/OpenGL versions (src/gfx2/shaders/*.sc are line-for-line ports).
//
// A frame:  rnd::begin(cam, look, time);  rnd::shadows(focus, span, drawCasters);
//           rnd::beginMain();  ...draw with g3 (lit)...  rnd::unlit() for sprites, rnd::lit() back;  rnd::endMain();
//           rnd::post();   (then the 2D UI on top)
namespace rnd {
struct Light { V3 pos; float radius; Col col; };   // colour times brightness
struct Look {
    V3 sunDir = norm3({-0.45f, 0.62f, 0.40f});      // toward the sun
    Col sun = {3.2f, 2.95f, 2.6f};
    Col skyTop = {0.22f, 0.42f, 0.78f}, skyHorizon = {0.66f, 0.76f, 0.88f};
    Col ambSky = {0.42f, 0.52f, 0.68f}, ambGround = {0.26f, 0.23f, 0.19f};
    Col fog = {0.66f, 0.74f, 0.84f};
    float fogDensity = 0.0011f, fogHeight = 0.012f;  // per metre; how fast it thins with height
    float exposure = 1.0f, clouds = 0.45f, saturation = 1.08f, vignette = 0.35f, bloom = 0.55f;
    bool sky = true;                                  // false: a plain backdrop (indoors)
    Col backdrop = {0.05f, 0.06f, 0.08f};
    Col terrainB = {0.40f, 0.33f, 0.22f};             // the ground's second colour (dirt patches)
    float grass = 1;                                  // 1 grassland, 0 sand
};
struct Quality { bool shadows = true, ssao = true, bloom = true, fxaa = true; int shadowSize = 2048; };
Quality& quality();
void setQualityLevel(int level);   // the Settings choice: 0 high, 1 medium (no SSAO, smaller shadows), 2 low (no shadows or bloom)

bool available();                 // the shaders compiled (otherwise everything is drawn flat-lit by the CPU)
void begin(const Camera3D& cam, const Look& look, float time);
void setLights(const std::vector<Light>& lights);   // nearest to the camera first is best; at most 8 are used
void shadows(V3 focus, float span, const std::function<void()>& drawCasters);
void beginMain();                 // into the scene picture: clears, draws the sky, 3D mode, lit shader on
void lit();                       // the lit shader (default inside the main pass)
void unlit();                     // raylib's plain shader (lines, sprites)
void endMain();
void post();                      // to the screen
Texture2D softSprite();           // a soft round puff for smoke and glows
Col fogged(V3 p, Col c);          // what the fog does to an unlit colour at p (for sprites)
const Look& look();
const Camera3D& camera();
}
