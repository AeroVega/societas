# The planet's storms, as every part of the picture reads them (climate/storms.h through SimCore.weather_frame).
# Once a drawn frame it moves the sky's clock on and takes the storms alive; the cloud shell, the air close to
# the land and the sounds all read `frame` or `at()`, so a storm seen from orbit is the one met on the ground.
# Nothing here decides anything about the world: the simulation never asks what is drawn.
class_name WeatherView
extends Node3D

const STRIDE := 20   # SimCore.weather_frame's floats a storm

var main: Node
# {count, data (STRIDE floats each), ids, years, live, fade}: see sim_core.h.
var frame := {"count": 0, "data": PackedFloat32Array(), "ids": PackedInt64Array(), "years": 0.0, "live": true, "fade": 1.0}


func setup(main_node: Node) -> void:
	main = main_node
	name = "Weather"


func advance(delta: float) -> void:
	if main.sim == null:
		return
	frame = main.sim.weather_frame(delta)


# The storms' own weather at a place, now: cloud, clear, rain_mm_h, wind_east, wind_north, top, lightning, dust,
# storm, kind and inside.
func at(direction: Vector3) -> Dictionary:
	return main.sim.weather_at(direction) if main.sim != null else {}
