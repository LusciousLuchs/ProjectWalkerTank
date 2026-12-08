// Marks on the ground (scorches, footprints): soft-edged and fading.
shader_type spatial;
render_mode cull_disabled, unshaded, blend_mix, depth_draw_never, shadows_disabled;

void fragment() {
	float r = length(UV - 0.5) * 2.0;
	ALBEDO = pow(COLOR.rgb, vec3(2.2));
	ALPHA = COLOR.a * smoothstep(1.0, 0.2, r);
}
