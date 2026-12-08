// The material every walker, unit and prop is drawn with: the game's model code (g3) puts the colour in the vertex
// colour (sRGB) and a material code in UV: u metalness, v roughness; v >= 2 glows with brightness v - 2;
// u -1 ground, -2 rock (given a little grain from where they are in the world).
shader_type spatial;
render_mode cull_disabled;

varying vec3 wpos;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) {
	float s = 0.0, a = 0.5;
	for (int i = 0; i < 4; i++) { s += a * noise(p); p *= 2.03; a *= 0.5; }
	return s;
}

void fragment() {
	vec3 c = pow(COLOR.rgb, vec3(2.2));
	if (UV.y >= 1.99) {
		ALBEDO = vec3(0.0);
		EMISSION = c * (UV.y - 2.0) * 2.5;
		ROUGHNESS = 1.0;
	} else if (UV.x < -1.5) {          // rock: streaks and grain
		float n = fbm(wpos.xz * 0.35 + wpos.y * 0.6);
		ALBEDO = c * (0.72 + 0.5 * n);
		ROUGHNESS = 0.9;
	} else if (UV.x < -0.5) {          // ground: patches at two scales
		float big = fbm(wpos.xz * 0.012), fine = fbm(wpos.xz * 0.35);
		ALBEDO = c * (0.78 + 0.32 * big + 0.14 * fine);
		ROUGHNESS = 0.95;
	} else {
		ALBEDO = c;
		METALLIC = UV.x;
		ROUGHNESS = clamp(UV.y, 0.05, 1.0);
	}
}
