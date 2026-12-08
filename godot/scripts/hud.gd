# The battle HUD: crosshair, markers over what your sensors see, your walker's gauges, weapons, radar and the kill
# feed; the pause menu and the result panel (buttons) on top.
extends Control

var battle: WalkerBattle
var H := {}
var pause_box: Control
var result_box: Control

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	theme = UI.theme()

func _process(_dt: float) -> void:
	H = battle.hud()
	if H.is_empty(): return
	if int(H.winner) >= 0 and result_box == null: _show_result()
	queue_redraw()

func _draw() -> void:
	if H.is_empty(): return
	var W := size.x
	var Ht := size.y
	var cam := get_viewport().get_camera_3d()
	var ctr := Vector2(W, Ht) * 0.5
	# crosshair
	var cc := Color(1.0, 0.86, 0.47, 0.9)
	draw_arc(ctr, 16, 0, TAU, 32, cc, 1.5, true)
	for d in [Vector2(1, 0), Vector2(-1, 0), Vector2(0, 1), Vector2(0, -1)]:
		draw_line(ctr + d * 8, ctr + d * 26, cc, 1.5, true)
	if H.autopilot: UI.shadow_text(self, Vector2(W * 0.5 - 60, 26), "AUTOPILOT DEMO", Color(1, 1, 1, 0.8))
	var off: float = H.torso_off
	if abs(off) > 0.03:   # where the torso actually points, when it lags the camera
		var x := ctr.x - off * Ht * 0.8
		draw_colored_polygon(PackedVector2Array([Vector2(x, ctr.y + 40), Vector2(x - 6, ctr.y + 52), Vector2(x + 6, ctr.y + 52)]), Color(1, 0.47, 0.31, 0.8))
	# markers over enemy walkers and support units; a name that would cover another one moves up a line
	var taken: Array[Rect2] = []
	for m in H.walkers:   # health bars first, so no name lands on one
		if not cam.is_position_behind(m.pos):
			var sp := cam.unproject_position(m.pos)
			taken.append(Rect2(sp.x - 23, sp.y - 1, 46, 7))
	for m in H.walkers:
		if cam.is_position_behind(m.pos): continue
		var sp := cam.unproject_position(m.pos)
		var bw := 46.0
		draw_rect(Rect2(sp.x - bw / 2, sp.y, bw, 5), Color(0, 0, 0, 0.6))
		var tc := Color(0.94, 0.63, 0.24, 0.9) if int(m.team) == 2 else Color(0.9, 0.27, 0.22, 0.9)
		draw_rect(Rect2(sp.x - bw / 2, sp.y, bw * float(m.frac), 5), tc)
		var ly := _free_line(taken, sp.x, sp.y - 6, "%s  %dm" % [m.name, int(m.dist)], 15)
		UI.shadow_text(self, Vector2(sp.x - 150, ly), "%s  %dm" % [m.name, int(m.dist)], Color(1, 0.82, 0.78, 0.95), 15, null, HORIZONTAL_ALIGNMENT_CENTER, 300)
	for u in H.units:
		if cam.is_position_behind(u.pos): continue
		var sp := cam.unproject_position(u.pos)
		var gc := Color(1, 0.78, 0.31, 0.9) if u.air else Color(0.9, 0.43, 0.31, 0.86)
		var bw := 28.0 if u.air else 22.0
		draw_rect(Rect2(sp.x - bw / 2, sp.y - 8, bw, 16), gc, false, 1.5)
		draw_rect(Rect2(sp.x - bw / 2, sp.y + 11, bw * float(u.frac), 3), gc)
		var ly := _free_line(taken, sp.x, sp.y - 13, "%s  %dm" % [u.name, int(u.dist)], 14)
		UI.shadow_text(self, Vector2(sp.x - 150, ly), "%s  %dm" % [u.name, int(u.dist)], gc, 14, null, HORIZONTAL_ALIGNMENT_CENTER, 300)
	_bars(Ht)
	_weapons(W, Ht)
	_radar(W)
	_feed(W)

# the baseline for a centred label at x that does not cover a label already placed (moving up a line at a time)
func _free_line(taken: Array[Rect2], x: float, y: float, text: String, size: int) -> float:
	var w := UI.text_font().get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x
	var r := Rect2(x - w / 2 - 4, y - size, w + 8, size + 3)
	for i in 8:
		var hit := false
		for t in taken:
			if t.intersects(r):
				hit = true
				r.position.y = t.position.y - r.size.y
				break
		if not hit: break
	taken.append(r)
	return r.position.y + size

func _bars(Ht: float) -> void:
	var rows := 5 + (1 if H.has_orbital else 0) + (1 if H.has_air else 0) + (1 if H.hold else 0)
	var r := Rect2(20, Ht - 20 - (rows * 24 + 82), 320, rows * 24 + 82)
	UI.panel(self, r)
	var at := r.position + Vector2(14, 12)
	var w := r.size.x - 28
	UI.gauge(self, at, w, "Shield", H.shield / max(1.0, H.shield_max), "%d" % H.shield, Color(0.35, 0.85, 0.95)); at.y += 24
	UI.gauge(self, at, w, "Armour", H.armor / max(1.0, H.armor_max), "%d" % H.armor, Color(0.45, 0.6, 0.95)); at.y += 24
	UI.gauge(self, at, w, "Structure", H.structure / max(1.0, H.structure_max), "%d" % H.structure, Color(0.9, 0.4, 0.3)); at.y += 24
	UI.gauge(self, at, w, "Heat", H.heat, "OVERHEAT" if H.overheated else "%d%%" % int(H.heat * 100), Color(1, 0.2, 0.1) if H.overheated else Color(0.95, 0.6, 0.2)); at.y += 24
	UI.gauge(self, at, w, "Speed", H.speed / max(1.0, H.speed_max), "%d m/s" % H.speed, Color(0.4, 0.8, 0.45)); at.y += 24
	if H.has_orbital:
		var cd: float = H.orbital_cd
		UI.gauge(self, at, w, "Orbital", 1.0 - cd / H.orbital_full, "%d s" % cd if cd > 0 else "READY  [Q]", Color(0.3, 0.35, 0.45) if cd > 0 else Color(0.55, 0.8, 1)); at.y += 24
	if H.has_air:
		var cd2: float = H.air_cd
		UI.gauge(self, at, w, "Air strike", 1.0 - cd2 / H.air_full, "%d s" % cd2 if cd2 > 0 else "READY  [E]", Color(0.3, 0.35, 0.45) if cd2 > 0 else Color(1, 0.75, 0.4)); at.y += 24
	if H.hold:
		var t := "%d / %d s" % [H.hold_time, H.hold_seconds]
		UI.gauge(self, at, w, "Hold", H.hold_time / H.hold_seconds, ("CONTESTED  " + t) if H.contested else t, Color(0.9, 0.3, 0.2) if H.contested else Color(0.95, 0.75, 0.2)); at.y += 24
	var f := UI.text_font()
	at.y += 6
	draw_string(f, at + Vector2(0, 14), H.trait, HORIZONTAL_ALIGNMENT_LEFT, w, 15, UI.TRAIT); at.y += 21
	draw_string(f, at + Vector2(0, 14), "Enemy walkers left: %d" % H.enemies_left, HORIZONTAL_ALIGNMENT_LEFT, w, 15, UI.TEXT); at.y += 21
	if int(H.ground_units) + int(H.air_units) > 0:
		draw_string(f, at + Vector2(0, 14), "Support units: %d ground, %d air" % [H.ground_units, H.air_units], HORIZONTAL_ALIGNMENT_LEFT, w, 15, UI.DIM)

func _weapons(W: float, Ht: float) -> void:
	var ws: Array = H.weapons
	var rowH := 30.0
	var r := Rect2(W - 350, Ht - 20 - (ws.size() * rowH + 20), 330, ws.size() * rowH + 20)
	UI.panel(self, r)
	var o := r.position + Vector2(12, 10)
	var cw := r.size.x - 24
	var fb := UI.bold_font()
	for w in ws:
		var rdy: float = w.ready
		var ready: bool = not w.destroyed and rdy >= 1.0 and int(w.ammo) != 0
		var tag := Color(0.59, 0.16, 0.14) if w.destroyed else (UI.AMBER if ready else Color(0.27, 0.35, 0.39))
		draw_rect(Rect2(o, Vector2(30, rowH - 8)), tag)
		draw_string(fb, o + Vector2(0, 16), "G%d" % w.group, HORIZONTAL_ALIGNMENT_CENTER, 30, 15, Color(0.02, 0.05, 0.06))
		var tc := Color(0.9, 0.35, 0.31) if w.destroyed else (Color(0.94, 0.97, 0.99) if ready else Color(0.59, 0.69, 0.73))
		UI.shadow_text(self, o + Vector2(40, 15), (w.name + "  DESTROYED") if w.destroyed else w.name, tc, 15)
		if int(w.ammo) >= 0 and not w.destroyed:
			UI.shadow_text(self, o + Vector2(40, 15), str(w.ammo), Color(0.9, 0.35, 0.31) if int(w.ammo) == 0 else UI.AMBER, 15, null, HORIZONTAL_ALIGNMENT_RIGHT, cw - 40)
		var by := o.y + rowH - 9
		draw_rect(Rect2(o.x + 40, by, cw - 40, 2), Color(1, 1, 1, 0.1))
		draw_rect(Rect2(o.x + 40, by, (cw - 40) * rdy, 2), UI.AMBER if ready else UI.cyan(0.8))
		o.y += rowH

func _radar(W: float) -> void:
	var R := 90.0
	var rc := Vector2(W - R - 20, R + 20)
	draw_circle(rc, R, Color(0.016, 0.055, 0.08, 0.75))
	draw_arc(rc, R, 0, TAU, 64, UI.cyan(0.8), 1.5, true)
	draw_arc(rc, R * 0.5, 0, TAU, 48, UI.cyan(0.22), 1.0, true)
	draw_arc(rc, R + 5, 0, TAU, 64, UI.cyan(0.25), 1.0, true)
	draw_line(rc - Vector2(R, 0), rc + Vector2(R, 0), UI.cyan(0.12))
	draw_line(rc - Vector2(0, R), rc + Vector2(0, R), UI.cyan(0.12))
	var cy: float = H.cam_yaw
	for i in 36:   # compass ticks round the rim, north marked
		var a := i * TAU / 36 - cy
		var l := 8.0 if i % 9 == 0 else 4.0
		var d := Vector2(sin(a), -cos(a))
		draw_line(rc + d * (R + 5), rc + d * (R + 5 + l), UI.cyan(1.0 if i == 0 else 0.5), 2.0 if i == 0 else 1.0)
	var a0 := Time.get_ticks_msec() / 1000.0 * 2.2   # the sweep
	for k in 12:
		var a := a0 - k * 0.05
		draw_colored_polygon(PackedVector2Array([rc, rc + Vector2(sin(a), -cos(a)) * R, rc + Vector2(sin(a - 0.05), -cos(a - 0.05)) * R]), UI.cyan(0.16 * (1.0 - k / 12.0)))
	var cols := [Color(0.47, 0.47, 0.43, 0.55), Color(1, 0.47, 0.12, 0.47), Color(1, 0.78, 0.24, 0.35), Color(1, 0.27, 0.24), Color(1, 0.67, 0.24), Color(1, 0.9, 0.47), Color(1, 0.47, 0.35), Color(0.86, 0.55, 0.43, 0.86)]
	var sizes := [2.5, 2.5, 0.0, 4.0, 4.0, 3.0, 3.0, 2.0]
	for v in H.radar:
		var p := Vector2(v.x, -v.y) * R
		if p.length() > R - 4: p = p.normalized() * (R - 4)
		var k := int(v.z)
		var s: float = sizes[k] if k != 2 else float(H.hold_radius) / float(H.sensor_range) * R
		draw_circle(rc + p, s, cols[k])
	draw_colored_polygon(PackedVector2Array([rc + Vector2(0, -6), rc + Vector2(-5, 5), rc + Vector2(5, 5)]), Color(0.47, 0.86, 1))

func _feed(W: float) -> void:
	var f := UI.text_font()
	var i := 0
	for e in H.feed:
		var a := clampf(1.0 - (float(e.age) - 5.5) / 1.5, 0.0, 1.0)
		var y := 236.0 + 24.0 * i
		var tw := f.get_string_size(e.text, HORIZONTAL_ALIGNMENT_LEFT, -1, 15).x
		draw_rect(Rect2(W - tw - 36, y - 2, tw + 16, 22), Color(0.016, 0.047, 0.07, 0.6 * a))
		draw_rect(Rect2(W - 22, y - 2, 2, 22), UI.cyan(0.9 * a))
		draw_string(f, Vector2(W - tw - 28, y + 15), e.text, HORIZONTAL_ALIGNMENT_LEFT, -1, 15, Color(0.94, 0.92, 0.84, a))
		i += 1

# ---------------------------------------------------------------- pause and result panels
func _box(title: String, w: float) -> Array:
	var box := PanelContainer.new()
	box.mouse_filter = Control.MOUSE_FILTER_STOP
	var v := VBoxContainer.new()
	v.add_theme_constant_override("separation", 10)
	box.add_child(v)
	var t := Label.new()
	t.text = title
	t.add_theme_font_override("font", UI.title_font())
	t.add_theme_font_size_override("font_size", 24)
	t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	t.custom_minimum_size.x = w
	v.add_child(t)
	var centre := CenterContainer.new()
	centre.set_anchors_preset(Control.PRESET_FULL_RECT)
	centre.mouse_filter = Control.MOUSE_FILTER_IGNORE
	centre.add_child(box)
	add_child(centre)
	return [centre, v]

func _button(v: Control, text: String, cb: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(0, 40)
	b.pressed.connect(cb)
	v.add_child(b)
	return b

func show_pause(p: bool) -> void:
	if not p:
		if pause_box: pause_box.queue_free()
		pause_box = null
		return
	var bv := _box("PAUSED", 276)
	pause_box = bv[0]
	_button(bv[1], "Resume", func(): get_parent().get_parent().set_paused(false))
	_button(bv[1], "Settings", func():
		var sp := preload("res://scripts/settings_panel.gd").new()
		add_child(sp))
	if Game.campaign: _button(bv[1], "Withdraw to the operations", func(): Game.go("hub"))
	else: _button(bv[1], "Back to the workshop", func(): Game.go("workshop"))
	_button(bv[1], "Main menu", func(): Game.leave_campaign() if Game.campaign else Game.go("menu"))

func _show_result() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	var won := int(H.winner) == 0
	if won: Game.battle_won()
	var in_campaign := Game.campaign != null and Game.battle_config.has("campaign_op")
	var bv := _box("VICTORY" if won else "DEFEAT", 420)
	result_box = bv[0]
	var v: VBoxContainer = bv[1]
	var how := Label.new()
	how.text = "Your walker was lost" if not won else ("The ground is held" if H.hold and int(H.enemies_left) > 0 else "Enemy force destroyed")
	how.add_theme_color_override("font_color", Color(0.5, 1, 0.6) if won else Color(1, 0.4, 0.3))
	how.add_theme_font_size_override("font_size", 20)
	how.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	v.add_child(how)
	var lines := ["Time  %d s" % H.time, "Kills  %d of %d" % [H.kills, H.foes], "Damage dealt  %d" % H.damage]
	if H.has_units: lines.append("Support units destroyed  %d" % H.unit_kills)
	lines.append("Armour left  %d / %d" % [H.armor, H.armor_max])
	lines.append("Requisition value of your walker  %dk" % H.cost)
	if in_campaign and Game.last_reward >= 0:
		lines.append("Research points earned: %d   (you have %d)" % [Game.last_reward, Game.campaign.rp()])
	for l in lines:
		var lab := Label.new()
		lab.text = l
		v.add_child(lab)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	v.add_child(row)
	if in_campaign:
		var again := _button(row, "Play it again" if won else "Try again", func(): Game.start_operation(Game.op))
		again.custom_minimum_size.x = 200
		var back := _button(row, "To the operations", func():
			if won:
				var ops := Game.campaign.operations()
				for i in ops.size():
					if int(ops[i].state) == 1:
						Game.op = i
						break
			Game.go("hub"))
		back.custom_minimum_size.x = 200
	else:
		var again := _button(row, "Fight again", func(): Game.start_battle(Game.battle_config))
		again.custom_minimum_size.x = 200
		var back := _button(row, "Back to the workshop", func(): Game.go("workshop"))
		back.custom_minimum_size.x = 200
