# Screenshots for checking the game without a person at it: `godot --path godot -- --shot out.png --frames N`.
extends Node

var path := ""
var frames := 0
var count := 0

func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	for i in args.size():
		if args[i] == "--shot" and i + 1 < args.size(): path = args[i + 1]
		if args[i] == "--frames" and i + 1 < args.size(): frames = int(args[i + 1])
	if path != "" and frames <= 0: frames = 30
	set_process(path != "")

func arg(name: String, fallback: String = "") -> String:
	var args := OS.get_cmdline_user_args()
	for i in args.size():
		if args[i] == name and i + 1 < args.size(): return args[i + 1]
	return fallback

func _process(_dt: float) -> void:
	count += 1
	if count == frames:
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png(path)
		get_tree().quit()
