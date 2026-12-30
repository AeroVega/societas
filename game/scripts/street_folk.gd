# The figure the street view's people are drawn with: one low, faceted body in parts, and beside it every
# load a person can carry. street_folk.gdshaderinc poses the parts and hides the loads that aren't carried, so
# a whole crew is one mesh and one draw call. Corners are painted with palette slots as the other models are.
class_name StreetFolk
extends RefCounted

# As street_folk.gdshaderinc's `folk` and folk_stride / folk_rate (sim_trade.cpp) number them.
enum Pose { IDLE, WALK, RUN, CARRY, TRUDGE, WADE, HOE, SHOVEL, HAMMER, SIT, TALK, BECKON, SLUMP, HOLD, HUDDLE }
enum Load { NONE, SACK, YOKE, BUNDLE, BASKET, PLANK, TOOL, SHOULDERED, SHEAF, EMPTY, STAFF, MALLET }

enum Part { HIPS, HEAD, LEFT, RIGHT, THIGH_L, THIGH_R, SHIN_L, SHIN_R, CHEST }

static var _mesh: ArrayMesh


static func mesh() -> ArrayMesh:
	if _mesh != null:
		return _mesh
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var skin := SceneryPalette.DAUB
	var cloth := SceneryPalette.CLOTH
	# The body, facing -Z, 1.72 m tall.
	_block(st, Part.HIPS, cloth, 0.80, Vector3(0, 0.56, 0), Vector2(0.44, 0.34), Vector3(0, 0.98, 0), Vector2(0.32, 0.22))
	_block(st, Part.CHEST, SceneryPalette.BARK, 0.7, Vector3(0, 0.93, 0), Vector2(0.35, 0.25), Vector3(0, 1.00, 0), Vector2(0.35, 0.25))
	_block(st, Part.CHEST, cloth, 1.0, Vector3(0, 0.98, 0), Vector2(0.33, 0.22), Vector3(0, 1.44, 0), Vector2(0.44, 0.25))
	_block(st, Part.HEAD, skin, 1.0, Vector3(0, 1.43, -0.01), Vector2(0.14, 0.14), Vector3(0, 1.66, -0.02), Vector2(0.21, 0.21))
	_block(st, Part.HEAD, SceneryPalette.CHAR, 0.9, Vector3(0, 1.60, 0.02), Vector2(0.24, 0.23), Vector3(0, 1.74, 0.02), Vector2(0.15, 0.15))
	for side: float in [-1.0, 1.0]:
		var arm := Part.LEFT if side < 0.0 else Part.RIGHT
		var thigh := Part.THIGH_L if side < 0.0 else Part.THIGH_R
		var shin := Part.SHIN_L if side < 0.0 else Part.SHIN_R
		_block(st, arm, skin, 0.95, Vector3(side * 0.28, 0.80, 0), Vector2(0.09, 0.10), Vector3(side * 0.27, 1.14, 0), Vector2(0.10, 0.11))
		_block(st, arm, cloth, 0.9, Vector3(side * 0.27, 1.12, 0), Vector2(0.13, 0.14), Vector3(side * 0.24, 1.43, 0), Vector2(0.14, 0.17))
		_block(st, thigh, skin, 0.75, Vector3(side * 0.10, 0.46, 0), Vector2(0.12, 0.13), Vector3(side * 0.09, 0.90, 0), Vector2(0.15, 0.17))
		_block(st, shin, skin, 0.8, Vector3(side * 0.10, 0.04, 0), Vector2(0.09, 0.10), Vector3(side * 0.10, 0.50, 0), Vector2(0.12, 0.13))
		_block(st, shin, SceneryPalette.BARK, 0.7, Vector3(side * 0.10, 0.0, -0.05), Vector2(0.11, 0.25), Vector3(side * 0.10, 0.08, -0.03), Vector2(0.10, 0.18))
	# The loads.
	var at := Part.CHEST
	_block(st, at + Load.SACK, SceneryPalette.GRAIN, 0.9, Vector3(0.17, 1.42, 0.06), Vector2(0.34, 0.66), Vector3(0.17, 1.80, 0.06), Vector2(0.26, 0.50))
	_block(st, at + Load.YOKE, SceneryPalette.TIMBER, 0.8, Vector3(0, 1.44, 0.06), Vector2(1.60, 0.07), Vector3(0, 1.51, 0.06), Vector2(1.50, 0.06))
	for side: float in [-1.0, 1.0]:
		_block(st, at + Load.YOKE, SceneryPalette.ROPE, 0.7, Vector3(side * 0.72, 0.98, 0.06), Vector2(0.03, 0.03), Vector3(side * 0.72, 1.46, 0.06), Vector2(0.03, 0.03))
		_block(st, at + Load.YOKE, SceneryPalette.PAINT, 0.9, Vector3(side * 0.72, 0.52, 0.06), Vector2(0.22, 0.22), Vector3(side * 0.72, 0.80, 0.06), Vector2(0.38, 0.38))
		_block(st, at + Load.YOKE, SceneryPalette.PAINT, 1.0, Vector3(side * 0.72, 0.80, 0.06), Vector2(0.38, 0.38), Vector3(side * 0.72, 1.00, 0.06), Vector2(0.18, 0.18))
	_block(st, at + Load.BUNDLE, SceneryPalette.STONE, 0.95, Vector3(0, 1.00, 0.34), Vector2(0.56, 0.34), Vector3(0, 1.40, 0.36), Vector2(0.74, 0.50))
	_block(st, at + Load.BUNDLE, SceneryPalette.STONE, 1.0, Vector3(0, 1.40, 0.36), Vector2(0.74, 0.50), Vector3(0, 1.84, 0.30), Vector2(0.40, 0.30))
	_block(st, at + Load.BUNDLE, SceneryPalette.PAINT, 0.9, Vector3(0, 1.34, 0.36), Vector2(0.77, 0.53), Vector3(0, 1.45, 0.36), Vector2(0.77, 0.53))
	_block(st, at + Load.BASKET, SceneryPalette.ROPE, 0.8, Vector3(0, 0.88, -0.42), Vector2(0.38, 0.32), Vector3(0, 1.12, -0.42), Vector2(0.56, 0.46))
	_block(st, at + Load.BASKET, SceneryPalette.GRAIN, 1.0, Vector3(0, 1.10, -0.42), Vector2(0.50, 0.40), Vector3(0, 1.26, -0.42), Vector2(0.24, 0.20))
	_block(st, at + Load.PLANK, SceneryPalette.TIMBER, 1.0, Vector3(0.24, 1.44, 0.10), Vector2(0.30, 3.30), Vector3(0.24, 1.56, 0.10), Vector2(0.30, 3.30))
	_block(st, at + Load.TOOL, SceneryPalette.TIMBER, 0.9, Vector3(0.28, -0.10, -0.05), Vector2(0.05, 0.05), Vector3(0.28, 1.00, -0.05), Vector2(0.05, 0.05))
	_block(st, at + Load.TOOL, SceneryPalette.CHAR, 1.0, Vector3(0.28, -0.12, -0.02), Vector2(0.26, 0.34), Vector3(0.28, -0.04, -0.02), Vector2(0.26, 0.34))
	_rod(st, at + Load.SHOULDERED, SceneryPalette.TIMBER, Vector3(0.24, 1.12, -0.45), Vector3(0.24, 1.86, 0.80), 0.05)
	_block(st, at + Load.SHOULDERED, SceneryPalette.CHAR, 1.0, Vector3(0.24, 1.62, 0.78), Vector2(0.26, 0.08), Vector3(0.24, 1.92, 0.80), Vector2(0.24, 0.08))
	_block(st, at + Load.SHEAF, SceneryPalette.GRAIN, 0.85, Vector3(0, 0.92, 0.36), Vector2(0.60, 0.44), Vector3(0, 1.36, 0.34), Vector2(0.46, 0.34))
	_block(st, at + Load.SHEAF, SceneryPalette.GRAIN, 1.0, Vector3(0, 1.36, 0.34), Vector2(0.46, 0.34), Vector3(0, 2.02, 0.30), Vector2(1.00, 0.62))
	_block(st, at + Load.SHEAF, SceneryPalette.ROPE, 0.6, Vector3(0, 1.31, 0.34), Vector2(0.52, 0.40), Vector3(0, 1.41, 0.34), Vector2(0.52, 0.40))
	# An empty basket hangs open side down, so the bare inside shows.
	_block(st, at + Load.EMPTY, SceneryPalette.CHAR, 0.8, Vector3(0.42, 0.52, 0), Vector2(0.44, 0.44), Vector3(0.42, 0.56, 0), Vector2(0.44, 0.44))
	_block(st, at + Load.EMPTY, SceneryPalette.ROPE, 0.8, Vector3(0.42, 0.55, 0), Vector2(0.48, 0.48), Vector3(0.42, 0.82, 0), Vector2(0.30, 0.30))
	_block(st, at + Load.STAFF, SceneryPalette.TIMBER, 0.9, Vector3(0.36, 0.0, -0.14), Vector2(0.06, 0.06), Vector3(0.36, 2.10, -0.14), Vector2(0.05, 0.05))
	_block(st, at + Load.STAFF, SceneryPalette.STONE, 1.0, Vector3(0.36, 2.08, -0.14), Vector2(0.14, 0.04), Vector3(0.36, 2.40, -0.14), Vector2(0.01, 0.01))
	_block(st, at + Load.MALLET, SceneryPalette.TIMBER, 0.8, Vector3(0.28, 0.42, -0.03), Vector2(0.05, 0.05), Vector3(0.28, 0.92, -0.03), Vector2(0.05, 0.05))
	_block(st, at + Load.MALLET, SceneryPalette.CHAR, 1.0, Vector3(0.28, 0.32, -0.03), Vector2(0.15, 0.32), Vector3(0.28, 0.46, -0.03), Vector2(0.15, 0.32))
	_mesh = st.commit()
	return _mesh


# A tapering block between two level rectangles (`w` across, `d` deep), flat shaded.
static func _block(st: SurfaceTool, part: int, slot: int, shade: float, low: Vector3, lw: Vector2, high: Vector3, hw: Vector2) -> void:
	var c: Array[Vector3] = []
	for e: Array in [[low, lw], [high, hw]]:
		for k: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1)]:
			c.append((e[0] as Vector3) + Vector3(k.x * (e[1] as Vector2).x, 0.0, k.y * (e[1] as Vector2).y) * 0.5)
	_hull(st, part, slot, shade, c)


# A square rod from one point to another.
static func _rod(st: SurfaceTool, part: int, slot: int, a: Vector3, b: Vector3, w: float) -> void:
	var along := (b - a).normalized()
	var u := along.cross(Vector3.RIGHT).normalized() * w * 0.5
	var v := Vector3.RIGHT * w * 0.5
	_hull(st, part, slot, 0.9, [a - v - u, a + v - u, a + v + u, a - v + u, b - v - u, b + v - u, b + v + u, b - v + u])


static func _hull(st: SurfaceTool, part: int, slot: int, shade: float, c: Array[Vector3]) -> void:
	var mid := Vector3.ZERO
	for p in c:
		mid += p / 8.0
	for face: Array in [[0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7], [4, 5, 6, 7], [3, 2, 1, 0]]:
		var n := (c[face[2]] - c[face[0]]).cross(c[face[3]] - c[face[1]]).normalized()
		var centre := (c[face[0]] + c[face[1]] + c[face[2]] + c[face[3]]) * 0.25
		if n.dot(centre - mid) < 0.0:
			n = -n
		st.set_normal(n)
		st.set_color(Color(slot / 15.0, shade, part / 31.0, 1.0))
		for k: int in [0, 1, 2, 0, 2, 3]:
			st.add_vertex(c[face[k]])
