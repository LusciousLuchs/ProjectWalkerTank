# The campaign: choose your side. Six cards, one per power: colours, trait, what only they build, their fronts, and
# Begin / Continue / Start over.
extends Node3D

var ui: Control

func _ready() -> void:
	var bay := Bay.new()
	add_child(bay)
	bay.setup(Game.design.to_json())
	var layer := CanvasLayer.new()
	add_child(layer)
	ui = Control.new()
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
	v.add_theme_constant_override("separation", 8)
	p.add_child(v)
	var t := Label.new()
	t.text = "CAMPAIGN: CHOOSE YOUR SIDE"
	t.add_theme_font_override("font", UI.title_font())
	t.add_theme_font_size_override("font_size", 20)
	t.add_theme_color_override("font_color", UI.CYAN)
	v.add_child(t)
	var intro := Label.new()
	intro.text = "Six powers, no allies. You start with a biped and the basic kit; win operations to earn research points, research new frames and weapons, and the enemy keeps pace."
	intro.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	intro.add_theme_color_override("font_color", UI.DIM)
	v.add_child(intro)
	var row := HBoxContainer.new()
	row.size_flags_vertical = Control.SIZE_EXPAND_FILL
	row.add_theme_constant_override("separation", 8)
	v.add_child(row)
	var facs := WalkerRules.factions()
	for i in facs.size():
		row.add_child(_card(i, facs[i]))
	var back := Button.new()
	back.text = "Back"
	back.custom_minimum_size = Vector2(120, 34)
	back.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	back.pressed.connect(func(): Game.go("menu"))
	v.add_child(back)

func _label(v: Control, t: String, col: Color, size := 15, font: Font = null) -> Label:
	var l := Label.new()
	l.text = t
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_color_override("font_color", col)
	l.add_theme_font_size_override("font_size", size)
	if font: l.add_theme_font_override("font", font)
	v.add_child(l)
	return l

func _card(i: int, f: Dictionary) -> Control:
	var p := PanelContainer.new()
	p.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	p.custom_minimum_size.x = 150
	var outer := VBoxContainer.new()
	p.add_child(outer)
	var strip := ColorRect.new()
	strip.color = f.primary
	strip.custom_minimum_size.y = 8
	outer.add_child(strip)
	var strip2 := ColorRect.new()
	strip2.color = f.accent
	strip2.custom_minimum_size.y = 6
	outer.add_child(strip2)
	var sc := ScrollContainer.new()
	sc.size_flags_vertical = Control.SIZE_EXPAND_FILL
	sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	outer.add_child(sc)
	var v := VBoxContainer.new()
	v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	v.add_theme_constant_override("separation", 4)
	sc.add_child(v)
	_label(v, f.name, UI.AMBER, 17, UI.bold_font())
	_label(v, f.region, UI.DIM, 14)
	_label(v, "\"%s\"" % f.tagline, UI.DIM, 14)
	_label(v, f.trait, UI.TRAIT, 15)
	_label(v, f.trait_desc, UI.TEXT, 14)
	if f.own != "":
		_label(v, "Only they build:", UI.DIM, 14)
		_label(v, f.own, UI.TEXT, 14)
	_label(v, "Fronts:", UI.DIM, 14)
	for k in 4: _label(v, "  %d  %s" % [k + 1, f.theaters[k]], UI.TEXT, 14)
	var saved := Game.saved_campaign(i)
	if saved:
		var cont := Button.new()
		cont.text = "Continue  (%d of 12 won)" % saved.won_count()
		cont.custom_minimum_size.y = 40
		cont.pressed.connect(func(): Game.start_campaign(i, false))
		outer.add_child(cont)
		var over := Button.new()
		over.text = "Start over"
		over.custom_minimum_size.y = 32
		over.pressed.connect(func():
			if over.text == "Start over": over.text = "Sure? Click again"
			else: Game.start_campaign(i, true))
		outer.add_child(over)
	else:
		var b := Button.new()
		b.text = "Begin the campaign"
		b.custom_minimum_size.y = 40
		b.pressed.connect(func(): Game.start_campaign(i, true))
		outer.add_child(b)
	return p
