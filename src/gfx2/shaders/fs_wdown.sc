$input v_texcoord0, v_color0
// Project Walker - bloom, a step down: half the picture, the first step keeps only what's bright (render.cpp FS_DOWN)
#include <bgfx_shader.sh>
SAMPLER2D(srcTex, 0);
uniform vec4 texel; uniform vec4 bloomP;
void main(){
 vec2 uv=gl_FragCoord.xy*texel.xy*2.0;
 vec3 c=(texture2D(srcTex,uv+texel.xy*vec2(-1.0,-1.0)).xyz+texture2D(srcTex,uv+texel.xy*vec2(1.0,-1.0)).xyz+
         texture2D(srcTex,uv+texel.xy*vec2(-1.0,1.0)).xyz+texture2D(srcTex,uv+texel.xy*vec2(1.0,1.0)).xyz)*0.25;
 if(bloomP.x>0.5){ float l=max(c.x,max(c.y,c.z)); float k=smoothstep(bloomP.y,bloomP.y+0.25,l); c*=k; }
 gl_FragColor=vec4(c,1.0);
}
