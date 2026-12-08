# The game's state between screens (an autoload: `Game`): the design in the workshop, whose colours it fights in, the
# next battle's setup, and moving between screens.
extends Node

var design: WalkerDesign
var sandbox_faction := 0
var sandbox_json := ""            # the sandbox walker, kept while a campaign borrows the workshop
var campaign: WalkerCampaign      # null outside the campaign
var op := 0                       # the operation picked / being fought
var last_reward := -1             # research points the last battle earned (-1: not a campaign win)
var hub_tab := 0
var battle_config := {}
var setup := {"enemy_faction": 1, "enemy_count": 3, "enemy_faction2": -1, "enemy_count2": 2, "tanks": 0, "infantry": 0,
	"helis": 0, "jets": 0, "hold": false, "difficulty": 1, "seed": 1, "budget": false}

const SCENES := {
	"menu": "res://scenes/menu.tscn",
	"campaign": "res://scenes/campaign.tscn",
	"hub": "res://scenes/hub.tscn",
	"codex": "res://scenes/codex.tscn",
	"workshop": "res://scenes/workshop.tscn",
	"battle": "res://scenes/battle.tscn",
}

func _ready() -> void:
	sandbox_faction = int(arg("--faction", "0"))
	design = WalkerDesign.new()
	design.load_json(WalkerRules.starter_design(sandbox_faction))
	setup.seed = randi() % 100000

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
	get_tree().change_scene_to_file(SCENES.get(scene, SCENES["menu"]))

# a sandbox battle with the design in the workshop and the deploy screen's setup
func start_battle(extra := {}) -> void:
	battle_config = setup.duplicate()
	battle_config["design"] = design.to_json()
	battle_config.merge(extra, true)
	go("battle")

# the setup from the command line (screenshots and tests)
func command_line_battle() -> void:
	start_battle({"enemy_faction": int(arg("--enemy", "1")), "enemy_count": int(arg("--count", "3")),
		"enemy_faction2": int(arg("--three", "-1")),
		"tanks": int(arg("--tanks", "0")), "infantry": int(arg("--infantry", "0")),
		"helis": int(arg("--helis", "0")), "jets": int(arg("--jets", "0")), "hold": has_arg("--hold"),
		"seed": int(arg("--seed", "1")), "autopilot": has_arg("--demo"), "budget": true})

# where designs are saved: the same folder as the raylib game's (Documents/OAB Foundry/Project Walker/Designs)
func designs_folder() -> String:
	var doc := OS.get_system_dir(OS.SYSTEM_DIR_DOCUMENTS)
	if doc == "": doc = OS.get_environment("HOME") + "/Documents"
	var dir := doc.path_join("OAB Foundry/Project Walker/Designs")
	DirAccess.make_dir_recursive_absolute(dir)
	return dir

# ---------------------------------------------------------------- the campaign
func campaigns_folder() -> String:
	var dir := designs_folder().get_base_dir().path_join("Campaigns")
	DirAccess.make_dir_recursive_absolute(dir)
	return dir

func campaign_file(f: int) -> String:
	return campaigns_folder().path_join(WalkerRules.factions()[f].short + ".json")

# a faction's saved campaign, or null
func saved_campaign(f: int) -> WalkerCampaign:
	if not FileAccess.file_exists(campaign_file(f)): return null
	var c := WalkerCampaign.new()
	if not c.load_json(FileAccess.get_file_as_string(campaign_file(f))) or c.faction() != f: return null
	return c

func start_campaign(f: int, fresh: bool, open_hub := true) -> void:
	var c: WalkerCampaign = null if fresh else saved_campaign(f)
	if c == null:
		c = WalkerCampaign.new()
		c.begin(f)
	if campaign == null: sandbox_json = design.to_json()
	campaign = c
	design.load_json(c.design_json())
	op = 0
	var ops := c.operations()
	for i in ops.size():
		if int(ops[i].state) == 1:
			op = i
			break
	hub_tab = 0
	save_campaign()
	if open_hub: go("hub")

func save_campaign() -> void:
	if campaign == null or Settings.shot: return
	campaign.set_design_json(design.to_json())
	var f := FileAccess.open(campaign_file(campaign.faction()), FileAccess.WRITE)
	if f: f.store_string(campaign.to_json())

func leave_campaign() -> void:
	if campaign:
		save_campaign()
		campaign = null
		if sandbox_json != "": design.load_json(sandbox_json)
	go("menu")

func start_operation(i: int) -> void:
	save_campaign()
	op = i
	last_reward = -1
	battle_config = campaign.battle_config(i)
	go("battle")

# a battle ended: a campaign win earns research points (once per battle)
func battle_won() -> void:
	if campaign and battle_config.has("campaign_op") and last_reward < 0:
		last_reward = campaign.win(int(battle_config.campaign_op))
		save_campaign()
