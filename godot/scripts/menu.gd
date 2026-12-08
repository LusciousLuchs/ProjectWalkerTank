# The main menu, over the workshop bay with the walker turning slowly behind it.
extends Node3D

const DISCORD_URL := "https://discord.gg/nHpYEKRjdn"

var bay: Bay
var ui: Control
var shot: Node

func _ready() -> void:
	shot = preload("res://scripts/shot.gd").new()
	add_child(shot)
	bay = Bay.new()
	add_child(bay)
	bay.setup(Game.design.to_json())
	bay.rotate = not Game.has_arg("--yaw")
	bay.yaw = float(Game.arg("--yaw", "0.6"))
	bay.pitch = 0.12
	bay.side = 0.3   # (the walker stands to the right of the menu)
	var layer := CanvasLayer.new()
	add_child(layer)
	ui = Control.new()
	ui.theme = UI.theme()
	ui.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(ui)
	ui.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var centre := CenterContainer.new()
	centre.mouse_filter = Control.MOUSE_FILTER_IGNORE
	ui.add_child(centre)
	centre.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	centre.anchor_right = 0.62
	var v := VBoxContainer.new()
	v.add_theme_constant_override("separation", 12)
	centre.add_child(v)
	var title := preload("res://scripts/glow_title.gd").new()
	title.text = "PROJECT WALKER"
	title.custom_minimum_size = Vector2(620, 74)
	v.add_child(title)
	var tag := Label.new()
	tag.text = "Design the machine. Pick your side. Take the field."
	tag.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	tag.add_theme_font_size_override("font_size", 20)
	tag.add_theme_color_override("font_color", Color(0.62, 0.78, 0.86))
	v.add_child(tag)
	var gap := Control.new()
	gap.custom_minimum_size.y = 22
	v.add_child(gap)
	_button(v, "Campaign", func(): Game.go("campaign"))
	_button(v, "Sandbox", func(): Game.go("workshop"))
	_button(v, "Codex: the world", func(): Game.go("codex"))
	_button(v, "Settings", _settings)
	var dc := _button(v, "Join the OAB Discord", func(): OS.shell_open(DISCORD_URL))
	dc.tooltip_text = "OAB Foundry's community server: news, feedback, bug reports\n" + DISCORD_URL
	dc.add_theme_stylebox_override("normal", UI.style_box(Color(0.2, 0.22, 0.45), Color(0.55, 0.6, 1.0, 0.7)))
	dc.add_theme_stylebox_override("hover", UI.style_box(Color(0.3, 0.33, 0.66), Color(0.7, 0.75, 1.0)))
	_button(v, "Quit", func(): get_tree().quit())
	var ver := Label.new()
	ver.text = "Project Walker %s  -  Godot %s" % [WalkerRules.version(), Engine.get_version_info().string]
	ver.add_theme_color_override("font_color", UI.DIM)
	ver.add_theme_font_size_override("font_size", 14)
	ui.add_child(ver)
	ver.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
	ver.position = Vector2(12, ui.size.y - 30)
	ver.offset_top = -30; ver.offset_bottom = -8; ver.offset_left = 12
	if Game.has_arg("--settings"): _settings()

func _button(v: Control, text: String, cb: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(280, 48)
	b.add_theme_font_size_override("font_size", 19)
	b.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	b.pressed.connect(cb)
	v.add_child(b)
	return b

func _settings() -> void:
	var s := preload("res://scripts/settings_panel.gd").new()
	ui.add_child(s)
