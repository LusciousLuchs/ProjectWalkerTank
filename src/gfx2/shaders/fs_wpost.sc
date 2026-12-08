$input v_texcoord0, v_color0
// Project Walker - the last step to the screen: FXAA, ambient occlusion, bloom, colour grade, vignette (render.cpp FS_POST)
#include <bgfx_shader.sh>
SAMPLER2D(srcTex, 0);
SAMPLER2D(occTex, 2);
SAMPLER2D(bloomTex, 4);
uniform vec4 size; uniform vec4 postP; uniform vec4 postQ;
float lum(vec3 c){ return dot(c,vec3(0.299,0.587,0.114)); }
vec3 fxaa(vec2 uv){
 vec2 px=size.zw;
 vec3 cM=texture2D(srcTex,uv).xyz;
 if(postQ.x<0.5) return cM;
 float lM=lum(cM); float lN=lum(texture2D(srcTex,uv+vec2(0.0,px.y)).xyz); float lS=lum(texture2D(srcTex,uv-vec2(0.0,px.y)).xyz);
 float lE=lum(texture2D(srcTex,uv+vec2(px.x,0.0)).xyz); float lW=lum(texture2D(srcTex,uv-vec2(px.x,0.0)).xyz);
 float lo=min(lM,min(min(lN,lS),min(lE,lW))); float hi=max(lM,max(max(lN,lS),max(lE,lW)));
 if(hi-lo<max(0.04,hi*0.12)) return cM;
 float lNW=lum(texture2D(srcTex,uv+vec2(-px.x,px.y)).xyz); float lNE=lum(texture2D(srcTex,uv+px).xyz);
 float lSW=lum(texture2D(srcTex,uv-px).xyz); float lSE=lum(texture2D(srcTex,uv+vec2(px.x,-px.y)).xyz);
 vec2 dir=vec2(-((lNW+lNE)-(lSW+lSE)),((lNW+lSW)-(lNE+lSE)));
 float red=max((lNW+lNE+lSW+lSE)*0.03125,1.0/128.0);
 dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+red),vec2_splat(-8.0),vec2_splat(8.0))*px;
 vec3 a=0.5*(texture2D(srcTex,uv+dir*(1.0/3.0-0.5)).xyz+texture2D(srcTex,uv+dir*(2.0/3.0-0.5)).xyz);
 vec3 b=a*0.5+0.25*(texture2D(srcTex,uv-dir*0.5).xyz+texture2D(srcTex,uv+dir*0.5).xyz);
 float lb=lum(b);
 return (lb<lo||lb>hi)?a:b;
}
void main(){
 vec2 uv=gl_FragCoord.xy*size.zw;
 vec3 c=fxaa(uv);
 if(postP.y>0.5){
  vec2 t=size.zw*2.0; float ao=0.0;
  ao+=texture2D(occTex,uv+t*vec2(-0.75,-0.75)).x+texture2D(occTex,uv+t*vec2(0.75,-0.75)).x+texture2D(occTex,uv+t*vec2(-0.75,0.75)).x+texture2D(occTex,uv+t*vec2(0.75,0.75)).x;
  c*=mix(0.35,1.0,ao*0.25); }
 c+=texture2D(bloomTex,uv).xyz*postP.x;
 float l=lum(c); c=mix(vec3_splat(l),c,postP.w);
 c=c*c*(3.0-2.0*c)*0.25+c*0.75;
 vec2 v=uv-0.5; c*=1.0-postP.z*dot(v,v)*1.2;
 gl_FragColor=vec4(c,1.0);
}
