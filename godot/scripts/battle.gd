# A battle: the rules and the world come from WalkerBattle (C++); this sets the sky and the sun from its look, reads the
# player's controls and puts the HUD over it.
extends Node3D

var battle: WalkerBattle
var hud: Control
var shot: Node
var sens := 0.0022

func _ready() -> void:
	shot = Shot
	battle = WalkerBattle.new()
	add_child(battle)
	var cfg: Dictionary = Game.battle_config
	if cfg.is_empty() and Game.has_arg("--op"):   # (a campaign operation from the command line)
		Game.start_campaign(int(Game.arg("--faction", "0")), true, false)
		Game.start_operation(int(Game.arg("--op", "0")))
		return
	if cfg.is_empty():
		Game.command_line_battle()   # (started straight from the command line: the workshop's design)
		return
	battle.start(cfg)
	battle.fov = float(Game.arg("--fov", str(Settings.get_v("fov"))))
	Settings.changed.connect(func(): battle.fov = Settings.get_v("fov"))
	_build_world(battle.look())
	var layer := CanvasLayer.new()
	add_child(layer)
	hud = preload("res://scripts/hud.gd").new()
	hud.battle = battle
	layer.add_child(hud)
	if not cfg.get("autopilot", false): Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	var pitch := float(Game.arg("--pitch", "-1"))
	if pitch >= 0: battle.turn_camera(0, pitch - 0.3)

func _build_world(L: Dictionary) -> void:
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = L.sky_top
	sky_mat.sky_horizon_color = L.fog
	sky_mat.ground_horizon_color = L.fog
	sky_mat.ground_bottom_color = L.amb_ground
	sky_mat.sun_angle_max = 20
	var sky := Sky.new()
	sky.sky_material = sky_mat
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 0.6
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 1.0
	env.ssao_enabled = true
	env.glow_enabled = true
	env.glow_intensity = 0.8
	env.glow_bloom = 0.05
	env.fog_enabled = true
	env.fog_light_color = L.fog
	env.fog_density = float(L.fog_density) * 1.6
	env.fog_sky_affect = 0.0
	env.fog_aerial_perspective = 0.4
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.shadow_enabled = true
	sun.look_at_from_position(Vector3.ZERO, -Vector3(L.sun_dir), Vector3.UP if abs(Vector3(L.sun_dir).y) < 0.99 else Vector3.FORWARD)
	sun.light_color = L.sun
	sun.light_energy = 1.5
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 320
	add_child(sun)
	Settings.tune(env, sun)

func _process(_dt: float) -> void:
	if battle == null or battle.winner() >= 0 or battle.paused: return
	var move := float(Input.is_key_pressed(KEY_W)) - float(Input.is_key_pressed(KEY_S))
	var strafe := float(Input.is_key_pressed(KEY_A)) - float(Input.is_key_pressed(KEY_D))   # (+x is the walker's left)
	var f1 := Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) or Input.is_key_pressed(KEY_SPACE)
	var f2 := Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT)
	battle.set_controls(move, strafe, f1, f2, false, false)

func _unhandled_input(e: InputEvent) -> void:
	if battle == null: return
	if e is InputEventKey and e.pressed and not e.echo:
		if e.keycode == KEY_ESCAPE and battle.winner() < 0: set_paused(not battle.paused)
		if e.keycode == KEY_Q and not battle.paused: battle.set_controls(0, 0, false, false, true, false)
		if e.keycode == KEY_E and not battle.paused: battle.set_controls(0, 0, false, false, false, true)
	if e is InputEventMouseMotion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and not battle.paused:
		var k: float = sens * float(Settings.get_v("mouse_sens"))
		battle.turn_camera(-e.relative.x * k, e.relative.y * k * (-1.0 if Settings.get_v("invert_y") else 1.0))

func set_paused(p: bool) -> void:
	battle.paused = p
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE if p else Input.MOUSE_MODE_CAPTURED
	hud.show_pause(p)
