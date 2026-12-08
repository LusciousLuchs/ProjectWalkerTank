# Project Walker (Godot): the workshop. The walker on its treadmill in the bay, the design tabs on the left, the
# status on the right, Deploy at the top.
extends Node3D

const WALKER_MAT := preload("res://shaders/walker.gdshader")
const ARMOR_NAMES := ["Light plating", "Standard plating", "Heavy plating", "Bulwark plating"]
const ARMOR_MM := [25, 45, 70, 100]
const REACTOR_NAMES := ["Compact reactor", "Standard reactor", "Overdriven reactor"]
const HULLS := ["Angular", "Rounded", "Slab", "Wedge"]
const COCKPITS := ["Visor", "Bubble canopy", "Slit", "Twin eyes"]
const LEGSTYLES := ["Digitigrade", "Hydraulic pillars", "Spindly"]
const PATTERNS := ["Solid", "Two-tone belt", "Racing stripes", "Camouflage", "Hazard trim"]
const EMBLEMS := ["None", "Star", "Crescent", "Hexagon", "Chevrons", "Ring"]
const DETAILS := ["Side skirts", "Shoulder armour", "Antennae", "Exhaust stacks", "Sensor mast", "Vent slats", "Toes", "Spikes", "Floodlights", "Cockpit cage"]
const SIZE_TAG := ["S", "M", "L"]

var mech: WalkerMech
var cam: Camera3D
var yaw := 0.6
var pitch := 0.22
var dist := 0.0
var shot: Node
var rotate := true
var design: WalkerDesign
var ui: Control
var tabs: TabContainer
var status: Control
var deploy_box: Control
var message := ""

func _ready() -> void:
	shot = preload("res://scripts/shot.gd").new()
	add_child(shot)
	design = Game.design
	mech = WalkerMech.new()
	var mat := ShaderMaterial.new()
	mat.shader = WALKER_MAT
	mech.material_override = mat
	mech.design_json = design.to_json()
	add_child(mech)
	_build_bay()
	cam = Camera3D.new()
	cam.fov = 38
	add_child(cam)
	dist = mech.height() * 3.0 + 6.0
	yaw = float(shot.arg("--yaw", str(yaw)))
	pitch = float(shot.arg("--pitch", str(pitch)))
	mech.walking = shot.arg("--still", "") == ""
	rotate = shot.arg("--yaw", "") == ""
	_build_ui()
	var t := int(shot.arg("--tab", "0"))
	tabs.current_tab = t
	if Game.has_arg("--deploy"): _open_deploy()

# ---------------------------------------------------------------- the screen
func _build_ui() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	ui = Control.new()
	ui.theme = UI.theme()
	ui.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(ui)
	ui.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	# the top strip
	var top := HBoxContainer.new()
	top.add_theme_constant_override("separation", 10)
	top.position = Vector2(12, 8)
	ui.add_child(top)
	var fight := Label.new()
	fight.text = "Fight as"
	fight.add_theme_color_override("font_color", UI.DIM)
	top.add_child(fight)
	var fac := OptionButton.new()
	fac.custom_minimum_size.x = 290
	var i := 0
	for f in WalkerRules.factions():
		fac.add_item(f.name, i)
		fac.set_item_tooltip(i, "%s: %s" % [f.trait, f.trait_desc])
		i += 1
	fac.selected = int(design.get_field("faction"))
	fac.tooltip_text = "Optional: whose colours and battle trait your walker has. Every part is open in the sandbox either way."
	fac.item_selected.connect(func(k):
		Game.sandbox_faction = k
		design.apply_livery(k)
		changed())
	top.add_child(fac)
	var walk := CheckBox.new()
	walk.text = "Walk"
	walk.button_pressed = mech.walking
	walk.toggled.connect(func(on): mech.walking = on)
	top.add_child(walk)
	var rot := CheckBox.new()
	rot.text = "Rotate"
	rot.button_pressed = rotate
	rot.toggled.connect(func(on): rotate = on)
	top.add_child(rot)
	var dep := Button.new()
	dep.text = "DEPLOY  >"
	dep.custom_minimum_size = Vector2(230, 34)
	dep.add_theme_stylebox_override("normal", UI.style_box(Color(0.55, 0.2, 0.12), Color(1, 0.55, 0.35, 0.8)))
	dep.add_theme_stylebox_override("hover", UI.style_box(Color(0.7, 0.28, 0.16), Color(1, 0.7, 0.5)))
	dep.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	dep.position = Vector2(-250, 8)
	dep.pressed.connect(_open_deploy)
	ui.add_child(dep)
	dep.set_anchor(SIDE_LEFT, 1.0)
	dep.offset_left = -250
	dep.offset_right = -20
	# the design tabs
	var left := _panel("Workshop")
	left.set_anchors_and_offsets_preset(Control.PRESET_LEFT_WIDE)
	left.offset_left = 10; left.offset_top = 52; left.offset_right = 390; left.offset_bottom = -10
	tabs = TabContainer.new()
	tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	left.get_child(0).add_child(tabs)
	for t in ["Chassis", "Hull", "Arms", "Systems", "Look", "Files"]:
		var sc := ScrollContainer.new()
		sc.name = t
		sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
		var v := VBoxContainer.new()
		v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		v.add_theme_constant_override("separation", 6)
		sc.add_child(v)
		tabs.add_child(sc)
	tabs.tab_changed.connect(func(_t): _fill_tab())
	# the status
	var right := _panel("Status")
	right.set_anchors_and_offsets_preset(Control.PRESET_RIGHT_WIDE)
	right.offset_left = -340; right.offset_top = 52; right.offset_right = -10; right.offset_bottom = -10
	status = preload("res://scripts/status.gd").new()
	status.size_flags_vertical = Control.SIZE_EXPAND_FILL
	right.get_child(0).add_child(status)
	changed()

# a glass panel with a title row; its VBox is child 0
func _panel(title: String) -> PanelContainer:
	var p := PanelContainer.new()
	var v := VBoxContainer.new()
	v.add_theme_constant_override("separation", 8)
	p.add_child(v)
	var t := Label.new()
	t.text = title
	t.add_theme_font_override("font", UI.title_font())
	t.add_theme_font_size_override("font_size", 15)
	t.add_theme_color_override("font_color", UI.CYAN)
	v.add_child(t)
	ui.add_child(p)
	return p

# after any change to the design: the walker, the status and the open tab follow
func changed() -> void:
	mech.design_json = design.to_json()
	status.show_design(design)
	_fill_tab()

func _tab_box() -> VBoxContainer:
	var v: VBoxContainer = tabs.get_current_tab_control().get_child(0)
	for c in v.get_children(): c.queue_free()
	return v

func _title(v: Control, t: String) -> void:
	var l := Label.new()
	l.text = t
	l.add_theme_font_override("font", UI.title_font())
	l.add_theme_font_size_override("font_size", 14)
	l.add_theme_color_override("font_color", UI.CYAN)
	v.add_child(l)

func _note(v: Control, t: String, col := UI.DIM) -> Label:
	var l := Label.new()
	l.text = t
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size.x = 330
	l.add_theme_color_override("font_color", col)
	l.add_theme_font_size_override("font_size", 15)
	v.add_child(l)
	return l

func _row(v: Control, sel: bool, text: String, info: String, cb: Callable, enabled := true) -> void:
	var h := HBoxContainer.new()
	var b := Button.new()
	b.text = text
	b.toggle_mode = true
	b.button_pressed = sel
	b.disabled = not enabled
	b.custom_minimum_size = Vector2(130, 30)
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.pressed.connect(cb)
	h.add_child(b)
	var l := Label.new()
	l.text = info
	l.add_theme_color_override("font_color", UI.DIM)
	l.add_theme_font_size_override("font_size", 14)
	h.add_child(l)
	v.add_child(h)

func _option(v: Control, label: String, items: Array, sel: int, cb: Callable) -> void:
	var h := HBoxContainer.new()
	var o := OptionButton.new()
	for it in items: o.add_item(it)
	o.selected = sel
	o.custom_minimum_size.x = 220
	o.item_selected.connect(cb)
	h.add_child(o)
	var l := Label.new()
	l.text = label
	h.add_child(l)
	v.add_child(h)

func _fill_tab() -> void:
	match tabs.current_tab:
		0: _tab_chassis()
		1: _tab_hull()
		2: _tab_arms()
		3: _tab_systems()
		4: _tab_look()
		5: _tab_files()

func _tab_chassis() -> void:
	var v := _tab_box()
	var leg: int = design.get_field("leg_type")
	var sz: int = design.get_field("size")
	_title(v, "Legs")
	var legs := WalkerRules.legs()
	for i in legs.size():
		var L: Dictionary = legs[i]
		_row(v, i == leg, "%d  %s" % [L.legs, L.name], "speed %.2f  load %.2f  aim %.2f" % [L.speed, L.load, L.stability],
			func(): design.set_frame(i, sz); _frame_changed())
	_note(v, legs[leg].desc)
	_title(v, "Size")
	var sizes := WalkerRules.sizes(leg)
	for i in sizes.size():
		var S: Dictionary = sizes[i]
		_row(v, i == sz, S.name, "%d t   %d hardpoints" % [S.mass, S.hardpoints], func(): design.set_frame(leg, i); _frame_changed())
	_note(v, sizes[sz].desc)
	var f := design.frame()
	_title(v, f.name)
	_note(v, "Bare frame %d t, legs rated for %d t\nTop speed %.1f m/s   Turn %d deg/s\nArmour %d   Structure %d   Reactor %d MW\n%d hardpoints   Height %.1f m" % [f.mass, f.max_mass, f.speed, f.turn, f.armor, f.structure, f.power, f.hardpoints, f.height], UI.TEXT)
	_note(v, "Changing the frame keeps the weapons that still fit.")

func _frame_changed() -> void:
	dist = mech.height() * 3.0 + 6.0
	changed()
	dist = mech.height() * 3.0 + 6.0

func _tab_hull() -> void:
	var v := _tab_box()
	_title(v, "Hull")
	if design.has_hull():
		var st := design.stats()
		_note(v, "This walker has a shaped hull: plates average %d mm, %.1f cubic metres inside." % [st.plate_mm, st.hull_volume], UI.TEXT)
		var b := Button.new()
		b.text = "Back to the frame's own hull"
		b.pressed.connect(func(): design.reset_hull(); changed())
		v.add_child(b)
	else:
		_note(v, "The frame's own hull, in the style the Look tab sets.", UI.TEXT)
	_note(v, "Shaping the hull plate by plate (corners, plates, weapon places) moves over to Godot next. Until then the raylib build has it, and designs made there load here with their shaped hull.")

func _tab_arms() -> void:
	var v := _tab_box()
	_note(v, "Pick a weapon for each hardpoint. A bigger slot takes a smaller gun. Group 1 fires on left click, group 2 on right click.")
	var weapons := WalkerRules.weapons()
	var hps := design.hardpoints()
	for i in hps.size():
		var h: Dictionary = hps[i]
		v.add_child(HSeparator.new())
		var l := Label.new()
		l.text = "%s   [%s slot]" % [h.label, SIZE_TAG[h.size]]
		l.add_theme_color_override("font_color", UI.AMBER)
		v.add_child(l)
		var row := HBoxContainer.new()
		var o := OptionButton.new()
		o.custom_minimum_size.x = 260
		o.add_item("(empty)")
		o.set_item_metadata(0, "")
		var k := 1
		for w in weapons:
			if int(w.size) > int(h.size): continue
			o.add_item("[%s] %s" % [SIZE_TAG[w.size], w.name])
			o.set_item_metadata(k, w.id)
			o.set_item_tooltip(k, "%s, tier %d\n%s\nDamage %d%s   Cycle %.1fs   Range %dm\nHeat %d   %.1f t" % [w.category, w.tier, w.desc, w.damage, (" x%d" % w.count) if int(w.count) > 1 else "", w.cooldown, w.range, w.heat, w.mass])
			if w.id == h.weapon: o.selected = k
			k += 1
		o.item_selected.connect(func(it): design.set_mount(i, o.get_item_metadata(it)); changed())
		row.add_child(o)
		if h.weapon != "":
			var g := OptionButton.new()
			g.add_item("G1"); g.add_item("G2")
			g.selected = int(h.group) - 1
			g.item_selected.connect(func(it): design.set_group(i, it + 1); changed())
			row.add_child(g)
		v.add_child(row)
		if h.weapon != "": _note(v, h.desc)
	v.add_child(HSeparator.new())
	var strip := Button.new()
	strip.text = "Strip all weapons"
	strip.pressed.connect(func(): design.strip(); changed())
	v.add_child(strip)

func _radio(v: Control, names: Array, sel: int, cb: Callable) -> void:
	var group := ButtonGroup.new()
	for i in names.size():
		var c := CheckBox.new()
		c.text = names[i]
		c.button_group = group
		c.button_pressed = i == sel
		c.pressed.connect(func(): cb.call(i))
		v.add_child(c)

func _tab_systems() -> void:
	var v := _tab_box()
	_note(v, "Armour, reactor and cooling. Everything weighs something.")
	_title(v, "Armour")
	var names := []
	for i in 4: names.append("%s  (%d mm)" % [ARMOR_NAMES[i], ARMOR_MM[i]])
	var at: int = design.get_field("armor_tier")
	if design.has_hull():
		_note(v, "Your shaped hull's plates average %d mm. Set them all to:" % design.stats().plate_mm)
		var mm: float = design.stats().plate_mm
		at = -1
		for i in 4: if abs(mm - ARMOR_MM[i]) < 0.5: at = i
	_radio(v, names, at, func(i): design.set_armor(i); changed())
	_title(v, "Reactor")
	_radio(v, REACTOR_NAMES, design.get_field("reactor_tier"), func(i): design.set_field("reactor_tier", i); changed())
	_title(v, "Shield generator")
	_radio(v, WalkerRules.shields(), design.get_field("shield_tier"), func(i): design.set_field("shield_tier", i); changed())
	_note(v, "Shields soak damage before armour and recharge after 3 seconds out of fire. Lasers strip them fast; bullets and railguns glance off. They draw reactor power.")
	_title(v, "Heat sinks")
	var h := HBoxContainer.new()
	var s := HSlider.new()
	s.min_value = 0; s.max_value = 8; s.step = 1
	s.value = design.get_field("heat_sinks")
	s.custom_minimum_size.x = 290
	var n := Label.new()
	n.text = str(int(s.value))
	s.value_changed.connect(func(x): n.text = str(int(x)); design.set_field("heat_sinks", int(x)); mech.design_json = design.to_json(); status.show_design(design))
	h.add_child(s); h.add_child(n)
	v.add_child(h)
	_note(v, "More sinks let the weapons fire longer before the mech overheats and falls silent.")

func _tab_look() -> void:
	var v := _tab_box()
	_title(v, "Name")
	var nm := LineEdit.new()
	nm.text = design.get_field("name")
	nm.text_changed.connect(func(t): design.set_field("name", t); status.show_design(design))
	v.add_child(nm)
	_title(v, "Shape")
	_option(v, "Hull", HULLS, design.get_field("hull_style"), func(i): design.set_field("hull_style", i); changed())
	_option(v, "Cockpit", COCKPITS, design.get_field("cockpit"), func(i): design.set_field("cockpit", i); changed())
	_option(v, "Legs", LEGSTYLES, design.get_field("leg_style"), func(i): design.set_field("leg_style", i); changed())
	_option(v, "Plating", ["None", "Some", "More", "Full"], design.get_field("plating"), func(i): design.set_field("plating", i); changed())
	_title(v, "Details")
	var grid := GridContainer.new()
	grid.columns = 2
	var det: int = design.get_field("details")
	for i in DETAILS.size():
		var c := CheckBox.new()
		c.text = DETAILS[i]
		c.button_pressed = det & (1 << i)
		c.custom_minimum_size.x = 170
		c.toggled.connect(func(on):
			var d: int = design.get_field("details")
			design.set_field("details", (d | (1 << i)) if on else (d & ~(1 << i)))
			mech.design_json = design.to_json())
		grid.add_child(c)
	v.add_child(grid)
	_title(v, "Paint")
	for k in [["Primary", "primary"], ["Secondary", "secondary"], ["Accent", "accent"]]:
		var h := HBoxContainer.new()
		var cp := ColorPickerButton.new()
		cp.color = design.get_field(k[1])
		cp.edit_alpha = false
		cp.custom_minimum_size = Vector2(60, 28)
		cp.color_changed.connect(func(c): design.set_field(k[1], c); mech.design_json = design.to_json())
		h.add_child(cp)
		var l := Label.new()
		l.text = k[0]
		h.add_child(l)
		v.add_child(h)
	_option(v, "Pattern", PATTERNS, design.get_field("pattern"), func(i): design.set_field("pattern", i); changed())
	_option(v, "Emblem", EMBLEMS, design.get_field("emblem"), func(i): design.set_field("emblem", i); changed())
	var h2 := HBoxContainer.new()
	var num := LineEdit.new()
	num.text = design.get_field("number")
	num.max_length = 3
	num.custom_minimum_size.x = 80
	num.text_changed.connect(func(t): design.set_field("number", t); mech.design_json = design.to_json())
	h2.add_child(num)
	var nl := Label.new()
	nl.text = "Number"
	h2.add_child(nl)
	v.add_child(h2)
	var liv := Button.new()
	liv.text = "Use faction colours"
	liv.pressed.connect(func(): design.apply_livery(design.get_field("faction")); changed())
	v.add_child(liv)

func _tab_files() -> void:
	var v := _tab_box()
	_title(v, "Save as")
	var h := HBoxContainer.new()
	var nm := LineEdit.new()
	nm.text = String(design.get_field("name")).to_snake_case()
	nm.custom_minimum_size.x = 250
	h.add_child(nm)
	var sv := Button.new()
	sv.text = "Save"
	sv.pressed.connect(func():
		var n := nm.text.strip_edges().validate_filename()
		if n == "": return
		var f := FileAccess.open(Game.designs_folder().path_join(n + ".json"), FileAccess.WRITE)
		if f:
			f.store_string(design.to_json())
			message = "Saved " + n
		else:
			message = "Couldn't save there"
		_fill_tab())
	h.add_child(sv)
	v.add_child(h)
	if message != "": _note(v, message, UI.AMBER)
	_title(v, "Saved designs")
	var dir := DirAccess.open(Game.designs_folder())
	var names := []
	if dir:
		for f in dir.get_files():
			if f.ends_with(".json"): names.append(f.get_basename())
	names.sort()
	if names.is_empty(): _note(v, "Nothing saved yet. Designs are plain files in your Designs folder, so you can share them.")
	for n in names:
		var b := Button.new()
		b.text = n
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.pressed.connect(func():
			var t := FileAccess.get_file_as_string(Game.designs_folder().path_join(n + ".json"))
			if design.load_json(t):
				message = "Loaded " + n
				_frame_changed()
			else:
				message = "That file isn't a walker design")
		v.add_child(b)
	var row := HBoxContainer.new()
	var open := Button.new()
	open.text = "Open the folder"
	open.pressed.connect(func(): OS.shell_open(Game.designs_folder()))
	row.add_child(open)
	v.add_child(row)
	_note(v, Game.designs_folder())

# ---------------------------------------------------------------- deploy: the skirmish setup
func _open_deploy() -> void:
	if deploy_box: return
	var S: Dictionary = Game.setup
	var facs := WalkerRules.factions()
	var fnames := []
	for f in facs: fnames.append(f.name)
	deploy_box = CenterContainer.new()
	deploy_box.set_anchors_preset(Control.PRESET_FULL_RECT)
	var shade := ColorRect.new()
	shade.color = Color(0, 0, 0, 0.45)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	ui.add_child(shade)
	ui.add_child(deploy_box)
	deploy_box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var p := PanelContainer.new()
	p.custom_minimum_size.x = 540
	deploy_box.add_child(p)
	var v := VBoxContainer.new()
	v.add_theme_constant_override("separation", 8)
	p.add_child(v)
	var t := Label.new()
	t.text = "DEPLOY"
	t.add_theme_font_override("font", UI.title_font())
	t.add_theme_font_size_override("font_size", 20)
	t.add_theme_color_override("font_color", UI.CYAN)
	v.add_child(t)
	var vs := Label.new()
	vs.text = "Skirmish: %s vs." % design.get_field("name")
	vs.add_theme_color_override("font_color", UI.AMBER)
	v.add_child(vs)
	var trait_note: Label
	var enemy := OptionButton.new()
	for n in fnames: enemy.add_item(n)
	enemy.selected = S.enemy_faction
	v.add_child(enemy)
	trait_note = _note(v, "%s: %s" % [facs[S.enemy_faction].trait, facs[S.enemy_faction].trait_desc], UI.TEXT)
	trait_note.custom_minimum_size.x = 500
	enemy.item_selected.connect(func(i): S.enemy_faction = i; trait_note.text = "%s: %s" % [facs[i].trait, facs[i].trait_desc])
	_slider(v, "Walkers", S, "enemy_count", 1, 8)
	v.add_child(HSeparator.new())
	var three := CheckBox.new()
	three.text = "Three-way battle: a second enemy, hostile to both of you"
	three.button_pressed = int(S.enemy_faction2) >= 0
	v.add_child(three)
	var second := VBoxContainer.new()
	second.visible = three.button_pressed
	var enemy2 := OptionButton.new()
	for n in fnames: enemy2.add_item(n)
	enemy2.selected = max(0, int(S.enemy_faction2))
	enemy2.item_selected.connect(func(i): S.enemy_faction2 = i)
	second.add_child(enemy2)
	_slider(second, "Its walkers", S, "enemy_count2", 1, 8)
	v.add_child(second)
	three.toggled.connect(func(on):
		S.enemy_faction2 = (int(S.enemy_faction) + 1) % fnames.size() if on else -1
		enemy2.selected = max(0, int(S.enemy_faction2))
		second.visible = on)
	_note(v, "Enemy support")
	_slider(v, "Tanks", S, "tanks", 0, 6)
	_slider(v, "Infantry squads", S, "infantry", 0, 8)
	_slider(v, "Stealth helicopters", S, "helis", 0, 4)
	_slider(v, "Stealth fighters", S, "jets", 0, 4)
	var hold := CheckBox.new()
	hold.text = "Hold the ground (90 s in the marked zone, or destroy everyone)"
	hold.button_pressed = S.hold
	hold.toggled.connect(func(on): S.hold = on)
	v.add_child(hold)
	var row := HBoxContainer.new()
	var skill := OptionButton.new()
	for n in ["Recruit", "Veteran", "Elite"]: skill.add_item(n)
	skill.selected = S.difficulty
	skill.item_selected.connect(func(i): S.difficulty = i)
	row.add_child(skill)
	var sl := Label.new()
	sl.text = "Skill      Map seed"
	row.add_child(sl)
	var seed := SpinBox.new()
	seed.max_value = 99999
	seed.value = S.seed
	seed.value_changed.connect(func(x): S.seed = int(x))
	row.add_child(seed)
	v.add_child(row)
	v.add_child(HSeparator.new())
	var help := _note(v, "WASD move, the mouse aims your torso, left click fires group 1, right click fires group 2, Esc pauses.", UI.TEXT)
	help.custom_minimum_size.x = 500
	var buttons := HBoxContainer.new()
	buttons.add_theme_constant_override("separation", 12)
	var back := Button.new()
	back.text = "Back to the workshop"
	back.custom_minimum_size = Vector2(200, 40)
	back.pressed.connect(func(): shade.queue_free(); deploy_box.queue_free(); deploy_box = null)
	buttons.add_child(back)
	var go := Button.new()
	go.text = "DROP INTO BATTLE"
	go.custom_minimum_size = Vector2(300, 40)
	go.add_theme_stylebox_override("normal", UI.style_box(Color(0.55, 0.2, 0.12), Color(1, 0.55, 0.35, 0.8)))
	go.add_theme_stylebox_override("hover", UI.style_box(Color(0.7, 0.28, 0.16), Color(1, 0.7, 0.5)))
	go.pressed.connect(func(): Game.start_battle())
	buttons.add_child(go)
	v.add_child(buttons)

func _slider(v: Control, label: String, S: Dictionary, key: String, lo: int, hi: int) -> void:
	var h := HBoxContainer.new()
	var s := HSlider.new()
	s.min_value = lo; s.max_value = hi; s.step = 1
	s.value = S[key]
	s.custom_minimum_size = Vector2(300, 24)
	var n := Label.new()
	n.text = "%d  %s" % [S[key], label]
	s.value_changed.connect(func(x): S[key] = int(x); n.text = "%d  %s" % [int(x), label])
	h.add_child(s); h.add_child(n)
	v.add_child(h)

# ---------------------------------------------------------------- the bay and the camera
func _build_bay() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.035, 0.045, 0.06)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.46, 0.52, 0.62)
	env.ambient_light_energy = 0.55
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
	# the floor: sealed concrete with painted lane lines and hazard edging
	var floor_mat := StandardMaterial3D.new()
	floor_mat.albedo_color = Color(0.30, 0.31, 0.32)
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
			_box(Vector3(sd * span * 0.62, roof * 0.5, z), Vector3(1.6, roof, 1.6), steel)
			_box(Vector3(sd * span * 0.62, 1.2, z), Vector3(2.4, 2.4, 2.4), hazard)
		_box(Vector3(0, roof, z), Vector3(span * 1.3, 1.2, 1.0), beam)
		_box(Vector3(0, roof - 0.7, z), Vector3(span * 0.5, 0.15, 0.4), strip)
	# light: a key from high in front, the roof strips over the walker, a warm lamp low at the side
	var key := DirectionalLight3D.new()
	key.look_at_from_position(Vector3.ZERO, -Vector3(-0.35, 0.85, 0.45), Vector3.UP)
	key.light_energy = 1.5
	key.light_color = Color(1.0, 0.98, 0.94)
	key.shadow_enabled = true
	key.directional_shadow_max_distance = max(60.0, h * 8.0)
	add_child(key)
	for z in [10.0, -14.0]:
		var o := OmniLight3D.new()
		o.position = Vector3(0, roof - 2.0, z)
		o.omni_range = roof * 2.5
		o.light_energy = 1.3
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

func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventMouseMotion and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT):
		yaw -= e.relative.x * 0.006
		pitch = clamp(pitch + e.relative.y * 0.005, -0.1, 1.2)
	if e is InputEventMouseButton and e.pressed:
		if e.button_index == MOUSE_BUTTON_WHEEL_UP: dist *= 0.92
		if e.button_index == MOUSE_BUTTON_WHEEL_DOWN: dist *= 1.08
