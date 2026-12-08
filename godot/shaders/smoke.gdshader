// Soft round smoke sprites, lit a little from above, fogged with the scene.
shader_type spatial;
render_mode cull_disabled, unshaded, blend_mix, depth_draw_never, shadows_disabled;

void fragment() {
	float r = length(UV - 0.5) * 2.0;
	float soft = smoothstep(1.0, 0.0, r);
	ALBEDO = pow(COLOR.rgb, vec3(2.2)) * (0.85 - 0.35 * UV.y);
	ALPHA = COLOR.a * soft * soft * 0.6;
}
