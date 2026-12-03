extends Node

func _ready() -> void:
	var sim := SimCore.new()
	print(sim.hello())
	get_tree().quit()
