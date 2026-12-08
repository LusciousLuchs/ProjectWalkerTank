# The game's state between screens (an autoload: `Game`): the design in the workshop, whose colours it fights in, the
# next battle's setup, and moving between screens.
extends Node

var design_json := ""
var sandbox_faction := 0
var battle_config := {}

const SCENES := {
	"workshop": "res://scenes/workshop.tscn",
	"battle": "res://scenes/battle.tscn",
}

func _ready() -> void:
	sandbox_faction = int(arg("--faction", "0"))
	design_json = WalkerRules.starter_design(sandbox_faction)

# a command-line value after `--` (screenshots and tests)
func arg(name: String, fallback: String = "") -> String:
	var args := OS.get_cmdline_user_args()
	for i in args.size():
		if args[i] == name and i + 1 < args.size(): return args[i + 1]
	return fallback

func has_arg(name: String) -> bool:
	return OS.get_cmdline_user_args().has(name)

func go(scene: String) -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_tree().change_scene_to_file(SCENES.get(scene, SCENES["workshop"]))

# a sandbox battle with the design in the workshop (the command line can change any of it, for screenshots)
func start_battle(extra := {}) -> void:
	battle_config = {
		"design": design_json,
		"enemy_faction": int(arg("--enemy", "1")),
		"enemy_count": int(arg("--count", "3")),
		"enemy_faction2": int(arg("--three", "-1")),
		"tanks": int(arg("--tanks", "0")), "infantry": int(arg("--infantry", "0")),
		"helis": int(arg("--helis", "0")), "jets": int(arg("--jets", "0")),
		"hold": has_arg("--hold"),
		"seed": int(arg("--seed", str(randi() % 100000))),
		"autopilot": has_arg("--demo"),
	}
	battle_config.merge(extra, true)
	go("battle")
