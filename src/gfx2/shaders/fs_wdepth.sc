$input v_texcoord0, v_color0, v_normal, v_pos
// Project Walker - the sun's shadow picture: only its depth matters (render.cpp FS_DEPTH)
#include <bgfx_shader.sh>
void main(){ gl_FragColor=vec4_splat(1.0); }
