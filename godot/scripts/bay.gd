# The workshop bay: a concrete hall with lane lines, pillars and strip lights, the walker on its treadmill in the
# middle and an orbiting camera (drag to turn, wheel to zoom). The workshop and the main menu stand in it.
class_name Bay
extends Node3D

const WALKER_MAT := preload("res://shaders/walker.gdshader")

var mech: WalkerMech
var cam: Camera3D
var yaw := 0.6
var pitch := 0.22
var dist := 0.0
var rotate := true
var side := 0.0        # frame the walker this far to the right of the screen's middle (a share of the distance)

func setup(design_json: String) -> void:
	mech = WalkerMech.new()
	var mat := ShaderMaterial.new()
	mat.shader = WALKER_MAT
	mech.material_override = mat
	mech.design_json = design_json
	add_child(mech)
	_build_bay()
	cam = Camera3D.new()
	cam.fov = 38
	add_child(cam)
	cam.make_current()
	reframe()

func reframe() -> void:
	dist = mech.height() * 3.0 + 6.0

func _build_bay() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.035, 0.045, 0.06)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.46, 0.52, 0.62)
	env.ambient_light_energy = 0.4
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 1.1
	env.ssao_enabled = true
	env.ssao_intensity = 1.6
	env.ssr_enabled = true
	env.glow_enabled = true
	env.glow_intensity = 0.7
	env.glow_bloom = 0.08
	env.fog_enabled = true
	env.fog_light_color = Color(0.035, 0.045, 0.06)
	env.fog_density = 0.006
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var h: float = mech.height() if mech else 8.0
	var span: float = max(40.0, h * 5.0)
	var roof: float = h * 2.2 + 10.0
	var px: float = max(span * 0.62, h * 6.0 + 5.0)   # pillars beyond the furthest the camera zooms out
	# the floor: sealed concrete with painted lane lines and hazard edging
	var floor_mat := StandardMaterial3D.new()
	floor_mat.albedo_color = Color(0.21, 0.22, 0.23)
	floor_mat.roughness = 0.55
	_box(Vector3(0, -0.05, 0), Vector3(600, 0.1, 600), floor_mat)
	var yellow := _mat(Color(0.85, 0.68, 0.18), 0.0, 0.7)
	var black := _mat(Color(0.08, 0.08, 0.08), 0.0, 0.7)
	for sd in [-1.0, 1.0]:
		_box(Vector3(sd * span * 0.32, 0.01, 0), Vector3(0.5, 0.02, 600), yellow)
		for i in range(-25, 26):
			var m := _box(Vector3(sd * (span * 0.32 + 1.0), 0.015, i * 12.0), Vector3(0.6, 0.02, 2.2), black)
			m.rotation.y = 0.6
	# pillars, roof beams and a strip light under each beam, every 24 m
	var steel := _mat(Color(0.22, 0.24, 0.27), 0.55, 0.45)
	var hazard := _mat(Color(0.75, 0.58, 0.12), 0.0, 0.6)
	var beam := _mat(Color(0.2, 0.22, 0.25), 0.55, 0.45)
	var strip := StandardMaterial3D.new()
	strip.albedo_color = Color(0, 0, 0)
	strip.emission_enabled = true
	strip.emission = Color(0.85, 0.92, 1.0)
	strip.emission_energy_multiplier = 4.0
	for i in range(-6, 7):
		var z := i * 24.0
		for sd in [-1.0, 1.0]:
			_box(Vector3(sd * px, roof * 0.5, z), Vector3(1.6, roof, 1.6), steel)
			_box(Vector3(sd * px, 1.2, z), Vector3(2.4, 2.4, 2.4), hazard)
		_box(Vector3(0, roof, z), Vector3(px * 2.1, 1.2, 1.0), beam)
		_box(Vector3(0, roof - 0.7, z), Vector3(span * 0.5, 0.15, 0.4), strip)
	# light: a key from high in front, the roof strips over the walker, a warm lamp low at the side
	var key := DirectionalLight3D.new()
	key.look_at_from_position(Vector3.ZERO, -Vector3(-0.35, 0.85, 0.45), Vector3.UP)
	key.light_energy = 1.1
	key.light_color = Color(1.0, 0.98, 0.94)
	key.shadow_enabled = true
	key.directional_shadow_max_distance = max(60.0, h * 8.0)
	add_child(key)
	Settings.tune(env, key)
	for z in [10.0, -14.0]:
		var o := OmniLight3D.new()
		o.position = Vector3(0, roof - 2.0, z)
		o.omni_range = roof * 2.5
		o.light_energy = 0.9
		o.light_color = Color(0.85, 0.92, 1.0)
		add_child(o)
	var fill := OmniLight3D.new()
	fill.position = Vector3(-span * 0.4, 2.5, 12)
	fill.omni_range = 30
	fill.light_energy = 2.0
	fill.light_color = Color(1.0, 0.6, 0.2)
	add_child(fill)

func _mat(c: Color, metal: float, rough: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.metallic = metal
	m.roughness = rough
	return m

func _box(at: Vector3, size: Vector3, mat: Material) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	m.mesh = b
	m.material_override = mat
	m.position = at
	add_child(m)
	return m

func _process(dt: float) -> void:
	if rotate and not Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT): yaw += dt * 0.25
	var target := Vector3(0, mech.height() * 0.42, 0)
	dist = clampf(dist, mech.height() * 1.2, mech.height() * 6.0)
	cam.position = target + Vector3(sin(yaw) * cos(pitch), sin(pitch), cos(yaw) * cos(pitch)) * dist
	cam.look_at(target)
	cam.h_offset = -side * dist

func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventMouseMotion and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT):
		yaw -= e.relative.x * 0.006
		pitch = clamp(pitch + e.relative.y * 0.005, -0.1, 1.2)
	if e is InputEventMouseButton and e.pressed:
		if e.button_index == MOUSE_BUTTON_WHEEL_UP: dist *= 0.92
		if e.button_index == MOUSE_BUTTON_WHEEL_DOWN: dist *= 1.08
