// The material every walker, unit and prop is drawn with: the game's model code (g3) puts the colour in the vertex
// colour (sRGB) and a material code in UV: u metalness, v roughness; v >= 2 glows with brightness v - 2;
// u -1 ground, -2 rock.
shader_type spatial;
render_mode cull_disabled;

void fragment() {
	vec3 c = pow(COLOR.rgb, vec3(2.2));
	if (UV.y >= 1.99) {
		ALBEDO = vec3(0.0);
		EMISSION = c * (UV.y - 2.0) * 2.5;
		ROUGHNESS = 1.0;
	} else if (UV.x < -0.5) {
		ALBEDO = c;
		ROUGHNESS = 0.95;
	} else {
		ALBEDO = c;
		METALLIC = UV.x;
		ROUGHNESS = clamp(UV.y, 0.05, 1.0);
	}
}
