// Glowing sprites added on (muzzle flashes, explosions, sparks): bright enough to bloom.
shader_type spatial;
render_mode cull_disabled, unshaded, blend_add, depth_draw_never, shadows_disabled, fog_disabled;

void fragment() {
	float r = length(UV - 0.5) * 2.0;
	float soft = smoothstep(1.0, 0.0, r);
	ALBEDO = pow(COLOR.rgb, vec3(2.2)) * COLOR.a * soft * soft * 1.2;
}
