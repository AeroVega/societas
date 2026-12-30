# What a village's water, power and health look like (the technology web's seventh phase): mills, dug
# wells, drains, a spring house, kilns, and the signs of sickness. Built here from boxes and drums rather
# than in Blender, to the scenery's conventions (assets/art/src/societas_art.py): metres, standing on
# y = 0, the front toward -Z, and each corner's colour a palette slot (r = slot / 15) with a baked shade
# (g). SceneryAssets takes them in as "civicworks/<name>".
#
# The blue channel carries motion, read by scenery_body.gdshaderinc: under the SPIN flag it is the height
# of the axle a corner turns about (b * 16 metres, on the model's middle line), and under SMOKE the phase
# of a rising puff. Corners with none stand still.
class_name CivicMeshes
extends RefCounted


static func all() -> Dictionary:
	var out := {}
	var made := {"water_mill": _water_mill(), "windmill": _windmill(), "well": _well(), "drain": _drain(),
		"spring_house": _spring_house(), "kiln": _kiln(false), "kiln_lit": _kiln(true), "sick_mark": _sick_mark(), "barrier": _barrier(),
		"sick_house": _sick_house()}
	for name in made:
		for lod in ["LOD0", "LOD1"]:
			out["civicworks/%s/%s" % [name, lod]] = made[name]
	return out


# A stone-footed timber mill house, thatched, with a tall wheel on the side that faces its water.
static func _water_mill() -> ArrayMesh:
	var a := _empty()
	_box(a, Vector3(0, 0.0, 1.0), Vector3(6.4, 2.4, 5.0), SceneryPalette.STONE, 0.8)
	_box(a, Vector3(0, 2.6, 1.0), Vector3(6.0, 2.8, 4.6), SceneryPalette.TIMBER, 1.0)
	for side in [-1.0, 1.0]:
		_box(a, Vector3(0, 4.8, 1.0 + side * 1.25), Vector3(6.8, 0.35, 3.1), SceneryPalette.THATCH, 1.0, Basis(Vector3.RIGHT, side * 0.62))
	_box(a, Vector3(2.0, 1.9, -1.32), Vector3(1.1, 2.0, 0.1), SceneryPalette.CHAR, 0.7)
	# The wheel: paddles on a rim, spokes to the axle, proud of the house front.
	var hub := Vector3(0, 2.7, -2.4)
	_box(a, hub + Vector3(0, 0, 0.45), Vector3(0.35, 0.35, 1.4), SceneryPalette.BARK, 0.8)
	var spin := hub.y / 16.0
	for k in 12:
		var turn := Basis(Vector3.BACK, TAU * k / 12.0)
		_box(a, hub + turn * Vector3(0, 3.2, 0), Vector3(1.0, 0.24, 1.5), SceneryPalette.TIMBER, 0.95, turn, spin)
		_box(a, hub + turn * Vector3(0.0, 2.8, 0), Vector3(1.55, 0.3, 0.35), SceneryPalette.BARK, 0.9, turn, spin)
		if k % 3 == 0:
			_box(a, hub + turn * Vector3(0, 1.4, 0), Vector3(0.28, 2.8, 0.25), SceneryPalette.GRAIN, 1.0, turn, spin)
	return _mesh(a)


# A tapering daub tower under a thatched cap, with four cloth sails on its front.
static func _windmill() -> ArrayMesh:
	var a := _empty()
	_drum(a, Vector3(0, 0.4, 0), 2.6, 2.5, 0.8, SceneryPalette.STONE, 0.8)
	_drum(a, Vector3(0, 4.0, 0), 2.35, 1.6, 6.4, SceneryPalette.DAUB, 1.0)
	_drum(a, Vector3(0, 7.9, 0), 2.0, 0.1, 1.5, SceneryPalette.THATCH, 1.0)
	_box(a, Vector3(0, 1.6, -2.3), Vector3(1.0, 1.8, 0.2), SceneryPalette.CHAR, 0.7)
	var hub := Vector3(0, 6.6, -2.2)
	_box(a, hub + Vector3(0, 0, 0.45), Vector3(0.4, 0.4, 1.3), SceneryPalette.BARK, 0.8)
	var spin := hub.y / 16.0
	for k in 4:
		var turn := Basis(Vector3.BACK, TAU * (k + 0.5) / 4.0)
		_box(a, hub + turn * Vector3(0, 2.4, -0.2), Vector3(0.18, 4.8, 0.18), SceneryPalette.TIMBER, 0.95, turn, spin)
		_box(a, hub + turn * Vector3(0.55, 2.8, -0.2), Vector3(0.95, 3.8, 0.07), SceneryPalette.CLOTH, 1.0, turn, spin)
	return _mesh(a)


# A dug well: a broad stone curb, a windlass between two posts, and a little roof.
static func _well() -> ArrayMesh:
	var a := _empty()
	_drum(a, Vector3(0, 0.5, 0), 1.35, 1.25, 1.0, SceneryPalette.STONE, 1.0)
	_drum(a, Vector3(0, 1.02, 0), 0.95, 0.95, 0.06, SceneryPalette.CHAR, 0.6)
	for side in [-1.0, 1.0]:
		_box(a, Vector3(side * 1.15, 1.8, 0), Vector3(0.2, 2.6, 0.2), SceneryPalette.TIMBER, 0.9)
		_box(a, Vector3(0, 3.35, side * 0.55), Vector3(3.0, 0.16, 1.3), SceneryPalette.THATCH, 1.0, Basis(Vector3.RIGHT, side * 0.6))
	_box(a, Vector3(0, 2.3, 0), Vector3(2.3, 0.22, 0.22), SceneryPalette.BARK, 0.9)
	_drum(a, Vector3(0.45, 1.55, 0), 0.22, 0.28, 0.4, SceneryPalette.TIMBER, 1.0)
	return _mesh(a)


# Four metres of stone-lined drain, running along z, with a slab to step over it.
static func _drain() -> ArrayMesh:
	var a := _empty()
	_box(a, Vector3(0, 0.2, 0), Vector3(0.55, 0.12, 4.0), SceneryPalette.CHAR, 0.9)
	for side in [-1.0, 1.0]:
		_box(a, Vector3(side * 0.42, 0.22, 0), Vector3(0.32, 0.56, 4.05), SceneryPalette.STONE, 0.65)
	_box(a, Vector3(0, 0.54, 0), Vector3(1.25, 0.12, 0.8), SceneryPalette.STONE, 0.6)
	return _mesh(a)


# A walled and roofed spring: clean water kept from feet and beasts.
static func _spring_house() -> ArrayMesh:
	var a := _empty()
	_box(a, Vector3(0, 1.0, 1.3), Vector3(3.4, 2.0, 0.4), SceneryPalette.STONE, 1.0)
	for side in [-1.0, 1.0]:
		_box(a, Vector3(side * 1.5, 1.0, 0), Vector3(0.4, 2.0, 2.6), SceneryPalette.STONE, 0.9)
		_box(a, Vector3(side * 0.9, 2.35, 0.1), Vector3(2.1, 0.22, 3.2), SceneryPalette.ROCK, 1.0, Basis(Vector3.BACK, -side * 0.45))
	_box(a, Vector3(0, 0.3, -0.2), Vector3(2.6, 0.5, 2.2), SceneryPalette.MOSS, 0.8)
	_box(a, Vector3(0, 0.56, -0.25), Vector3(2.0, 0.06, 1.7), SceneryPalette.CLOTH, 0.55)
	return _mesh(a)


# A domed kiln with a mouth and a chimney: lit, its mouth red and puffs rising.
static func _kiln(lit: bool) -> ArrayMesh:
	var a := _empty()
	_drum(a, Vector3(0, 0.6, 1.0), 2.4, 2.3, 1.2, SceneryPalette.DAUB, 0.85)
	_drum(a, Vector3(0, 1.8, 1.0), 2.3, 1.2, 1.2, SceneryPalette.DAUB, 0.95)
	_drum(a, Vector3(0, 2.7, 1.0), 1.2, 0.2, 0.6, SceneryPalette.DAUB, 1.0)
	_box(a, Vector3(0, 0.75, -1.35), Vector3(1.1, 1.1, 0.25), SceneryPalette.PAINT if lit else SceneryPalette.CHAR, 1.0)
	_drum(a, Vector3(0, 2.6, 0), 0.6, 0.45, 3.4, SceneryPalette.STONE, 0.8)
	for k in (5 if lit else 0):
		# (A puff with no phase would stand still, so the first starts just above none.)
		_drum(a, Vector3(0, 4.7, 0), 0.55, 0.45, 0.8, SceneryPalette.ROCK, 1.0, 0.02 + k / 5.0)
	return _mesh(a)


# A red cloth on a pole beside a house with sickness in it.
static func _sick_mark() -> ArrayMesh:
	var a := _empty()
	_box(a, Vector3(0, 2.4, 0), Vector3(0.24, 4.8, 0.24), SceneryPalette.TIMBER, 0.9)
	_box(a, Vector3(1.05, 4.1, 0), Vector3(1.9, 1.3, 0.14), SceneryPalette.PAINT, 1.0)
	return _mesh(a)


# A shut gate across a road, 7 m wide across x.
static func _barrier() -> ArrayMesh:
	var a := _empty()
	for side in [-1.0, 1.0]:
		_box(a, Vector3(side * 3.4, 0.7, 0), Vector3(0.45, 3.0, 0.45), SceneryPalette.BARK, 0.9)   # driven in
	for h in [0.6, 1.25, 1.9]:
		_box(a, Vector3(0, h, 0), Vector3(6.8, 0.22, 0.16), SceneryPalette.TIMBER, 1.0)
	_box(a, Vector3(0, 1.25, -0.1), Vector3(7.0, 0.2, 0.1), SceneryPalette.TIMBER, 0.9, Basis(Vector3.BACK, 0.19))
	_box(a, Vector3(0, 1.55, -0.18), Vector3(1.2, 0.9, 0.08), SceneryPalette.PAINT, 1.0)
	return _mesh(a)


# A long white awning on posts where the sick are nursed.
static func _sick_house() -> ArrayMesh:
	var a := _empty()
	for x in [-3.2, 0.0, 3.2]:
		for z in [-1.7, 1.7]:
			_box(a, Vector3(x, 1.2, z), Vector3(0.2, 2.4, 0.2), SceneryPalette.TIMBER, 0.85)
	for side in [-1.0, 1.0]:
		_box(a, Vector3(0, 2.85, side * 0.95), Vector3(7.2, 0.12, 2.2), SceneryPalette.CLOTH, 1.0, Basis(Vector3.RIGHT, side * 0.45))
	for x in [-2.2, 0.0, 2.2]:
		_box(a, Vector3(x, 0.3, 0), Vector3(0.9, 0.4, 2.2), SceneryPalette.ROPE, 0.9)
	return _mesh(a)


static func _empty() -> Array:
	return [PackedVector3Array(), PackedVector3Array(), PackedColorArray(), PackedInt32Array()]


static func _box(a: Array, at: Vector3, size: Vector3, slot: int, shade: float, turn := Basis.IDENTITY, motion := 0.0) -> void:
	var box := BoxMesh.new()
	box.size = size
	_add(a, box.get_mesh_arrays(), Transform3D(turn, at), slot, shade, motion)


static func _drum(a: Array, at: Vector3, bottom: float, top: float, height: float, slot: int, shade: float, motion := 0.0) -> void:
	var drum := CylinderMesh.new()
	drum.bottom_radius = bottom
	drum.top_radius = top
	drum.height = height
	drum.radial_segments = 9
	drum.rings = 0
	_add(a, drum.get_mesh_arrays(), Transform3D(Basis.IDENTITY, at), slot, shade, motion)


static func _add(a: Array, part: Array, place: Transform3D, slot: int, shade: float, motion: float) -> void:
	var verts: PackedVector3Array = a[0]
	var normals: PackedVector3Array = a[1]
	var colours: PackedColorArray = a[2]
	var index: PackedInt32Array = a[3]
	var from := verts.size()
	var part_normals: PackedVector3Array = part[Mesh.ARRAY_NORMAL]
	var points: PackedVector3Array = part[Mesh.ARRAY_VERTEX]
	for i in points.size():
		verts.append(place * points[i])
		normals.append(place.basis * part_normals[i])
		colours.append(Color(slot / 15.0, shade, motion, 1.0))
	for i in (part[Mesh.ARRAY_INDEX] as PackedInt32Array):
		index.append(from + i)
	a[0] = verts
	a[1] = normals
	a[2] = colours
	a[3] = index


static func _mesh(a: Array) -> ArrayMesh:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = a[0]
	arrays[Mesh.ARRAY_NORMAL] = a[1]
	arrays[Mesh.ARRAY_COLOR] = a[2]
	arrays[Mesh.ARRAY_INDEX] = a[3]
	var out := ArrayMesh.new()
	out.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return out
