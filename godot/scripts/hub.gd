# The campaign hub: operations (pick one, read the brief, deploy) and research (four tiers of frames, weapons and
# shields bought with research points). The walker stands in the bay to the right.
extends Node3D

const DIFF := ["Recruit", "Veteran", "Elite"]
const KINDS := ["Frames", "Weapons", "Shields"]

var bay: Bay
var ui: Control
var body: Control
var c: WalkerCampaign
var top_rp: Label

func _ready() -> void:
	c = Game.campaign
	if c == null:   # (opened from the command line: a fresh campaign for --faction)
		Game.start_campaign(int(Game.arg("--faction", "0")), not Game.has_arg("--continue"))
		return
	if Game.has_arg("--research"): Game.hub_tab = 1
	bay = Bay.new()
	add_child(bay)
	bay.setup(Game.design.to_json())
	var layer := CanvasLayer.new()
	add_child(layer)
	ui = Control.new()
	ui.theme = UI.theme()
	ui.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(ui)
	ui.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var f: Dictionary = WalkerRules.factions()[c.faction()]
	var top := HBoxContainer.new()
	top.add_theme_constant_override("separation", 10)
	top.position = Vector2(12, 8)
	ui.add_child(top)
	var menu := Button.new()
	menu.text = "< Menu"
	menu.pressed.connect(func(): Game.leave_campaign())
	top.add_child(menu)
	var name := Label.new()
	name.text = f.name
	name.add_theme_color_override("font_color", f.accent.lightened(0.2))
	name.add_theme_font_override("font", UI.bold_font())
	top.add_child(name)
	var group := ButtonGroup.new()
	for k in 2:
		var b := CheckBox.new()
		b.text = ["Operations", "Research"][k]
		b.button_group = group
		b.button_pressed = Game.hub_tab == k
		b.pressed.connect(func(): Game.hub_tab = k; _fill())
		top.add_child(b)
	var ws := Button.new()
	ws.text = "Workshop"
	ws.pressed.connect(func(): Game.save_campaign(); Game.go("workshop"))
	top.add_child(ws)
	top_rp = Label.new()
	top_rp.add_theme_color_override("font_color", UI.AMBER)
	ui.add_child(top_rp)
	top_rp.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	top_rp.offset_left = -330; top_rp.offset_top = 14; top_rp.offset_right = -20
	top_rp.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_fill()

func _fill() -> void:
	top_rp.text = "Research points  %d      Tier %d" % [c.rp(), c.tier()]
	if body: body.queue_free()
	var p := PanelContainer.new()
	ui.add_child(p)
	body = p
	var W := ui.size.x if ui.size.x > 0 else 1440.0
	p.set_anchors_and_offsets_preset(Control.PRESET_LEFT_WIDE)
	p.offset_left = 10; p.offset_top = 52; p.offset_bottom = -10
	p.offset_right = 10 + (minf(820.0, W * 0.6) if Game.hub_tab == 0 else W - 20)
	bay.side = 0.2 if Game.hub_tab == 0 else 0.0
	if Game.hub_tab == 0: _operations(p)
	else: _research(p)

func _label(v: Control, t: String, col := UI.TEXT, size := 15, font: Font = null) -> Label:
	var l := Label.new()
	l.text = t
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_color_override("font_color", col)
	l.add_theme_font_size_override("font_size", size)
	if font: l.add_theme_font_override("font", font)
	v.add_child(l)
	return l

func _operations(p: Control) -> void:
	var ops := c.operations()
	var h := HBoxContainer.new()
	h.add_theme_constant_override("separation", 10)
	p.add_child(h)
	var list := VBoxContainer.new()
	list.custom_minimum_size.x = 250
	h.add_child(list)
	for i in ops.size():
		var o: Dictionary = ops[i]
		if i % 3 == 0: _label(list, "%d  %s" % [o.tier, o.theater], UI.AMBER, 15)
		var st := int(o.state)
		var b := Button.new()
		b.text = ("[won] " if st == 2 else ("  >  " if st == 1 else "  -  ")) + String(o.name).substr(10)
		b.toggle_mode = true
		b.button_pressed = Game.op == i
		b.disabled = st == 0
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.pressed.connect(func(): Game.op = i; _fill())
		list.add_child(b)
	h.add_child(VSeparator.new())
	var sc := ScrollContainer.new()
	sc.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	h.add_child(sc)
	var v := VBoxContainer.new()
	v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	v.add_theme_constant_override("separation", 6)
	sc.add_child(v)
	var o: Dictionary = ops[clampi(Game.op, 0, ops.size() - 1)]
	var facs := WalkerRules.factions()
	_label(v, o.name, UI.AMBER, 23, UI.bold_font())
	_label(v, "%s  -  front %d  -  %s" % [o.theater, o.tier, o.objective], UI.DIM)
	v.add_child(HSeparator.new())
	_label(v, o.brief)
	var foes := [[int(o.enemy), int(o.count)]]
	if int(o.enemy2) >= 0: foes.append([int(o.enemy2), int(o.count2)])
	for e in foes:
		var fe: Dictionary = facs[e[0]]
		var l := _label(v, "•  %s   %d walker%s  -  %s" % [fe.name, e[1], "" if e[1] == 1 else "s", fe.trait], fe.accent.lightened(0.25))
	var sup := []
	for k in [["tanks", "tank", "tanks"], ["infantry", "infantry squad", "infantry squads"], ["helis", "stealth helicopter", "stealth helicopters"], ["jets", "stealth fighter", "stealth fighters"]]:
		var n := int(o[k[0]])
		if n > 0: sup.append("%d %s" % [n, k[1] if n == 1 else k[2]])
	if not sup.is_empty(): _label(v, "•  Support: " + ", ".join(sup))
	_label(v, "Enemy pilots: %s.   Enemy technology: tier %d (it keeps pace with yours)." % [DIFF[o.difficulty], c.tier()])
	var st := int(o.state)
	_label(v, "Reward: %d research points%s" % [max(1, int(o.reward) / 3) if st == 2 else int(o.reward), " (replay)" if st == 2 else ""])
	v.add_child(HSeparator.new())
	var dj := Game.design.to_json()
	var ms := Game.design.stats()
	var locked := c.locked_parts(dj)
	_label(v, "Your walker: %s" % Game.design.get_field("name"))
	_label(v, "%s, %d weapons, %d t" % [ms.frame, ms.weapons, ms.mass], UI.DIM)
	var bad := Color(0.95, 0.45, 0.35)
	if not locked.is_empty(): _label(v, "Not researched yet: %s. Change them in the workshop." % ", ".join(locked), bad)
	if int(ms.weapons) == 0: _label(v, "It has no weapons.", bad)
	if int(o.helis) + int(o.jets) > 0 and not _has_aa(): _label(v, "It carries no anti-air, and there will be aircraft.", UI.AMBER)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var ws := Button.new()
	ws.text = "Workshop"
	ws.custom_minimum_size = Vector2(180, 40)
	ws.pressed.connect(func(): Game.save_campaign(); Game.go("workshop"))
	row.add_child(ws)
	var dep := Button.new()
	dep.text = "DEPLOY"
	dep.custom_minimum_size = Vector2(220, 40)
	dep.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	dep.disabled = st == 0 or not locked.is_empty() or int(ms.weapons) == 0
	dep.add_theme_stylebox_override("normal", UI.style_box(Color(0.55, 0.2, 0.12), Color(1, 0.55, 0.35, 0.8)))
	dep.add_theme_stylebox_override("hover", UI.style_box(Color(0.7, 0.28, 0.16), Color(1, 0.7, 0.5)))
	dep.pressed.connect(func(): Game.start_operation(Game.op))
	row.add_child(dep)
	v.add_child(row)

func _has_aa() -> bool:
	var weapons := {}
	for w in WalkerRules.weapons(): weapons[w.id] = w
	for h in Game.design.hardpoints():
		if h.weapon != "" and weapons.has(h.weapon) and String(weapons[h.weapon].kind) in ["SAM", "Flak"]: return true
	return false

func _research(p: Control) -> void:
	var v := VBoxContainer.new()
	v.add_theme_constant_override("separation", 8)
	p.add_child(v)
	_label(v, "Research costs points earned in operations. Research 2 items of a tier to open the next. The enemy's technology rises with your highest open tier.", UI.DIM)
	var row := HBoxContainer.new()
	row.size_flags_vertical = Control.SIZE_EXPAND_FILL
	row.add_theme_constant_override("separation", 8)
	v.add_child(row)
	var tree := c.research_tree()
	var weapons := {}
	for w in WalkerRules.weapons(): weapons[w.id] = w
	for t in range(1, 5):
		var col := PanelContainer.new()
		col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(col)
		var sc := ScrollContainer.new()
		sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
		col.add_child(sc)
		var cv := VBoxContainer.new()
		cv.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		sc.add_child(cv)
		var open := c.tier_open(t)
		_label(cv, "Tier %d   %s" % [t, ("%d researched" % c.researched_in(t)) if open else "locked"], UI.AMBER if open else UI.DIM, 16, UI.bold_font())
		cv.add_child(HSeparator.new())
		for k in 3:
			var header := false
			for it in tree:
				if int(it.tier) != t or int(it.kind) != k: continue
				if not header:
					_label(cv, KINDS[k], UI.DIM, 14)
					header = true
				var tip: String = it.desc
				if it.weapon != "" and weapons.has(it.weapon):
					var w: Dictionary = weapons[it.weapon]
					tip = "%s, tier %d\n%s\nDamage %d%s   Cycle %.1fs   Range %dm\nHeat %d   %.1f t" % [w.category, w.tier, w.desc, w.damage, (" x%d" % w.count) if int(w.count) > 1 else "", w.cooldown, w.range, w.heat, w.mass]
				if it.done:
					var l := _label(cv, "  " + it.name, Color(0.55, 0.85, 0.55), 15)
					l.tooltip_text = tip
					l.mouse_filter = Control.MOUSE_FILTER_STOP
				else:
					var b := Button.new()
					b.text = "%s  (%d)" % [it.name, it.cost]
					b.disabled = it.blocker != ""
					b.tooltip_text = it.blocker if it.blocker != "" else tip
					b.alignment = HORIZONTAL_ALIGNMENT_LEFT
					b.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
					var id: String = it.id
					b.pressed.connect(func():
						if c.research(id):
							Game.save_campaign()
							_fill())
					cv.add_child(b)
