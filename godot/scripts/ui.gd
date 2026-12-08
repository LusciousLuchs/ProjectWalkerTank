# The look of every screen (the cyan glass of the raylib game): fonts, colours, panel styles and drawing helpers.
class_name UI
extends RefCounted

const CYAN := Color(0.35, 0.85, 1.0)
const AMBER := Color(1.0, 0.75, 0.3)
const TEXT := Color(0.88, 0.94, 0.97)
const DIM := Color(0.55, 0.66, 0.72)
const GLASS := Color(0.02, 0.07, 0.10, 0.82)
const TRAIT := Color(0.75, 0.9, 0.55)

static var _text: FontFile
static var _bold: FontFile
static var _title: FontVariation

static func text_font() -> Font:
	if _text == null: _text = load("res://fonts/Exo2-Medium.ttf")
	return _text

static func bold_font() -> Font:
	if _bold == null: _bold = load("res://fonts/Exo2-SemiBold.ttf")
	return _bold

static func title_font() -> Font:
	if _title == null:
		_title = FontVariation.new()
		_title.base_font = load("res://fonts/Orbitron-wght.ttf")
		_title.variation_opentype = {"wght": 600}
	return _title

static func cyan(a: float) -> Color:
	return Color(CYAN.r, CYAN.g, CYAN.b, a)

# a glass panel with corner brackets, drawn at a rectangle
static func panel(ci: CanvasItem, r: Rect2) -> void:
	ci.draw_rect(r, GLASS)
	ci.draw_rect(r, cyan(0.35), false, 1.0)
	var l := 14.0
	for c in [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]:
		var sx := 1.0 if c.x == r.position.x else -1.0
		var sy := 1.0 if c.y == r.position.y else -1.0
		ci.draw_line(c, c + Vector2(l * sx, 0), cyan(0.9), 2.0)
		ci.draw_line(c, c + Vector2(0, l * sy), cyan(0.9), 2.0)

# text with a dark shadow under it, readable over the world
static func shadow_text(ci: CanvasItem, at: Vector2, t: String, col: Color, size := 16, font: Font = null, align := HORIZONTAL_ALIGNMENT_LEFT, width := -1.0) -> void:
	var f := font if font else text_font()
	ci.draw_string(f, at + Vector2(1, 1), t, align, width, size, Color(0, 0, 0, col.a * 0.8))
	ci.draw_string(f, at, t, align, width, size, col)

# a labelled gauge: the label, a segmented bar and the value at its right
static func gauge(ci: CanvasItem, at: Vector2, w: float, label: String, frac: float, value: String, col: Color) -> void:
	var f := text_font()
	ci.draw_string(f, at + Vector2(0, 15), label, HORIZONTAL_ALIGNMENT_LEFT, -1, 15, DIM)
	var b := Rect2(at + Vector2(92, 2), Vector2(w - 92, 16))
	ci.draw_rect(b, Color(0, 0, 0, 0.45))
	var fill := clampf(frac, 0.0, 1.0) * b.size.x
	var seg := 5.0
	var x := 0.0
	while x < fill:
		ci.draw_rect(Rect2(b.position + Vector2(x, 2), Vector2(min(seg - 1.5, fill - x), b.size.y - 4)), col)
		x += seg
	ci.draw_rect(b, Color(col.r, col.g, col.b, 0.5), false, 1.0)
	shadow_text(ci, Vector2(b.position.x, at.y + 15), value, TEXT, 15, null, HORIZONTAL_ALIGNMENT_RIGHT, b.size.x - 6)

static func style_box(bg: Color, border: Color, bw := 1) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = bg
	s.border_color = border
	s.set_border_width_all(bw)
	s.set_content_margin_all(10)
	return s

# the theme for buttons, labels and the like on every screen
static func theme() -> Theme:
	var t := Theme.new()
	t.default_font = text_font()
	t.default_font_size = 17
	t.set_color("font_color", "Label", TEXT)
	var normal := style_box(Color(0.05, 0.16, 0.22, 0.9), cyan(0.45))
	var hover := style_box(Color(0.08, 0.30, 0.40, 0.95), cyan(0.9))
	var press := style_box(Color(0.15, 0.45, 0.55, 1.0), cyan(1.0))
	for s in ["normal", "focus"]: t.set_stylebox(s, "Button", normal)
	t.set_stylebox("hover", "Button", hover)
	t.set_stylebox("pressed", "Button", press)
	t.set_color("font_color", "Button", TEXT)
	t.set_color("font_hover_color", "Button", Color.WHITE)
	t.set_stylebox("panel", "PanelContainer", style_box(GLASS, cyan(0.35)))
	return t
