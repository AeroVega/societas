# Scripted runs driven by command-line user arguments (after "--"):
#   --shot=<png path>          capture one screenshot when the planet is ready, then quit
#   --overlay=<0..5>           overlay for --shot
#   --view=<yaw,pitch,dist>    camera for --shot (degrees, degrees, radii)
#   --settle=<frames>          frames to wait after the planet is ready (default 30)
#   --shots=<dir>              capture the documentation screenshot set, then quit
#   --benchmark=<json path>    run the frame-rate benchmark, then quit
extends Node

var main: Node
var opts := {}
var _frames_ready := 0
var _busy := false


func setup(main_node: Node, args: PackedStringArray) -> void:
	main = main_node
	for a in args:
		if a.begins_with("--") and a.contains("="):
			var kv := a.substr(2).split("=", true, 1)
			opts[kv[0]] = kv[1]
		elif a.begins_with("--"):
			opts[a.substr(2)] = "true"


func _process(_delta: float) -> void:
	if _busy:
		return
	var state: Dictionary = main.state
	if not state.get("has_planet", false) or state.get("busy", false):
		return
	_frames_ready += 1
	if _frames_ready < int(opts.get("settle", "30")):
		return
	_busy = true
	if opts.has("shot"):
		await _single_shot()
	elif opts.has("shots"):
		await load("res://scripts/screenshot_set.gd").new().run(main, opts["shots"])
	elif opts.has("benchmark"):
		await load("res://scripts/benchmark.gd").new().run(main, opts["benchmark"])
	get_tree().quit()


func _single_shot() -> void:
	main.set_overlay(int(opts.get("overlay", "0")))
	if opts.has("view"):
		var v := String(opts["view"]).split(",")
		main.rig.set_view(deg_to_rad(float(v[0])), deg_to_rad(float(v[1])), float(v[2]))
	for i in 10:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var img := get_viewport().get_texture().get_image()
	img.save_png(String(opts["shot"]))
	print("saved ", opts["shot"])
