# The player's settings (an autoload: `Settings`), kept in settings.cfg in the game's user folder. Screenshot runs
# (`--shot`) use the defaults and save nothing.
extends Node

signal changed

const DEFAULTS := {
	"window_mode": 1,       # 0 in a window, 1 borderless full screen, 2 full screen
	"res_w": 1600, "res_h": 900,
	"vsync": true, "fps_cap": 0,
	"quality": 0,           # 0 high, 1 medium (no ambient occlusion or reflections), 2 low (no shadows or glow)
	"show_fps": false,
	"vol_master": 0.8, "vol_ui": 0.7, "vol_sfx": 0.9,
	"ui_scale": 0.0,        # 0 automatic (the layout grows with the window), else a fixed share
	"mouse_sens": 1.0, "invert_y": false, "fov": 55.0,
}
const FILE := "user://settings.cfg"

var v := {}
var shot := false
var fps_label: Label

func _ready() -> void:
	v = DEFAULTS.duplicate()
	shot = OS.get_cmdline_user_args().has("--shot")
	if not shot:
		var cf := ConfigFile.new()
		if cf.load(FILE) == OK:
			for k in DEFAULTS: v[k] = cf.get_value("settings", k, DEFAULTS[k])
		apply_display()
	apply_rest()
	var layer := CanvasLayer.new()
	layer.layer = 100
	add_child(layer)
	fps_label = Label.new()
	fps_label.position = Vector2(8, 4)
	fps_label.add_theme_color_override("font_color", Color(0.6, 0.95, 0.7))
	layer.add_child(fps_label)

func _process(_dt: float) -> void:
	fps_label.visible = v.show_fps
	if v.show_fps: fps_label.text = "%d fps" % Engine.get_frames_per_second()

func get_v(k: String):
	return v[k]

func set_v(k: String, x) -> void:
	v[k] = x
	if k in ["window_mode", "res_w", "res_h"]: apply_display()
	else: apply_rest()
	save()
	changed.emit()

func save() -> void:
	if shot: return
	var cf := ConfigFile.new()
	for k in v: cf.set_value("settings", k, v[k])
	cf.save(FILE)

func defaults() -> void:
	var keep := {"window_mode": v.window_mode, "res_w": v.res_w, "res_h": v.res_h}
	v = DEFAULTS.duplicate()
	v.merge(keep, true)
	apply_rest()
	save()
	changed.emit()

func apply_display() -> void:
	match int(v.window_mode):
		0:
			DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED)
			var scr := DisplayServer.screen_get_size()
			var sz := Vector2i(mini(v.res_w, scr.x), mini(v.res_h, scr.y))
			DisplayServer.window_set_size(sz)
			DisplayServer.window_set_position(DisplayServer.screen_get_position() + (scr - sz) / 2)
		1: DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN)
		2: DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_EXCLUSIVE_FULLSCREEN)

func apply_rest() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED if v.vsync else DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = int(v.fps_cap)
	var root := get_tree().root
	root.content_scale_factor = float(v.ui_scale) if float(v.ui_scale) > 0 else 1.0
	root.msaa_3d = Viewport.MSAA_2X if int(v.quality) < 2 else Viewport.MSAA_DISABLED
	AudioServer.set_bus_volume_db(0, linear_to_db(maxf(0.0001, float(v.vol_master))))

# the scenes' look follows the quality setting
func tune(env: Environment, sun: Light3D = null) -> void:
	var q := int(v.quality)
	env.ssao_enabled = env.ssao_enabled and q == 0
	env.ssr_enabled = env.ssr_enabled and q == 0
	env.glow_enabled = env.glow_enabled and q < 2
	if sun: sun.shadow_enabled = sun.shadow_enabled and q < 2

func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventKey and e.pressed and not e.echo and e.keycode == KEY_F11:   # F11: full screen or a window
		set_v("window_mode", 0 if int(v.window_mode) != 0 else 1)
