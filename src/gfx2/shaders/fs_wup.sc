$input v_texcoord0, v_color0
// Project Walker - bloom, a step up: a blurred level added onto the one above (render.cpp FS_UP)
#include <bgfx_shader.sh>
SAMPLER2D(srcTex, 0);
uniform vec4 texel;
void main(){
 vec2 uv=gl_FragCoord.xy*texel.zw; vec2 t=texel.xy;
 vec3 c=texture2D(srcTex,uv).xyz*4.0
  +(texture2D(srcTex,uv+vec2(t.x,0.0)).xyz+texture2D(srcTex,uv-vec2(t.x,0.0)).xyz+texture2D(srcTex,uv+vec2(0.0,t.y)).xyz+texture2D(srcTex,uv-vec2(0.0,t.y)).xyz)*2.0
  +(texture2D(srcTex,uv+t).xyz+texture2D(srcTex,uv-t).xyz+texture2D(srcTex,uv+vec2(t.x,-t.y)).xyz+texture2D(srcTex,uv+vec2(-t.x,t.y)).xyz);
 gl_FragColor=vec4(c/16.0,1.0);
}
