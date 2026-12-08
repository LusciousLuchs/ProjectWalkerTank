// Project Walker - shared by the lit and sky shaders (render.cpp COMMON): noise, fog, tone mapping
uniform vec4 camPos; uniform vec4 sunDir; uniform vec4 sunCol; uniform vec4 fogCol; uniform vec4 fogP;
float h2(vec2 p){ vec3 q=fract(vec3(p.x,p.y,p.x)*0.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
float vn(vec2 p){ vec2 i=floor(p); vec2 f=fract(p); vec2 u=f*f*(3.0-2.0*f);
 return mix(mix(h2(i),h2(i+vec2(1.0,0.0)),u.x), mix(h2(i+vec2(0.0,1.0)),h2(i+vec2(1.0,1.0)),u.x), u.y); }
float fbm(vec2 p){ float s=0.0; float a=0.5; for(int i=0;i<5;i++){ s+=a*vn(p); p=p*2.03+vec2(1.7,9.2); a*=0.5; } return s; }
float h3(vec3 p){ p=fract(p*0.1031); p+=dot(p,p.zyx+31.32); return fract((p.x+p.y)*p.z); }
float vn3(vec3 p){ vec3 i=floor(p); vec3 f=fract(p); vec3 u=f*f*(3.0-2.0*f);
 float a=mix(mix(h3(i),h3(i+vec3(1.0,0.0,0.0)),u.x), mix(h3(i+vec3(0.0,1.0,0.0)),h3(i+vec3(1.0,1.0,0.0)),u.x), u.y);
 float b=mix(mix(h3(i+vec3(0.0,0.0,1.0)),h3(i+vec3(1.0,0.0,1.0)),u.x), mix(h3(i+vec3(0.0,1.0,1.0)),h3(i+vec3(1.0,1.0,1.0)),u.x), u.y);
 return mix(a,b,u.z); }
vec3 applyFog(vec3 col, vec3 P){
 vec3 d=P-camPos.xyz; float dist=length(d); vec3 v=d/max(dist,1e-4);
 float y0=max(camPos.y,0.0); float y1=max(P.y,0.0); float k=fogP.x;
 float dens = abs(y1-y0)>0.05 ? (exp(-k*y0)-exp(-k*y1))/(k*(y1-y0)) : exp(-k*y0);
 float f=1.0-exp(-fogCol.w*dist*dens);
 vec3 fc=fogCol.xyz+sunCol.xyz*fogP.y*pow(max(dot(v,sunDir.xyz),0.0),8.0);
 return mix(col,fc,clamp(f,0.0,1.0)); }
vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }
vec3 toScreen(vec3 c){ return pow(aces(c*fogP.w), vec3_splat(1.0/2.2)); }
