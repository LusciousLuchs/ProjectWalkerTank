# The first scene: goes where the command line says (`-- --scene battle|workshop`), else to the workshop.
extends Node

func _ready() -> void:
	Game.go.call_deferred(Game.arg("--scene", "workshop"))
