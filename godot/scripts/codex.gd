# The codex: the world (the six powers), the walkers (leg layouts and sizes) and the weapons, as tables.
extends Node3D

const SIZE_TAG := ["S", "M", "L"]

func _ready() -> void:
	var bay := Bay.new()
	add_child(bay)
	bay.setup(Game.design.to_json())
	var layer := CanvasLayer.new()
	add_child(layer)
	var ui := Control.new()
	ui.theme = UI.theme()
	layer.add_child(ui)
	ui.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var shade := ColorRect.new()
	shade.color = Color(0, 0, 0, 0.5)
	ui.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var p := PanelContainer.new()
	ui.add_child(p)
	p.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	p.offset_left = 10; p.offset_top = 10; p.offset_right = -10; p.offset_bottom = -10
	var v := VBoxContainer.new()
	p.add_child(v)
	var top := HBoxContainer.new()
	var back := Button.new()
	back.text = "Back"
	back.custom_minimum_size.x = 100
	back.pressed.connect(func(): Game.go("menu"))
	top.add_child(back)
	var t := Label.new()
	t.text = "   CODEX"
	t.add_theme_font_override("font", UI.title_font())
	t.add_theme_font_size_override("font_size", 20)
	t.add_theme_color_override("font_color", UI.CYAN)
	top.add_child(t)
	var sub := Label.new()
	sub.text = "   The world, the machines and the guns."
	sub.add_theme_color_override("font_color", UI.DIM)
	top.add_child(sub)
	v.add_child(top)
	var tabs := TabContainer.new()
	tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	v.add_child(tabs)
	tabs.add_child(_powers())
	tabs.add_child(_walkers())
	tabs.add_child(_weapons())
	tabs.current_tab = int(Game.arg("--tab", "0"))

func _scroll(name: String) -> Array:
	var sc := ScrollContainer.new()
	sc.name = name
	sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	var v := VBoxContainer.new()
	v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	v.add_theme_constant_override("separation", 6)
	sc.add_child(v)
	return [sc, v]

func _label(v: Control, t: String, col := UI.TEXT, size := 15, font: Font = null) -> Label:
	var l := Label.new()
	l.text = t
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_color_override("font_color", col)
	l.add_theme_font_size_override("font_size", size)
	if font: l.add_theme_font_override("font", font)
	v.add_child(l)
	return l

func _powers() -> Control:
	var sv := _scroll("Powers")
	var v: VBoxContainer = sv[1]
	_label(v, "Several decades after the old order broke, six powers are vying for the world, and none of them has a friend. They fight with walkers because wheels and tracks cannot cross what is left of the roads.")
	for f in WalkerRules.factions():
		v.add_child(HSeparator.new())
		_label(v, f.name, f.accent.lightened(0.3), 18, UI.bold_font())
		_label(v, f.region, UI.DIM)
		_label(v, f.lore)
		_label(v, "%s: %s" % [f.trait, f.trait_desc], UI.TRAIT)
		if f.own != "": _label(v, "Only they build: " + f.own, UI.DIM)
		if f.tech != "": _label(v, f.tech, UI.TEXT)
	return sv[0]

# a table: a header row and rows of cells, the last column wrapping
func _table(v: Control, head: Array, rows: Array, widths: Array) -> void:
	var g := GridContainer.new()
	g.columns = head.size()
	g.add_theme_constant_override("h_separation", 14)
	g.add_theme_constant_override("v_separation", 4)
	for i in head.size():
		var l := Label.new()
		l.text = head[i]
		l.add_theme_color_override("font_color", UI.CYAN)
		l.add_theme_font_size_override("font_size", 14)
		l.custom_minimum_size.x = widths[i]
		g.add_child(l)
	for r in rows:
		for i in r.size():
			var l := Label.new()
			l.text = str(r[i])
			l.add_theme_font_size_override("font_size", 14)
			l.custom_minimum_size.x = widths[i]
			if i == r.size() - 1 and widths[i] > 200:
				l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
				l.add_theme_color_override("font_color", UI.DIM)
			g.add_child(l)
	v.add_child(g)

func _walkers() -> Control:
	var sv := _scroll("Walkers")
	var v: VBoxContainer = sv[1]
	_label(v, "Every walker is a leg layout and a size, in any combination. Size sets the tonnage, armour, reactor and hardpoints; the legs trade speed and agility against carrying capacity and a steady aim.")
	_label(v, "Leg layouts (against four legs of the same size)", UI.CYAN, 15, UI.title_font())
	var rows := []
	for L in WalkerRules.legs():
		rows.append(["%s (%d)" % [L.name, L.legs], "x%.2f" % L.load, "x%.2f" % L.speed, "x%.2f" % L.turn, "x%.2f" % L.stability, L.extra_hardpoints, L.desc])
	_table(v, ["Legs", "Load", "Speed", "Turning", "Steady aim", "Extra hardpoints", "Notes"], rows, [140, 60, 60, 70, 90, 130, 620])
	_label(v, "Sizes (as a quadruped)", UI.CYAN, 15, UI.title_font())
	rows = []
	for S in WalkerRules.sizes(2):
		rows.append([S.name, "%d" % S.mass, "%d" % S.max_mass, "%d" % S.armor, "%.1f" % S.speed, "%d" % S.power, S.hardpoints, S.desc])
	_table(v, ["Size", "Mass t", "Max load t", "Armour", "Speed m/s", "Reactor MW", "Hardpoints", "Notes"], rows, [110, 60, 90, 60, 90, 100, 90, 520])
	return sv[0]

func _weapons() -> Control:
	var sv := _scroll("Weapons")
	var v: VBoxContainer = sv[1]
	_label(v, "Tier: when it can be researched in the campaign. In the sandbox everything is open to everyone.", UI.DIM)
	var rows := []
	for w in WalkerRules.weapons():
		rows.append([w.name, w.category, "%d%s" % [w.tier, " (start)" if w.starter else ""], SIZE_TAG[w.size],
			("%d x %d" % [w.damage, w.count]) if int(w.count) > 1 else "%d" % w.damage, "%.1f" % w.cooldown, "%d" % w.range,
			"%d" % w.heat, "%.1f" % w.mass, w.built_by])
	_table(v, ["Weapon", "Type", "Tier", "Size", "Damage", "Rate (s)", "Range m", "Heat", "Mass t", "Built by"], rows, [220, 170, 80, 40, 80, 70, 70, 50, 60, 220])
	return sv[0]
