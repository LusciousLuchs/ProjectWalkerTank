# The workshop's status panel: what the walker weighs, how fast and tough it is, what it can do; warnings in red.
extends Control

var st := {}
var name_ := ""
var frame_ := ""
var faction_ := {}
var locked := []

func show_design(d: WalkerDesign) -> void:
	st = d.stats()
	name_ = d.get_field("name")
	faction_ = WalkerRules.factions()[int(d.get_field("faction"))]
	locked = Game.campaign.locked_parts(d.to_json()) if Game.campaign else []
	queue_redraw()

func _draw() -> void:
	if st.is_empty(): return
	var w := size.x
	var f := UI.text_font()
	var y := 0.0
	draw_string(UI.bold_font(), Vector2(0, y + 18), name_, HORIZONTAL_ALIGNMENT_LEFT, w, 18, UI.AMBER); y += 26
	draw_string(f, Vector2(0, y + 15), "%s  /  %s" % [st.frame, faction_.short], HORIZONTAL_ALIGNMENT_LEFT, w, 15, UI.DIM); y += 28
	var over: bool = st.load_ratio > 1.0
	UI.gauge(self, Vector2(0, y), w, "Load", st.load_ratio, "%d / %d t" % [st.mass, st.max_mass], Color(0.9, 0.25, 0.2) if over else Color(0.3, 0.65, 0.9), 118.0); y += 24
	UI.gauge(self, Vector2(0, y), w, "Speed", st.speed / 22.0, "%.1f m/s" % st.speed, Color(0.4, 0.8, 0.45), 118.0); y += 24
	UI.gauge(self, Vector2(0, y), w, "Shield", st.shield / 3000.0, "%d" % st.shield, Color(0.35, 0.85, 0.95), 118.0); y += 24
	UI.gauge(self, Vector2(0, y), w, "Armour", st.armor / 5000.0, "%d" % st.armor, Color(0.45, 0.6, 0.95), 118.0); y += 24
	UI.gauge(self, Vector2(0, y), w, "Structure", st.structure / 1300.0, "%d" % st.structure, Color(0.9, 0.45, 0.35), 118.0); y += 24
	UI.gauge(self, Vector2(0, y), w, "Firepower", st.dps / 400.0, "%d / s" % st.dps, Color(0.95, 0.7, 0.2), 118.0); y += 24
	UI.gauge(self, Vector2(0, y), w, "Range", st.avg_range / 600.0, "%d m" % st.avg_range, Color(0.7, 0.5, 0.9), 118.0); y += 24
	var pw: float = st.power
	UI.gauge(self, Vector2(0, y), w, "Power", st.power_use / pw if pw > 0 else 0.0, "%d / %d MW" % [st.power_use, pw], Color(0.9, 0.25, 0.2) if st.power_use > pw else Color(0.9, 0.85, 0.3), 118.0); y += 24
	var cool: float = st.cooling
	UI.gauge(self, Vector2(0, y), w, "Heat", st.heat_per_sec / (cool * 2.0) if cool > 0 else 1.0, "%d / %d per s" % [st.heat_per_sec, cool], Color(0.95, 0.45, 0.15) if st.heat_per_sec > cool else Color(0.4, 0.75, 0.9), 118.0); y += 32
	draw_string(f, Vector2(0, y + 15), "Alpha strike %d   Turn %d deg/s   Aim x%.2f" % [st.alpha, st.turn, st.stability], HORIZONTAL_ALIGNMENT_LEFT, w, 15, UI.TEXT); y += 22
	draw_string(f, Vector2(0, y + 15), "Requisition cost  %dk" % st.cost, HORIZONTAL_ALIGNMENT_LEFT, w, 15, UI.TEXT); y += 26
	for warn in st.warnings:
		y = _wrapped("! " + warn, y, w, Color(0.95, 0.45, 0.35))
	if not locked.is_empty():
		y = _wrapped("! Not researched: " + ", ".join(locked), y, w, Color(0.95, 0.45, 0.35))
	y += 8
	draw_line(Vector2(0, y), Vector2(w, y), UI.cyan(0.3)); y += 10
	draw_string(UI.bold_font(), Vector2(0, y + 16), faction_.name, HORIZONTAL_ALIGNMENT_LEFT, w, 16, UI.AMBER); y += 24
	_wrapped("%s: %s" % [faction_.trait, faction_.trait_desc], y, w, UI.DIM)

func _wrapped(t: String, y: float, w: float, col: Color) -> float:
	var f := UI.text_font()
	var para := TextParagraph.new()
	para.add_string(t, f, 15)
	para.width = w
	para.draw(get_canvas_item(), Vector2(0, y), col)
	return y + para.get_size().y + 4
