// See-through g3 drawing (fires on the ground, strike warnings): the walker material's glow, blended.
shader_type spatial;
render_mode cull_disabled, unshaded, blend_mix, depth_draw_never;

void fragment() {
	vec3 c = pow(COLOR.rgb, vec3(2.2));
	ALBEDO = c * max(1.0, (UV.y - 2.0) * 2.5);
	ALPHA = COLOR.a;
}
