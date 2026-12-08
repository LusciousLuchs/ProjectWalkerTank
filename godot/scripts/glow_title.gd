# A big title in Orbitron with a soft cyan glow behind it, shrunk to fit its width.
extends Control

var text := ""
var font_size := 50

func _draw() -> void:
	var f := UI.title_font()
	var fs := font_size
	var w := f.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	if w > size.x - 20:
		fs = int(fs * (size.x - 20) / w)
		w = f.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	var at := Vector2((size.x - w) * 0.5, size.y * 0.5 + fs * 0.36)
	for i in 8:
		var a := i * 0.785
		draw_string(f, at + Vector2(cos(a), sin(a)) * 3.0, text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, UI.cyan(0.08))
	draw_string(f, at, text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(0.85, 0.97, 1.0))
