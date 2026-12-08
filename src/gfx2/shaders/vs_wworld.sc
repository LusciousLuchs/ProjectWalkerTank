$input a_position, a_texcoord0, a_normal, a_color0
$output v_texcoord0, v_color0, v_normal, v_pos
// Project Walker - the world's vertex shader (render.cpp VS_WORLD): g3 hands over world-space positions and normals;
// the texture coordinate carries the material code
#include <bgfx_shader.sh>
#include "common.sh"
uniform mat4 mvp;
void main()
{
    v_pos = a_position; v_normal = a_normal; v_color0 = a_color0; v_texcoord0 = a_texcoord0;
    gl_Position = clipFix(mul(mvp, vec4(a_position, 1.0)));
}
