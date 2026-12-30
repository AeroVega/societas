# The water mill and the windmill (the technology web's seventh phase), built here from a few boxes and
# drums rather than in Blender. They follow the scenery's conventions (assets/art/src/societas_art.py):
# metres, standing on y = 0, the front toward -Z, and each corner's colour a palette slot (r = slot / 15)
# with a baked shade (g). SceneryAssets takes them in as "mills/water" and "mills/wind".
class_name MillMeshes
extends RefCounted


static func all() -> Dictionary:
	var out := {}
	var made := {"water": _water(), "wind": _wind()}
	for name in made:
		for lod in ["LOD0", "LOD1"]:
			out["mills/%s/%s" % [name, lod]] = made[name]
	return out


# A stone-footed timber mill house, thatched, with a tall wheel on the side that faces its water.
static func _water() -> ArrayMesh:
	var a := _empty()
	_box(a, Vector3(0, 0.0, 1.0), Vector3(6.4, 2.4, 5.0), SceneryPalette.STONE, 0.8)
	_box(a, Vector3(0, 2.6, 1.0), Vector3(6.0, 2.8, 4.6), SceneryPalette.TIMBER, 1.0)
	for side in [-1.0, 1.0]:
		_box(a, Vector3(0, 4.8, 1.0 + side * 1.25), Vector3(6.8, 0.35, 3.1), SceneryPalette.THATCH, 1.0, Basis(Vector3.RIGHT, side * 0.62))
	_box(a, Vector3(2.0, 1.9, -1.32), Vector3(1.1, 2.0, 0.1), SceneryPalette.CHAR, 0.7)
	# The wheel: paddles on a rim, spokes to the axle, turning edge-on to the house front.
	var hub := Vector3(-1.2, 2.1, -2.1)
	_box(a, hub + Vector3(0, 0, 0.45), Vector3(0.35, 0.35, 1.4), SceneryPalette.BARK, 0.8)
	for k in 12:
		var turn := Basis(Vector3.BACK, TAU * k / 12.0)
		_box(a, hub + turn * Vector3(0, 2.15, 0), Vector3(0.9, 0.16, 1.0), SceneryPalette.TIMBER, 0.95, turn)
		_box(a, hub + turn * Vector3(0.0, 1.9, 0), Vector3(1.0, 0.2, 0.2), SceneryPalette.BARK, 0.9, turn)
		if k % 2 == 0:
			_box(a, hub + turn * Vector3(0, 0.95, 0), Vector3(0.16, 1.9, 0.16), SceneryPalette.BARK, 0.9, turn)
	return _mesh(a)


# A tapering daub tower under a thatched cap, with four cloth sails on its front.
static func _wind() -> ArrayMesh:
	var a := _empty()
	_drum(a, Vector3(0, 0.4, 0), 2.6, 2.5, 0.8, SceneryPalette.STONE, 0.8)
	_drum(a, Vector3(0, 4.0, 0), 2.35, 1.6, 6.4, SceneryPalette.DAUB, 1.0)
	_drum(a, Vector3(0, 7.9, 0), 2.0, 0.1, 1.5, SceneryPalette.THATCH, 1.0)
	_box(a, Vector3(0, 1.6, -2.3), Vector3(1.0, 1.8, 0.2), SceneryPalette.CHAR, 0.7)
	var hub := Vector3(0, 6.6, -2.2)
	_box(a, hub + Vector3(0, 0, 0.45), Vector3(0.4, 0.4, 1.3), SceneryPalette.BARK, 0.8)
	for k in 4:
		var turn := Basis(Vector3.BACK, TAU * (k + 0.5) / 4.0)
		_box(a, hub + turn * Vector3(0, 2.4, -0.2), Vector3(0.18, 4.8, 0.18), SceneryPalette.TIMBER, 0.95, turn)
		_box(a, hub + turn * Vector3(0.55, 2.8, -0.2), Vector3(0.95, 3.8, 0.07), SceneryPalette.CLOTH, 1.0, turn)
	return _mesh(a)


static func _empty() -> Array:
	return [PackedVector3Array(), PackedVector3Array(), PackedColorArray(), PackedInt32Array()]


static func _box(a: Array, at: Vector3, size: Vector3, slot: int, shade: float, turn := Basis.IDENTITY) -> void:
	var box := BoxMesh.new()
	box.size = size
	_add(a, box.get_mesh_arrays(), Transform3D(turn, at), slot, shade)


static func _drum(a: Array, at: Vector3, bottom: float, top: float, height: float, slot: int, shade: float) -> void:
	var drum := CylinderMesh.new()
	drum.bottom_radius = bottom
	drum.top_radius = top
	drum.height = height
	drum.radial_segments = 9
	drum.rings = 0
	_add(a, drum.get_mesh_arrays(), Transform3D(Basis.IDENTITY, at), slot, shade)


static func _add(a: Array, part: Array, place: Transform3D, slot: int, shade: float) -> void:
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
		colours.append(Color(slot / 15.0, shade, 0.0, 1.0))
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
