# Shared, conservative tests for world-space draw batches.
class_name CameraCull
extends RefCounted

const TURN_MARGIN := 0.28 # side-plane allowance as a fraction of viewing distance
const TURN_DOT := 0.996 # refresh culled batches after ~5 deg of rotation (well inside TURN_MARGIN's ~16 deg)


static func includes(planes: Array[Plane], camera_pos: Vector3, centre: Vector3, radius: float) -> bool:
	var margin := radius + camera_pos.distance_to(centre) * TURN_MARGIN
	for plane in planes:
		if plane.distance_to(centre) > margin:
			return false
	return true
