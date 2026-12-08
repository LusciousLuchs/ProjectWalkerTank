$input v_texcoord0, v_color0, v_normal, v_pos
// Project Walker - the world lit per pixel (render.cpp FS_LIT): a line-for-line port
#include <bgfx_shader.sh>
#include "world.sh"
uniform vec4 ambSky; uniform vec4 ambGnd; uniform vec4 skyTop; uniform vec4 terrB;
uniform vec4 shadowP; uniform mat4 lightVP;
SAMPLER2D(shadowMap, 7);
uniform vec4 lightPos[8]; uniform vec4 lightCol[8]; uniform vec4 lightN;
float shadowAt(vec3 P, vec3 N, float NdL, vec2 fc){
 if(shadowP.x<0.5) return 1.0;
 vec4 c=mul(lightVP, vec4(P+N*(0.06+0.12*(1.0-NdL)),1.0)); vec3 s=c.xyz/c.w*0.5+0.5;
 if(s.x<0.0||s.x>1.0||s.y<0.0||s.y>1.0||s.z>1.0) return 1.0;
 float litSum=0.0;
 float a0=h2(fc)*6.2831853; float ca=cos(a0); float sa=sin(a0);
 for(int i=0;i<12;i++){
  float t=(float(i)+0.5)/12.0; float ph=float(i)*2.3999632;
  vec2 o=vec2(cos(ph),sin(ph)); o=vec2(ca*o.x-sa*o.y, sa*o.x+ca*o.y)*sqrt(t)*shadowP.y*2.2;
  float d=texture2D(shadowMap,s.xy+o).x;
  litSum+= s.z-shadowP.z<=d ? 1.0 : 0.0; }
 litSum/=12.0;
 vec2 e=min(s.xy,1.0-s.xy); float edge=smoothstep(0.0,0.08,min(e.x,e.y));
 return mix(1.0,litSum,edge); }
void main(){
 const float PI=3.14159265;
 vec3 P=v_pos; vec3 N=normalize(v_normal); vec3 V=normalize(camPos.xyz-P);
 vec3 alb=pow(v_color0.xyz,vec3_splat(2.2));
 float metal=clamp(v_texcoord0.x,0.0,1.0); float rough=clamp(v_texcoord0.y,0.04,1.0);
 if(v_texcoord0.y>=1.99){
  gl_FragColor=vec4(toScreen(applyFog(alb*(0.8+1.8*(v_texcoord0.y-2.0)),P)),v_color0.w); return; }
 float dist=length(camPos.xyz-P);
 if(v_texcoord0.x<-0.5 && v_texcoord0.x>-1.5){
  vec2 q=P.xz;
  float macro=fbm(q*0.0045); float mid=fbm(q*0.035+3.1); float det=vn(q*0.8)*0.6+vn(q*2.7)*0.4;
  float nearK=1.0-smoothstep(25.0,160.0,dist);
  vec3 b=pow(terrB.xyz,vec3_splat(2.2));
  float patchy=smoothstep(0.45,0.70,macro*0.55+mid*0.55);
  alb=mix(alb,b,patchy*0.85);
  alb*=0.78+0.30*macro+0.22*(det-0.5)*nearK+0.12*(mid-0.5);
  if(terrB.w>0.5){ float g=smoothstep(0.55,0.8,vn(q*0.18+7.0)); alb=mix(alb,alb*vec3(0.85,1.05,0.75),g*0.5); }
  float e=0.18; float hx=vn(q*1.3+vec2(e,0.0))-vn(q*1.3-vec2(e,0.0)); float hz=vn(q*1.3+vec2(0.0,e))-vn(q*1.3-vec2(0.0,e));
  N=normalize(vec3(-hx*0.35*nearK,1.0,-hz*0.35*nearK));
  rough=0.95; metal=0.0;
 } else if(v_texcoord0.x<-1.5){
  float n=vn3(P*0.35)*0.55+vn3(P*1.3)*0.3+vn3(P*4.0)*0.15;
  float strata=0.5+0.5*sin(P.y*2.2+n*5.0);
  alb*=0.62+0.55*n+0.12*strata;
  vec3 g=vec3(vn3(P*1.3+vec3(0.2,0.0,0.0))-vn3(P*1.3-vec3(0.2,0.0,0.0)), vn3(P*1.3+vec3(0.0,0.2,0.0))-vn3(P*1.3-vec3(0.0,0.2,0.0)), vn3(P*1.3+vec3(0.0,0.0,0.2))-vn3(P*1.3-vec3(0.0,0.0,0.2)));
  N=normalize(N-g*0.6);
  rough=0.9; metal=0.0;
 } else {
  float grime=vn3(P*0.9)*0.5+vn3(P*3.1)*0.5;
  alb*=0.88+0.2*grime;
 }
 vec3 L=sunDir.xyz; float NdL=max(dot(N,L),0.0); float NdV=max(dot(N,V),1e-3);
 vec3 F0=mix(vec3_splat(0.04),alb,metal);
 float a=rough*rough; float a2=a*a;
 vec3 H=normalize(L+V); float NdH=max(dot(N,H),0.0); float VdH=max(dot(V,H),0.0);
 float dd=NdH*NdH*(a2-1.0)+1.0; float D=a2/(PI*dd*dd);
 vec3 F=F0+(1.0-F0)*pow(1.0-VdH,5.0);
 float k=(rough+1.0)*(rough+1.0)/8.0; float G=NdL/(NdL*(1.0-k)+k)*NdV/(NdV*(1.0-k)+k);
 vec3 spec=D*F*G/max(4.0*NdL*NdV,1e-3);
 vec3 kd=(1.0-F)*(1.0-metal);
 float sh=shadowAt(P,N,NdL,gl_FragCoord.xy);
 vec3 col=(kd*alb/PI+spec)*sunCol.xyz*NdL*sh;
 float up=N.y*0.5+0.5;
 vec3 amb=mix(ambGnd.xyz,ambSky.xyz,up);
 vec3 Fa=F0+(max(vec3_splat(1.0-rough),F0)-F0)*pow(1.0-NdV,5.0);
 vec3 R=reflect(-V,N);
 vec3 env=mix(ambGnd.xyz*0.8,mix(fogCol.xyz,skyTop.xyz,clamp(R.y*1.6,0.0,1.0)),smoothstep(-0.15,0.1,R.y));
 col+=kd*alb*amb*(0.75+0.25*sh)+Fa*env*(1.0-rough*0.7)*(0.5+0.5*sh);
 for(int i=0;i<8;i++){
  if(float(i)>=lightN.x) break;
  vec3 dl=lightPos[i].xyz-P; float l=length(dl); float r=lightPos[i].w;
  if(l<r){
   vec3 Ld=dl/l; float q=l/r; float w=1.0-q*q; float att=w*w/(1.0+16.0*q*q);
   float nl=max(dot(N,Ld),0.0); vec3 Hl=normalize(Ld+V); float nh=max(dot(N,Hl),0.0);
   float dl2=nh*nh*(a2-1.0)+1.0; float Dl=a2/(PI*dl2*dl2);
   col+=(kd*alb/PI+F0*Dl*0.25)*lightCol[i].xyz*nl*att;
  }
 }
 col=applyFog(col,P);
 gl_FragColor=vec4(toScreen(col),v_color0.w);
}
