# The settings window (from the menu and the pause menu): display, graphics, sound, interface, battle camera.
extends CenterContainer

signal closed

const RES := [[1280, 720], [1440, 810], [1600, 900], [1920, 1080], [2560, 1440], [3440, 1440], [3840, 2160]]
const CAPS := [30, 60, 120, 144, 165, 240, 0]
const SCALES := [0.0, 0.75, 0.9, 1.0, 1.15, 1.25, 1.5, 1.75, 2.0]

var box: VBoxContainer

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	var shade := ColorRect.new()
	shade.color = Color(0, 0, 0, 0.55)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(shade)
	shade.top_level = false
	var p := PanelContainer.new()
	p.custom_minimum_size = Vector2(640, 0)
	add_child(p)
	var outer := VBoxContainer.new()
	p.add_child(outer)
	var t := Label.new()
	t.text = "SETTINGS"
	t.add_theme_font_override("font", UI.title_font())
	t.add_theme_font_size_override("font_size", 20)
	t.add_theme_color_override("font_color", UI.CYAN)
	outer.add_child(t)
	var sc := ScrollContainer.new()
	sc.custom_minimum_size = Vector2(620, min(560, get_viewport_rect().size.y - 180))
	sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	outer.add_child(sc)
	box = VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 6)
	sc.add_child(box)
	outer.add_child(HSeparator.new())
	var row := HBoxContainer.new()
	var d := Button.new()
	d.text = "Defaults"
	d.tooltip_text = "Everything back as it was, except the window."
	d.custom_minimum_size = Vector2(140, 36)
	d.pressed.connect(func(): Settings.defaults(); _fill())
	row.add_child(d)
	var gap := Control.new()
	gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(gap)
	var done := Button.new()
	done.text = "Done"
	done.custom_minimum_size = Vector2(160, 36)
	done.pressed.connect(func(): closed.emit(); queue_free())
	row.add_child(done)
	outer.add_child(row)
	_fill()

func _title(t: String) -> void:
	var l := Label.new()
	l.text = t
	l.add_theme_font_override("font", UI.title_font())
	l.add_theme_font_size_override("font_size", 14)
	l.add_theme_color_override("font_color", UI.CYAN)
	box.add_child(l)

func _row(label: String, c: Control) -> void:
	var h := HBoxContainer.new()
	var l := Label.new()
	l.text = label
	l.custom_minimum_size.x = 230
	h.add_child(l)
	c.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	h.add_child(c)
	box.add_child(h)

func _choice(label: String, items: Array, sel: int, cb: Callable) -> void:
	var o := OptionButton.new()
	for it in items: o.add_item(it)
	o.selected = sel
	o.item_selected.connect(cb)
	_row(label, o)

func _tick(label: String, key: String) -> void:
	var c := CheckBox.new()
	c.button_pressed = Settings.get_v(key)
	c.toggled.connect(func(on): Settings.set_v(key, on))
	_row(label, c)

func _slide(label: String, key: String, lo: float, hi: float, step: float, fmt: String, mul := 1.0) -> void:
	var h := HBoxContainer.new()
	var s := HSlider.new()
	s.min_value = lo; s.max_value = hi; s.step = step
	s.value = float(Settings.get_v(key)) * mul
	s.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	s.custom_minimum_size.y = 24
	var n := Label.new()
	n.custom_minimum_size.x = 90
	n.text = fmt % s.value
	s.value_changed.connect(func(x): n.text = fmt % x; Settings.set_v(key, x / mul))
	h.add_child(s); h.add_child(n)
	_row(label, h)

func _note(t: String) -> void:
	var l := Label.new()
	l.text = t
	l.add_theme_color_override("font_color", UI.DIM)
	l.add_theme_font_size_override("font_size", 14)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(l)

func _fill() -> void:
	for c in box.get_children(): c.queue_free()
	_title("DISPLAY")
	_choice("Window", ["In a window", "Borderless full screen", "Full screen"], Settings.get_v("window_mode"), func(i): Settings.set_v("window_mode", i); _fill())
	if int(Settings.get_v("window_mode")) == 0:
		var names := []
		var sel := 0
		var scr := DisplayServer.screen_get_size()
		var list := []
		for r in RES:
			if r[0] <= scr.x and r[1] <= scr.y: list.append(r)
		list.append([scr.x, scr.y])
		for i in list.size():
			names.append("%d x %d%s" % [list[i][0], list[i][1], " (the whole screen)" if i == list.size() - 1 else ""])
			if list[i][0] == int(Settings.get_v("res_w")) and list[i][1] == int(Settings.get_v("res_h")): sel = i
		_choice("Window size", names, sel, func(i): Settings.v.res_w = list[i][0]; Settings.set_v("res_h", list[i][1]))
	_tick("Vertical sync", "vsync")
	var caps := []
	var csel := 0
	for i in CAPS.size():
		caps.append("No limit" if CAPS[i] == 0 else "%d per second" % CAPS[i])
		if CAPS[i] == int(Settings.get_v("fps_cap")): csel = i
	_choice("Frame rate limit", caps, csel, func(i): Settings.set_v("fps_cap", CAPS[i]))
	_title("GRAPHICS")
	_choice("Quality", ["High", "Medium (no ambient occlusion or reflections)", "Low (no shadows or glow)"], Settings.get_v("quality"), func(i): Settings.set_v("quality", i))
	_note("Quality applies from the next screen you open.")
	_tick("Show the frame rate", "show_fps")
	_title("SOUND")
	_slide("Master volume", "vol_master", 0, 100, 1, "%d%%", 100)
	_slide("Effects", "vol_sfx", 0, 100, 1, "%d%%", 100)
	_slide("Interface sounds", "vol_ui", 0, 100, 1, "%d%%", 100)
	_title("INTERFACE")
	var sn := []
	var ssel := 0
	for i in SCALES.size():
		sn.append("Automatic" if SCALES[i] == 0 else "%d%%" % int(SCALES[i] * 100))
		if is_equal_approx(SCALES[i], float(Settings.get_v("ui_scale"))): ssel = i
	_choice("Interface size", sn, ssel, func(i): Settings.set_v("ui_scale", SCALES[i]))
	_note("Automatic grows the interface with the window.")
	_title("BATTLE CAMERA")
	_slide("Mouse sensitivity", "mouse_sens", 0.2, 4.0, 0.05, "%.2f")
	_tick("Invert mouse up and down", "invert_y")
	_slide("Field of view", "fov", 40, 90, 1, "%d degrees")
	_note("Saved in " + ProjectSettings.globalize_path(Settings.FILE))
