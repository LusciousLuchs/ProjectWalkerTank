$input v_texcoord0, v_color0
// Project Walker - ambient occlusion from the depth picture, half size (render.cpp FS_SSAO)
#include <bgfx_shader.sh>
SAMPLER2D(depthTex, 1);
uniform vec4 projP; uniform vec4 size; uniform vec4 aoP;
float linZ(vec2 uv){ float d=texture2D(depthTex,uv).x*2.0-1.0; return 2.0*projP.x*projP.y/(projP.y+projP.x-d*(projP.y-projP.x)); }
vec3 viewPos(vec2 uv){ float z=linZ(uv); vec2 n=uv*2.0-1.0; return vec3(n.x*projP.z*projP.w*z, n.y*projP.z*z, -z); }
void main(){
 vec2 uv=gl_FragCoord.xy*size.zw;
 if(texture2D(depthTex,uv).x>=0.99999){ gl_FragColor=vec4_splat(1.0); return; }
 vec3 P=viewPos(uv);
 vec2 px=size.zw*2.0;
 vec3 Pr=viewPos(uv+vec2(px.x,0.0)); vec3 Pl=viewPos(uv-vec2(px.x,0.0)); vec3 Pu=viewPos(uv+vec2(0.0,px.y)); vec3 Pd=viewPos(uv-vec2(0.0,px.y));
 vec3 dx=abs(Pr.z-P.z)<abs(P.z-Pl.z)?Pr-P:P-Pl; vec3 dy=abs(Pu.z-P.z)<abs(P.z-Pd.z)?Pu-P:P-Pd;
 vec3 N=normalize(cross(dx,dy)); if(dot(N,P)>0.0) N=-N;
 vec3 T=normalize(cross(N,abs(N.y)<0.95?vec3(0.0,1.0,0.0):vec3(1.0,0.0,0.0))); vec3 B=cross(N,T);
 vec2 ip=mod(floor(gl_FragCoord.xy),4.0);
 float rot=((ip.x*4.0+ip.y)*7.0+0.5)/16.0*6.2831853;
 float R=aoP.x; float occ=0.0;
 for(int i=0;i<12;i++){
  float t=(float(i)+0.5)/12.0; float r=sqrt(t); float ph=float(i)*2.3999632+rot;
  vec3 s=vec3(r*cos(ph),r*sin(ph),sqrt(1.0-t))*R*mix(0.2,1.0,t);
  vec3 Q=P+T*s.x+B*s.y+N*s.z;
  vec2 q=vec2(Q.x/(-Q.z*projP.z*projP.w),Q.y/(-Q.z*projP.z))*0.5+0.5;
  if(q.x>=0.0 && q.x<=1.0 && q.y>=0.0 && q.y<=1.0){
   vec3 v=viewPos(q)-P; float L=length(v);
   if(L>=1e-4) occ+=max(0.0,dot(v/L,N)-0.1)*(1.0-smoothstep(0.5,1.0,L/R));
  }
 }
 float fade=1.0-smoothstep(60.0,160.0,-P.z);
 float ao=clamp(1.0-occ/12.0*aoP.y*fade,0.0,1.0);
 gl_FragColor=vec4(ao,ao,ao,1.0);
}
