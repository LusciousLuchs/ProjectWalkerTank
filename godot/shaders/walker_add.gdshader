// Light added on top (orbital beams, shield shimmer).
shader_type spatial;
render_mode cull_disabled, unshaded, blend_add, depth_draw_never, fog_disabled;

void fragment() {
	vec3 c = pow(COLOR.rgb, vec3(2.2));
	ALBEDO = c * max(1.0, (UV.y - 2.0) * 2.5);
}
