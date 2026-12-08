$input v_texcoord0, v_color0, v_normal, v_pos
// Project Walker - the sky (render.cpp FS_SKY)
#include <bgfx_shader.sh>
#include "world.sh"
uniform vec4 skyTop; uniform vec4 ambGnd; uniform vec4 skyP;
void main(){
 vec3 d=normalize(v_pos-camPos.xyz); float h=d.y;
 vec3 hor=fogCol.xyz;
 vec3 col=mix(hor,skyTop.xyz,pow(clamp(h,0.0,1.0),0.55));
 col=mix(col,mix(hor,ambGnd.xyz*0.5,0.35),smoothstep(0.0,-0.25,h));
 float sd=max(dot(d,sunDir.xyz),0.0);
 col+=sunCol.xyz*(0.04*pow(sd,6.0)+0.12*pow(sd,64.0));
 if(h>0.0 && skyP.x>0.0){
  vec2 p=d.xz/(h+0.06)*0.9+vec2(skyP.y*0.004,skyP.y*0.0015);
  float n=fbm(p*0.6)+0.35*fbm(p*2.3+5.0);
  float c=smoothstep(1.05-skyP.x*0.75,1.35-skyP.x*0.6,n);
  float lightK=0.65+0.45*pow(sd,3.0)+0.25*(fbm(p*0.6+vec2(0.05,0.03))-n+0.2);
  vec3 cc=mix(hor*0.9,vec3_splat(1.0),0.55)*lightK*(0.8+0.4*sunCol.x/3.0);
  col=mix(col,cc,c*smoothstep(0.0,0.18,h)*0.92);
 }
 col+=sunCol.xyz*6.0*smoothstep(0.99955,0.99985,sd);
 gl_FragColor=vec4(toScreen(col),1.0);
}
