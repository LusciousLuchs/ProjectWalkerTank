// Project Walker - the 3D look: see render.hpp.
#include "render.hpp"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <string>
#include "rlgl.h"
#include "raymath.h"

namespace rnd {
namespace {
// ------------------------------------------------------------------ shaders (GLSL 3.30; ports in src/gfx2/shaders)
// Every uniform is a vec4 or mat4 and every sampler has a fixed name (bgfx registers: depthTex 1, occTex 2,
// bloomTex 4, shadowMap 7), so the bgfx versions take the same values.
const char* VS_WORLD = R"(#version 330
// @gfx2:wworld
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 vertexColor;
uniform mat4 mvp;
out vec3 fragPos; out vec3 fragNormal; out vec4 fragColor; out vec2 fragMat;
// g3 hands over world-space positions and normals: the batch's model matrix is the identity
void main(){ fragPos=vertexPosition; fragNormal=vertexNormal; fragColor=vertexColor; fragMat=vertexTexCoord;
 gl_Position=mvp*vec4(vertexPosition,1.0); }
)";

// shared by the lit and sky shaders: noise, fog, tone mapping
const char* COMMON = R"(
uniform vec4 camPos; uniform vec4 sunDir; uniform vec4 sunCol; uniform vec4 fogCol; uniform vec4 fogP;
float h2(vec2 p){ vec3 q=fract(vec3(p.xyx)*0.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
float vn(vec2 p){ vec2 i=floor(p), f=fract(p); vec2 u=f*f*(3.0-2.0*f);
 return mix(mix(h2(i),h2(i+vec2(1.0,0.0)),u.x), mix(h2(i+vec2(0.0,1.0)),h2(i+vec2(1.0,1.0)),u.x), u.y); }
float fbm(vec2 p){ float s=0.0, a=0.5; for(int i=0;i<5;i++){ s+=a*vn(p); p=p*2.03+vec2(1.7,9.2); a*=0.5; } return s; }
float h3(vec3 p){ p=fract(p*0.1031); p+=dot(p,p.zyx+31.32); return fract((p.x+p.y)*p.z); }
float vn3(vec3 p){ vec3 i=floor(p), f=fract(p); vec3 u=f*f*(3.0-2.0*f);
 float a=mix(mix(h3(i),h3(i+vec3(1,0,0)),u.x), mix(h3(i+vec3(0,1,0)),h3(i+vec3(1,1,0)),u.x), u.y);
 float b=mix(mix(h3(i+vec3(0,0,1)),h3(i+vec3(1,0,1)),u.x), mix(h3(i+vec3(0,1,1)),h3(i+vec3(1,1,1)),u.x), u.y);
 return mix(a,b,u.z); }
// height fog: thick near the ground, thinning upward; the sun lights it where you look toward it
vec3 applyFog(vec3 col, vec3 P){
 vec3 d=P-camPos.xyz; float dist=length(d); vec3 v=d/max(dist,1e-4);
 float y0=max(camPos.y,0.0), y1=max(P.y,0.0), k=fogP.x;
 float dens = abs(y1-y0)>0.05 ? (exp(-k*y0)-exp(-k*y1))/(k*(y1-y0)) : exp(-k*y0);
 float f=1.0-exp(-fogCol.w*dist*dens);
 vec3 fc=fogCol.rgb+sunCol.rgb*fogP.y*pow(max(dot(v,sunDir.xyz),0.0),8.0);
 return mix(col,fc,clamp(f,0.0,1.0)); }
vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }
vec3 toScreen(vec3 c){ return pow(aces(c*fogP.w), vec3(1.0/2.2)); }
)";

const std::string FS_LIT = std::string("#version 330\n// @gfx2:wlit\n") + COMMON + R"(
in vec3 fragPos; in vec3 fragNormal; in vec4 fragColor; in vec2 fragMat;
uniform vec4 ambSky; uniform vec4 ambGnd; uniform vec4 skyTop; uniform vec4 terrB;
uniform vec4 shadowP; uniform mat4 lightVP; uniform sampler2D shadowMap;
uniform vec4 lightPos[8]; uniform vec4 lightCol[8]; uniform vec4 lightN;
out vec4 finalColor;
const float PI=3.14159265;
float shadowAt(vec3 P, vec3 N, float NdL){
 if(shadowP.x<0.5) return 1.0;
 vec4 c=lightVP*vec4(P+N*(0.06+0.12*(1.0-NdL)),1.0); vec3 s=c.xyz/c.w*0.5+0.5;
 if(s.x<0.0||s.x>1.0||s.y<0.0||s.y>1.0||s.z>1.0) return 1.0;
 float lit=0.0;
 float a0=h2(gl_FragCoord.xy)*6.2831853; mat2 rot=mat2(cos(a0),sin(a0),-sin(a0),cos(a0));
 for(int i=0;i<12;i++){
  float t=(float(i)+0.5)/12.0; float ph=float(i)*2.3999632;
  vec2 o=rot*vec2(cos(ph),sin(ph))*sqrt(t)*shadowP.y*2.2;
  float d=texture(shadowMap,s.xy+o).r;
  lit+= s.z-shadowP.z<=d ? 1.0 : 0.0; }
 lit/=12.0;
 vec2 e=min(s.xy,1.0-s.xy); float edge=smoothstep(0.0,0.08,min(e.x,e.y));   // fades out at the map's edge
 return mix(1.0,lit,edge); }
void main(){
 vec3 P=fragPos, N=normalize(fragNormal), V=normalize(camPos.xyz-P);
 vec3 alb=pow(fragColor.rgb,vec3(2.2));
 float metal=clamp(fragMat.x,0.0,1.0), rough=clamp(fragMat.y,0.04,1.0);
 if(fragMat.y>=1.99){   // glowing: unlit, bright enough to bloom
  finalColor=vec4(toScreen(applyFog(alb*(0.8+1.8*(fragMat.y-2.0)),P)*1.0),fragColor.a); return; }
 float dist=length(camPos.xyz-P);
 if(fragMat.x<-0.5 && fragMat.x>-1.5){   // the ground: two colours in big patches, finer mottling, tiny bumps
  vec2 q=P.xz;
  float macro=fbm(q*0.0045), mid=fbm(q*0.035+3.1), det=vn(q*0.8)*0.6+vn(q*2.7)*0.4;
  float near=1.0-smoothstep(25.0,160.0,dist);
  vec3 b=pow(terrB.rgb,vec3(2.2));
  float patchy=smoothstep(0.45,0.70,macro*0.55+mid*0.55);
  alb=mix(alb,b,patchy*0.85);
  alb*=0.78+0.30*macro+0.22*(det-0.5)*near+0.12*(mid-0.5);
  if(terrB.w>0.5){ float g=smoothstep(0.55,0.8,vn(q*0.18+7.0)); alb=mix(alb,alb*vec3(0.85,1.05,0.75),g*0.5); }
  float e=0.18; float hx=vn(q*1.3+vec2(e,0.0))-vn(q*1.3-vec2(e,0.0)), hz=vn(q*1.3+vec2(0.0,e))-vn(q*1.3-vec2(0.0,e));
  N=normalize(vec3(-hx*0.35*near,1.0,-hz*0.35*near));
  rough=0.95; metal=0.0;
 } else if(fragMat.x<-1.5){   // rock: strata and lumps in three dimensions
  float n=vn3(P*0.35)*0.55+vn3(P*1.3)*0.3+vn3(P*4.0)*0.15;
  float strata=0.5+0.5*sin(P.y*2.2+n*5.0);
  alb*=0.62+0.55*n+0.12*strata;
  vec3 g=vec3(vn3(P*1.3+vec3(0.2,0,0))-vn3(P*1.3-vec3(0.2,0,0)), vn3(P*1.3+vec3(0,0.2,0))-vn3(P*1.3-vec3(0,0.2,0)), vn3(P*1.3+vec3(0,0,0.2))-vn3(P*1.3-vec3(0,0,0.2)));
  N=normalize(N-g*0.6);
  rough=0.9; metal=0.0;
 } else {   // painted plate: faint panel grime toward the bottom, worn paint on edges seen side-on
  float grime=vn3(P*0.9)*0.5+vn3(P*3.1)*0.5;
  alb*=0.88+0.2*grime;
 }
 vec3 L=sunDir.xyz; float NdL=max(dot(N,L),0.0), NdV=max(dot(N,V),1e-3);
 vec3 F0=mix(vec3(0.04),alb,metal);
 float a=rough*rough, a2=a*a;
 // the sun: GGX highlight, Schlick Fresnel, Smith visibility
 vec3 H=normalize(L+V); float NdH=max(dot(N,H),0.0), VdH=max(dot(V,H),0.0);
 float D=a2/(PI*pow(NdH*NdH*(a2-1.0)+1.0,2.0));
 vec3 F=F0+(1.0-F0)*pow(1.0-VdH,5.0);
 float k=(rough+1.0)*(rough+1.0)/8.0; float G=NdL/(NdL*(1.0-k)+k)*NdV/(NdV*(1.0-k)+k);
 vec3 spec=D*F*G/max(4.0*NdL*NdV,1e-3);
 vec3 kd=(1.0-F)*(1.0-metal);
 float sh=shadowAt(P,N,NdL);
 vec3 col=(kd*alb/PI+spec)*sunCol.rgb*NdL*sh;
 // the sky and the ground light it from all round; metal reflects the sky
 float up=N.y*0.5+0.5;
 vec3 amb=mix(ambGnd.rgb,ambSky.rgb,up);
 vec3 Fa=F0+(max(vec3(1.0-rough),F0)-F0)*pow(1.0-NdV,5.0);
 vec3 R=reflect(-V,N);
 vec3 env=mix(ambGnd.rgb*0.8,mix(fogCol.rgb,skyTop.rgb,clamp(R.y*1.6,0.0,1.0)),smoothstep(-0.15,0.1,R.y));
 col+=kd*alb*amb*(0.75+0.25*sh)+Fa*env*(1.0-rough*0.7)*(0.5+0.5*sh);
 // nearby lights: flashes, fires, lamps
 for(int i=0;i<8;i++){
  if(float(i)>=lightN.x) break;
  vec3 d=lightPos[i].xyz-P; float l=length(d); float r=lightPos[i].w;
  if(l>=r) continue;
  vec3 Ld=d/l; float q=l/r; float w=1.0-q*q; float att=w*w/(1.0+16.0*q*q);
  float nl=max(dot(N,Ld),0.0); vec3 Hl=normalize(Ld+V);
  float Dl=a2/(PI*pow(max(dot(N,Hl),0.0)*max(dot(N,Hl),0.0)*(a2-1.0)+1.0,2.0));
  col+=(kd*alb/PI+F0*Dl*0.25)*lightCol[i].rgb*nl*att;
 }
 col=applyFog(col,P);
 finalColor=vec4(toScreen(col),fragColor.a);
}
)";

const std::string FS_SKY = std::string("#version 330\n// @gfx2:wsky\n") + COMMON + R"(
in vec3 fragPos; in vec3 fragNormal; in vec4 fragColor; in vec2 fragMat;
uniform vec4 skyTop; uniform vec4 ambGnd; uniform vec4 skyP;   // x cloud cover, y time
out vec4 finalColor;
void main(){
 vec3 d=normalize(fragPos-camPos.xyz); float h=d.y;
 vec3 hor=fogCol.rgb;
 vec3 col=mix(hor,skyTop.rgb,pow(clamp(h,0.0,1.0),0.55));
 col=mix(col,mix(hor,ambGnd.rgb*0.5,0.35),smoothstep(0.0,-0.25,h));
 float sd=max(dot(d,sunDir.xyz),0.0);
 col+=sunCol.rgb*(0.04*pow(sd,6.0)+0.12*pow(sd,64.0));
 // clouds: a layer of noise seen from below, lit toward the sun, thinning to the horizon
 if(h>0.0 && skyP.x>0.0){
  vec2 p=d.xz/(h+0.06)*0.9+vec2(skyP.y*0.004,skyP.y*0.0015);
  float n=fbm(p*0.6)+0.35*fbm(p*2.3+5.0);
  float c=smoothstep(1.05-skyP.x*0.75,1.35-skyP.x*0.6,n);
  float lightK=0.65+0.45*pow(sd,3.0)+0.25*(fbm(p*0.6+vec2(0.05,0.03))-n+0.2);
  vec3 cc=mix(hor*0.9,vec3(1.0),0.55)*lightK*(0.8+0.4*sunCol.r/3.0);
  col=mix(col,cc,c*smoothstep(0.0,0.18,h)*0.92);
 }
 col+=sunCol.rgb*6.0*smoothstep(0.99955,0.99985,sd);   // the sun's disc
 finalColor=vec4(toScreen(col),1.0);
}
)";

const char* FS_DEPTH = R"(#version 330
// @gfx2:wdepth
in vec3 fragPos; in vec3 fragNormal; in vec4 fragColor; in vec2 fragMat;
out vec4 finalColor;
void main(){ finalColor=vec4(1.0); }
)";

// ambient occlusion from the depth picture, half size
const char* FS_SSAO = R"(#version 330
// @gfx2:wssao
uniform sampler2D depthTex; uniform vec4 projP; uniform vec4 size; uniform vec4 aoP;   // projP: near, far, tan(fov/2), aspect
out vec4 finalColor;
float linZ(vec2 uv){ float d=texture(depthTex,uv).r*2.0-1.0; return 2.0*projP.x*projP.y/(projP.y+projP.x-d*(projP.y-projP.x)); }
vec3 viewPos(vec2 uv){ float z=linZ(uv); vec2 n=uv*2.0-1.0; return vec3(n.x*projP.z*projP.w*z, n.y*projP.z*z, -z); }
void main(){
 vec2 uv=gl_FragCoord.xy*size.zw;
 if(texture(depthTex,uv).r>=0.99999){ finalColor=vec4(1.0); return; }
 vec3 P=viewPos(uv);
 vec2 px=size.zw*2.0;
 vec3 Pr=viewPos(uv+vec2(px.x,0.0)), Pl=viewPos(uv-vec2(px.x,0.0)), Pu=viewPos(uv+vec2(0.0,px.y)), Pd=viewPos(uv-vec2(0.0,px.y));
 vec3 dx=abs(Pr.z-P.z)<abs(P.z-Pl.z)?Pr-P:P-Pl, dy=abs(Pu.z-P.z)<abs(P.z-Pd.z)?Pu-P:P-Pd;
 vec3 N=normalize(cross(dx,dy)); if(dot(N,P)>0.0) N=-N;
 vec3 T=normalize(cross(N,abs(N.y)<0.95?vec3(0.0,1.0,0.0):vec3(1.0,0.0,0.0))); vec3 B=cross(N,T);
 ivec2 ip=ivec2(gl_FragCoord.xy)&3;
 float rot=(float(ip.x*4+ip.y)*7.0+0.5)/16.0*6.2831853;
 float R=aoP.x, occ=0.0; const int K=12;
 for(int i=0;i<K;i++){
  float t=(float(i)+0.5)/float(K); float r=sqrt(t); float ph=float(i)*2.3999632+rot;
  vec3 s=vec3(r*cos(ph),r*sin(ph),sqrt(1.0-t))*R*mix(0.2,1.0,t);
  vec3 Q=P+T*s.x+B*s.y+N*s.z;
  vec2 q=vec2(Q.x/(-Q.z*projP.z*projP.w),Q.y/(-Q.z*projP.z))*0.5+0.5;
  if(q.x<0.0||q.x>1.0||q.y<0.0||q.y>1.0) continue;
  vec3 v=viewPos(q)-P; float L=length(v);
  if(L<1e-4) continue;
  occ+=max(0.0,dot(v/L,N)-0.1)*(1.0-smoothstep(0.5,1.0,L/R));
 }
 float fade=1.0-smoothstep(60.0,160.0,-P.z);
 float ao=clamp(1.0-occ/float(K)*aoP.y*fade,0.0,1.0);
 finalColor=vec4(ao,ao,ao,1.0);
}
)";

// bloom: halve the picture (the first step keeps only what's bright), then add each level back up, blurred
const char* FS_DOWN = R"(#version 330
// @gfx2:wdown
uniform sampler2D srcTex; uniform vec4 texel; uniform vec4 bloomP;   // texel: 1/source size; bloomP.x: threshold on
out vec4 finalColor;
void main(){
 vec2 uv=gl_FragCoord.xy*texel.xy*2.0;
 vec3 c=(texture(srcTex,uv+texel.xy*vec2(-1.0,-1.0)).rgb+texture(srcTex,uv+texel.xy*vec2(1.0,-1.0)).rgb+
         texture(srcTex,uv+texel.xy*vec2(-1.0,1.0)).rgb+texture(srcTex,uv+texel.xy*vec2(1.0,1.0)).rgb)*0.25;
 if(bloomP.x>0.5){ float l=max(c.r,max(c.g,c.b)); float k=smoothstep(bloomP.y,bloomP.y+0.25,l); c*=k; }
 finalColor=vec4(c,1.0);
}
)";
const char* FS_UP = R"(#version 330
// @gfx2:wup
uniform sampler2D srcTex; uniform vec4 texel;   // texel: 1/source (smaller) size, zw: 1/target size
out vec4 finalColor;
void main(){
 vec2 uv=gl_FragCoord.xy*texel.zw; vec2 t=texel.xy;
 vec3 c=texture(srcTex,uv).rgb*4.0
  +(texture(srcTex,uv+vec2(t.x,0.0)).rgb+texture(srcTex,uv-vec2(t.x,0.0)).rgb+texture(srcTex,uv+vec2(0.0,t.y)).rgb+texture(srcTex,uv-vec2(0.0,t.y)).rgb)*2.0
  +(texture(srcTex,uv+t).rgb+texture(srcTex,uv-t).rgb+texture(srcTex,uv+vec2(t.x,-t.y)).rgb+texture(srcTex,uv+vec2(-t.x,t.y)).rgb);
 finalColor=vec4(c/16.0,1.0);
}
)";
// the last step to the screen: FXAA, ambient occlusion, bloom, colour grade, vignette
const char* FS_POST = R"(#version 330
// @gfx2:wpost
uniform sampler2D srcTex; uniform sampler2D occTex; uniform sampler2D bloomTex;
uniform vec4 size; uniform vec4 postP; uniform vec4 postQ;   // postP: bloom, ao on, vignette, saturation; postQ.x fxaa
out vec4 finalColor;
float lum(vec3 c){ return dot(c,vec3(0.299,0.587,0.114)); }
vec3 fxaa(vec2 uv){
 vec2 px=size.zw;
 vec3 cM=texture(srcTex,uv).rgb;
 if(postQ.x<0.5) return cM;
 float lM=lum(cM), lN=lum(texture(srcTex,uv+vec2(0.0,px.y)).rgb), lS=lum(texture(srcTex,uv-vec2(0.0,px.y)).rgb);
 float lE=lum(texture(srcTex,uv+vec2(px.x,0.0)).rgb), lW=lum(texture(srcTex,uv-vec2(px.x,0.0)).rgb);
 float lo=min(lM,min(min(lN,lS),min(lE,lW))), hi=max(lM,max(max(lN,lS),max(lE,lW)));
 if(hi-lo<max(0.04,hi*0.12)) return cM;
 float lNW=lum(texture(srcTex,uv+vec2(-px.x,px.y)).rgb), lNE=lum(texture(srcTex,uv+px).rgb);
 float lSW=lum(texture(srcTex,uv-px).rgb), lSE=lum(texture(srcTex,uv+vec2(px.x,-px.y)).rgb);
 vec2 dir=vec2(-((lNW+lNE)-(lSW+lSE)),((lNW+lSW)-(lNE+lSE)));
 float red=max((lNW+lNE+lSW+lSE)*0.03125,1.0/128.0);
 dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+red),vec2(-8.0),vec2(8.0))*px;
 vec3 a=0.5*(texture(srcTex,uv+dir*(1.0/3.0-0.5)).rgb+texture(srcTex,uv+dir*(2.0/3.0-0.5)).rgb);
 vec3 b=a*0.5+0.25*(texture(srcTex,uv-dir*0.5).rgb+texture(srcTex,uv+dir*0.5).rgb);
 float lb=lum(b);
 return (lb<lo||lb>hi)?a:b;
}
void main(){
 vec2 uv=gl_FragCoord.xy*size.zw;
 vec3 c=fxaa(uv);
 if(postP.y>0.5){   // the half-size occlusion, softened
  vec2 t=size.zw*2.0; float ao=0.0;
  ao+=texture(occTex,uv+t*vec2(-0.75,-0.75)).r+texture(occTex,uv+t*vec2(0.75,-0.75)).r+texture(occTex,uv+t*vec2(-0.75,0.75)).r+texture(occTex,uv+t*vec2(0.75,0.75)).r;
  c*=mix(0.35,1.0,ao*0.25); }
 c+=texture(bloomTex,uv).rgb*postP.x;
 float l=lum(c); c=mix(vec3(l),c,postP.w);                      // saturation
 c=c*c*(3.0-2.0*c)*0.25+c*0.75;                                 // a little contrast
 vec2 v=uv-0.5; c*=1.0-postP.z*dot(v,v)*1.2;                    // vignette
 finalColor=vec4(c,1.0);
}
)";

// ------------------------------------------------------------------ state
struct Prog { Shader sh{}; bool ok = false; std::vector<std::pair<std::string, int>> locs; };
int locOf(Prog& p, const char* name) {
    for (auto& l : p.locs) if (l.first == name) return l.second;
    int loc = GetShaderLocation(p.sh, name);
    p.locs.push_back({name, loc});
    return loc;
}
Prog gLit, gSky, gDepth, gSsao, gDown, gUp, gPost;
bool gInit = false, gOk = false;
Look gLook;
Camera3D gCam{};
float gTime = 0;
Quality gQ;
bool gShadowOn = false;
Matrix gLightVP{};
float gShadowTexel = 0, gShadowBias = 0;
std::vector<Light> gLights;

struct Target { unsigned fbo = 0; Texture2D color{}; Texture2D depth{}; int w = 0, h = 0; };
Target gScene, gAo, gShadow;
const int BLOOM_LEVELS = 5;
Target gBloom[BLOOM_LEVELS];
Texture2D gSprite{};

Col lin(Col c) { return {std::pow(c.r, 2.2f), std::pow(c.g, 2.2f), std::pow(c.b, 2.2f)}; }
void setV(Prog& p, const char* name, float x, float y = 0, float z = 0, float w = 0) {
    int loc = locOf(p, name);
    if (loc < 0) return;
    float v[4] = {x, y, z, w};
    SetShaderValue(p.sh, loc, v, SHADER_UNIFORM_VEC4);
}
void setC(Prog& p, const char* name, Col c, float w = 0) { setV(p, name, c.r, c.g, c.b, w); }
void setTex(Prog& p, const char* name, unsigned tex, int unit) {
    int loc = locOf(p, name);
    if (loc < 0) return;
    SetShaderValue(p.sh, loc, &unit, SHADER_UNIFORM_INT);
    rlActiveTextureSlot(unit); rlEnableTexture(tex); rlActiveTextureSlot(0);
}
Prog load(const char* vs, const char* fs) {
    Prog p; p.sh = LoadShaderFromMemory(vs, fs);
    p.ok = p.sh.id != 0 && p.sh.id != rlGetShaderIdDefault();
    return p;
}

void freeTarget(Target& t) {
    if (t.fbo) rlUnloadFramebuffer(t.fbo);
    if (t.color.id) rlUnloadTexture(t.color.id);
    if (t.depth.id) rlUnloadTexture(t.depth.id);
    t = Target();
}
// a picture to draw into: a colour texture and (if asked) a depth texture that can be read afterwards
void makeTarget(Target& t, int w, int h, bool color, bool depth) {
    freeTarget(t);
    t.w = w; t.h = h;
    t.fbo = rlLoadFramebuffer();
    rlEnableFramebuffer(t.fbo);
    if (color) {
        t.color.id = rlLoadTexture(nullptr, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
        t.color.width = w; t.color.height = h; t.color.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8; t.color.mipmaps = 1;
        rlTextureParameters(t.color.id, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR);
        rlTextureParameters(t.color.id, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR);
        rlTextureParameters(t.color.id, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP);
        rlTextureParameters(t.color.id, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
        rlFramebufferAttach(t.fbo, t.color.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (depth) {
        t.depth.id = rlLoadTextureDepth(w, h, false);
        t.depth.width = w; t.depth.height = h; t.depth.format = 19; t.depth.mipmaps = 1;
        rlFramebufferAttach(t.fbo, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (!rlFramebufferComplete(t.fbo)) TraceLog(LOG_WARNING, "RENDER: a %dx%d target isn't complete", w, h);
    rlDisableFramebuffer();
}
void bindTarget(const Target& t) {
    rlDrawRenderBatchActive();
    rlEnableFramebuffer(t.fbo);
    rlViewport(0, 0, t.w, t.h);
    rlMatrixMode(RL_PROJECTION); rlLoadIdentity(); rlOrtho(0, t.w, t.h, 0, 0, 1);
    rlMatrixMode(RL_MODELVIEW); rlLoadIdentity();
}
void unbindTarget() {
    rlDrawRenderBatchActive();
    rlDisableFramebuffer();
    rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
    rlMatrixMode(RL_PROJECTION); rlLoadIdentity(); rlOrtho(0, GetScreenWidth(), GetScreenHeight(), 0, 0, 1);
    rlMatrixMode(RL_MODELVIEW); rlLoadIdentity();
}
// a full-target pass with a fragment shader that reads gl_FragCoord
void fullPass(Prog& p, int w, int h) {
    BeginShaderMode(p.sh);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, 255);
    rlTexCoord2f(0, 0); rlVertex2f(0, 0); rlTexCoord2f(0, 1); rlVertex2f(0, (float)h);
    rlTexCoord2f(1, 1); rlVertex2f((float)w, (float)h); rlTexCoord2f(1, 0); rlVertex2f((float)w, 0);
    rlEnd();
    rlSetTexture(0);
    EndShaderMode();
}

void init() {
    if (gInit) return;
    gInit = true;
    const char* gfx = std::getenv("WALKER_GFX");
    if (gfx && !std::strcmp(gfx, "flat")) { g3::setCpuLighting(true); return; }
    if (gfx && !std::strcmp(gfx, "low")) { gQ.ssao = false; gQ.shadowSize = 1024; }
    gLit = load(VS_WORLD, FS_LIT.c_str()); gSky = load(VS_WORLD, FS_SKY.c_str()); gDepth = load(VS_WORLD, FS_DEPTH);
    gSsao = load(nullptr, FS_SSAO); gDown = load(nullptr, FS_DOWN); gUp = load(nullptr, FS_UP); gPost = load(nullptr, FS_POST);
    gOk = gLit.ok && gSky.ok && gDepth.ok && gPost.ok;
    if (!gOk) { TraceLog(LOG_WARNING, "RENDER: shaders failed: flat lighting"); g3::setCpuLighting(true); return; }
    if (!gSsao.ok) gQ.ssao = false;
    if (!gDown.ok || !gUp.ok) gQ.bloom = false;
    // the soft puff for smoke: a round falloff with a little noise in it
    const int S = 64;
    std::vector<unsigned char> px(S * S * 4);
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        float u = (x + 0.5f) / S * 2 - 1, v = (y + 0.5f) / S * 2 - 1, r = std::sqrt(u * u + v * v);
        float n = 0.5f + 0.5f * std::sin(x * 0.7f + std::sin(y * 0.45f) * 3) * std::cos(y * 0.6f + x * 0.2f);
        float a = std::clamp(1 - r, 0.0f, 1.0f); a = a * a * (3 - 2 * a) * (0.75f + 0.25f * n);
        unsigned char* p = &px[(y * S + x) * 4];
        p[0] = p[1] = p[2] = 255; p[3] = (unsigned char)(a * 255);
    }
    Image im{px.data(), S, S, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    gSprite = LoadTextureFromImage(im);
    SetTextureFilter(gSprite, TEXTURE_FILTER_BILINEAR);
}
void ensureTargets() {
    int w = GetRenderWidth(), h = GetRenderHeight();
    if (gScene.w != w || gScene.h != h) {
        makeTarget(gScene, w, h, true, true);
        makeTarget(gAo, std::max(1, w / 2), std::max(1, h / 2), true, false);
        for (int i = 0; i < BLOOM_LEVELS; i++) makeTarget(gBloom[i], std::max(1, w >> (i + 1)), std::max(1, h >> (i + 1)), true, false);
    }
    if (gQ.shadows && gShadow.w != gQ.shadowSize) makeTarget(gShadow, gQ.shadowSize, gQ.shadowSize, false, true);
}
// the lighting uniforms every world shader shares
void setScene(Prog& p) {
    const Look& L = gLook;
    setV(p, "camPos", gCam.position.x, gCam.position.y, gCam.position.z);
    setV(p, "sunDir", L.sunDir.x, L.sunDir.y, L.sunDir.z);
    setC(p, "sunCol", L.sun);
    setC(p, "fogCol", lin(L.fog), L.fogDensity);
    setV(p, "fogP", L.fogHeight, 0.12f, gTime, L.exposure);
    setC(p, "ambSky", lin(L.ambSky)); setC(p, "ambGnd", lin(L.ambGround));
    setC(p, "skyTop", lin(L.skyTop));
    setC(p, "terrB", L.terrainB, L.grass);
    setV(p, "skyP", L.clouds, gTime);
}
}   // namespace

Quality& quality() { return gQ; }
void setQualityLevel(int level) {   // 0 high, 1 medium, 2 low (what the shaders that compiled allow)
    init();
    gQ.shadows = level < 2; gQ.shadowSize = level == 0 ? 2048 : 1024;
    gQ.ssao = level == 0 && gSsao.ok;
    gQ.bloom = level < 2 && gDown.ok && gUp.ok;
}
bool available() { init(); return gOk; }
const Look& look() { return gLook; }
const Camera3D& camera() { return gCam; }
Texture2D softSprite() { init(); return gSprite; }

Col fogged(V3 p, Col c) {
    const Look& L = gLook;
    V3 d = p - V3{gCam.position.x, gCam.position.y, gCam.position.z};
    float dist = len3(d), k = L.fogHeight, y0 = std::max(gCam.position.y, 0.0f), y1 = std::max(p.y, 0.0f);
    float dens = std::fabs(y1 - y0) > 0.05f ? (std::exp(-k * y0) - std::exp(-k * y1)) / (k * (y1 - y0)) : std::exp(-k * y0);
    float f = std::clamp(1 - std::exp(-L.fogDensity * dist * dens), 0.0f, 1.0f);
    return mixc(c, L.fog, f);
}

void begin(const Camera3D& cam, const Look& look, float time) {
    init();
    gCam = cam; gLook = look; gTime = time;
    gShadowOn = false;
    gLights.clear();
    if (gOk) ensureTargets();
}

void setLights(const std::vector<Light>& lights) {
    gLights = lights;
    if (!gOk) return;
    float pos[8 * 4] = {}, col[8 * 4] = {};
    int n = std::min<int>(8, (int)lights.size());
    for (int i = 0; i < n; i++) {
        pos[i * 4] = lights[i].pos.x; pos[i * 4 + 1] = lights[i].pos.y; pos[i * 4 + 2] = lights[i].pos.z; pos[i * 4 + 3] = lights[i].radius;
        col[i * 4] = lights[i].col.r; col[i * 4 + 1] = lights[i].col.g; col[i * 4 + 2] = lights[i].col.b;
    }
    rlDrawRenderBatchActive();
    SetShaderValueV(gLit.sh, GetShaderLocation(gLit.sh, "lightPos"), pos, SHADER_UNIFORM_VEC4, 8);
    SetShaderValueV(gLit.sh, GetShaderLocation(gLit.sh, "lightCol"), col, SHADER_UNIFORM_VEC4, 8);
    setV(gLit, "lightN", (float)n);
}

void shadows(V3 focus, float span, const std::function<void()>& drawCasters) {
    if (!gOk || !gQ.shadows || gLook.sunDir.y < 0.05f) return;
    // an orthographic camera from the sun over the focus, snapped to whole texels so edges don't crawl
    float texel = span / gShadow.w;
    V3 sd = gLook.sunDir;
    V3 up = std::fabs(sd.y) > 0.98f ? V3{1, 0, 0} : V3{0, 1, 0};
    V3 right = norm3(V3{up.y * sd.z - up.z * sd.y, up.z * sd.x - up.x * sd.z, up.x * sd.y - up.y * sd.x});
    V3 upv = V3{sd.y * right.z - sd.z * right.y, sd.z * right.x - sd.x * right.z, sd.x * right.y - sd.y * right.x};
    float ru = std::round((focus.x * right.x + focus.y * right.y + focus.z * right.z) / texel) * texel;
    float uu = std::round((focus.x * upv.x + focus.y * upv.y + focus.z * upv.z) / texel) * texel;
    float fu = focus.x * sd.x + focus.y * sd.y + focus.z * sd.z;
    V3 f = right * ru + upv * uu + sd * fu;
    const float back = 400, depth = 900;
    Vector3 eye = {f.x + sd.x * back, f.y + sd.y * back, f.z + sd.z * back};
    Matrix view = MatrixLookAt(eye, {f.x, f.y, f.z}, {upv.x, upv.y, upv.z});
    Matrix proj = MatrixOrtho(-span / 2, span / 2, -span / 2, span / 2, 1, depth);
    gLightVP = MatrixMultiply(view, proj);
    gShadowTexel = 1.0f / gShadow.w;
    gShadowBias = 0.12f / (depth - 1);
    bindTarget(gShadow);
    rlClearScreenBuffers();
    rlEnableDepthTest();
    rlMatrixMode(RL_PROJECTION); rlLoadIdentity(); rlMultMatrixf(MatrixToFloat(proj));
    rlMatrixMode(RL_MODELVIEW); rlLoadIdentity(); rlMultMatrixf(MatrixToFloat(view));
    rlDisableBackfaceCulling();
    BeginShaderMode(gDepth.sh);
    drawCasters();
    EndShaderMode();
    rlDisableDepthTest();
    unbindTarget();
    gShadowOn = true;
}

void beginMain() {
    if (!gOk) {
        ClearBackground({(unsigned char)(gLook.fog.r * 255), (unsigned char)(gLook.fog.g * 255), (unsigned char)(gLook.fog.b * 255), 255});
        BeginMode3D(gCam);
        rlDisableBackfaceCulling();
        return;
    }
    bindTarget(gScene);
    Col bd = gLook.sky ? gLook.fog : gLook.backdrop;
    rlClearColor((unsigned char)(bd.r * 255), (unsigned char)(bd.g * 255), (unsigned char)(bd.b * 255), 255);
    rlClearScreenBuffers();
    // 3D, as BeginMode3D sets it up, but into our picture
    rlMatrixMode(RL_PROJECTION); rlLoadIdentity();
    float aspect = (float)gScene.w / (float)gScene.h;
    double top = RL_CULL_DISTANCE_NEAR * std::tan(gCam.fovy * 0.5 * DEG2RAD), right = top * aspect;
    rlFrustum(-right, right, -top, top, RL_CULL_DISTANCE_NEAR, RL_CULL_DISTANCE_FAR);
    rlMatrixMode(RL_MODELVIEW); rlLoadIdentity();
    rlMultMatrixf(MatrixToFloat(MatrixLookAt(gCam.position, gCam.target, gCam.up)));
    rlEnableDepthTest();
    rlDisableBackfaceCulling();
    setScene(gSky); setScene(gLit);
    if (gLook.sky) {   // the sky on a big box round the camera, behind everything
        rlDisableDepthMask();
        BeginShaderMode(gSky.sh);
        g3::reset(); g3::translate(gCam.position.x, gCam.position.y, gCam.position.z);
        g3::box(3000, 3000, 3000, {1, 1, 1});
        EndShaderMode();
        rlEnableDepthMask();
    }
    // shadows on
    float on = gShadowOn ? 1.0f : 0.0f;
    setV(gLit, "shadowP", on, gShadowTexel, gShadowBias);
    if (gShadowOn) {
        SetShaderValueMatrix(gLit.sh, GetShaderLocation(gLit.sh, "lightVP"), gLightVP);
        setTex(gLit, "shadowMap", gShadow.depth.id, 7);
    }
    BeginShaderMode(gLit.sh);
    g3::reset();
}
void lit() { if (gOk) { rlDrawRenderBatchActive(); BeginShaderMode(gLit.sh); } }
void unlit() { if (gOk) { rlDrawRenderBatchActive(); EndShaderMode(); } }

void endMain() {
    if (!gOk) { EndMode3D(); return; }
    EndShaderMode();
    rlDisableDepthTest();
    unbindTarget();
}

void post() {
    if (!gOk) return;
    int w = gScene.w, h = gScene.h;
    // occlusion
    if (gQ.ssao) {
        bindTarget(gAo);
        float tanH = std::tan(gCam.fovy * 0.5f * DEG2RAD);
        setV(gSsao, "projP", (float)RL_CULL_DISTANCE_NEAR, (float)RL_CULL_DISTANCE_FAR, tanH, (float)w / h);
        setV(gSsao, "size", (float)gAo.w, (float)gAo.h, 1.0f / gAo.w, 1.0f / gAo.h);
        setV(gSsao, "aoP", 2.2f, 2.2f);
        setTex(gSsao, "depthTex", gScene.depth.id, 5);
        fullPass(gSsao, gAo.w, gAo.h);
        unbindTarget();
    }
    // bloom: down the chain, then back up with each level added on
    if (gQ.bloom) {
        unsigned src = gScene.color.id; int sw = w, sh = h;
        for (int i = 0; i < BLOOM_LEVELS; i++) {
            bindTarget(gBloom[i]);
            setV(gDown, "texel", 1.0f / sw, 1.0f / sh);
            setV(gDown, "bloomP", i == 0 ? 1.0f : 0.0f, 0.86f);
            setTex(gDown, "srcTex", src, 4);
            fullPass(gDown, gBloom[i].w, gBloom[i].h);
            unbindTarget();
            src = gBloom[i].color.id; sw = gBloom[i].w; sh = gBloom[i].h;
        }
        for (int i = BLOOM_LEVELS - 1; i > 0; i--) {
            bindTarget(gBloom[i - 1]);
            BeginBlendMode(BLEND_ADDITIVE);
            setV(gUp, "texel", 1.0f / gBloom[i].w, 1.0f / gBloom[i].h, 1.0f / gBloom[i - 1].w, 1.0f / gBloom[i - 1].h);
            setTex(gUp, "srcTex", gBloom[i].color.id, 4);
            fullPass(gUp, gBloom[i - 1].w, gBloom[i - 1].h);
            EndBlendMode();
            unbindTarget();
        }
    }
    // to the screen
    rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
    setV(gPost, "size", (float)w, (float)h, 1.0f / w, 1.0f / h);
    setV(gPost, "postP", gQ.bloom ? gLook.bloom : 0.0f, gQ.ssao ? 1.0f : 0.0f, gLook.vignette, gLook.saturation);
    setV(gPost, "postQ", gQ.fxaa ? 1.0f : 0.0f);
    setTex(gPost, "srcTex", gScene.color.id, 4);
    setTex(gPost, "occTex", gAo.color.id, 5);
    setTex(gPost, "bloomTex", gBloom[0].color.id, 6);
    BeginBlendMode(BLEND_CUSTOM);   // (replace whatever is there)
    rlSetBlendFactors(RL_ONE, RL_ZERO, RL_FUNC_ADD);
    rlSetBlendMode(BLEND_CUSTOM);
    fullPass(gPost, GetScreenWidth(), GetScreenHeight());
    EndBlendMode();
    for (int u = 4; u <= 7; u++) { rlActiveTextureSlot(u); rlDisableTexture(); }
    rlActiveTextureSlot(0);
}
}
