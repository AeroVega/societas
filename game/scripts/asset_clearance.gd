# World-space broad phase for physical assets. The grid is in drawn world
# units, so the same bounds work for tilted models and on either side of a tile.
class_name AssetClearance
extends RefCounted

var _step: float
var _buckets := {}
var _owners := {}


func _init(step: float) -> void:
	_step = step


# Whether anything stands in `bounds`, but for what `besides` put there.
func overlaps(bounds: AABB, besides := "") -> bool:
	var first := _cell(bounds.position)
	var last := _cell(bounds.end)
	for x in range(first.x, last.x + 1):
		for y in range(first.y, last.y + 1):
			for z in range(first.z, last.z + 1):
				var key := Vector3i(x, y, z)
				if not _buckets.has(key):
					continue
				for entry in _buckets[key]:
					if bounds.intersects(entry[1]) and entry[0] != besides:
						return true
	return false


func add(owner: String, bounds: AABB) -> void:
	if not _owners.has(owner):
		_owners[owner] = []
	_owners[owner].append(bounds)
	var first := _cell(bounds.position)
	var last := _cell(bounds.end)
	var entry := [owner, bounds]
	for x in range(first.x, last.x + 1):
		for y in range(first.y, last.y + 1):
			for z in range(first.z, last.z + 1):
				var key := Vector3i(x, y, z)
				if not _buckets.has(key):
					_buckets[key] = []
				_buckets[key].append(entry)


func remove(owner: String) -> void:
	if not _owners.has(owner):
		return
	for bounds: AABB in _owners[owner]:
		var first := _cell(bounds.position)
		var last := _cell(bounds.end)
		for x in range(first.x, last.x + 1):
			for y in range(first.y, last.y + 1):
				for z in range(first.z, last.z + 1):
					var key := Vector3i(x, y, z)
					if not _buckets.has(key):
						continue
					var bucket: Array = _buckets[key]
					for i in range(bucket.size() - 1, -1, -1):
						if bucket[i][0] == owner:
							bucket.remove_at(i)
					if bucket.is_empty():
						_buckets.erase(key)
	_owners.erase(owner)


func snapshot() -> AssetClearance:
	var frozen := AssetClearance.new(_step)
	for key in _buckets:
		frozen._buckets[key] = _buckets[key].duplicate()
	return frozen


# Every box, but for those of owners whose name begins with `leave`.
func export_boxes(leave := "") -> Array:
	var mins := PackedVector3Array()
	var sizes := PackedVector3Array()
	for owner: String in _owners:
		if leave != "" and owner.begins_with(leave):
			continue
		for b: AABB in _owners[owner]:
			mins.append(b.position)
			sizes.append(b.size)
	return [mins, sizes]


func _cell(point: Vector3) -> Vector3i:
	var p := point / _step
	return Vector3i(floori(p.x), floori(p.y), floori(p.z))


# MultiMesh uses rows of the basis with the origin in columns 3, 7 and 11.
static func transform_at(data: PackedFloat32Array, i: int) -> Transform3D:
	return Transform3D(Vector3(data[i], data[i + 4], data[i + 8]),
		Vector3(data[i + 1], data[i + 5], data[i + 9]),
		Vector3(data[i + 2], data[i + 6], data[i + 10]),
		Vector3(data[i + 3], data[i + 7], data[i + 11]))


# Sample a model's base at the corners and centre in planet directions.
static func footprint(xf: Transform3D, model: AABB) -> PackedVector3Array:
	var dirs := PackedVector3Array()
	for x in [model.position.x, model.end.x]:
		for z in [model.position.z, model.end.z]:
			dirs.append((xf * Vector3(x, model.position.y, z)).normalized())
	dirs.append((xf * (model.get_center() * Vector3(1.0, 0.0, 1.0))).normalized())
	return dirs


static func lod_bounds(near: MultiMeshInstance3D, far: MultiMeshInstance3D) -> AABB:
	var bounds := AABB()
	for node in [near, far]:
		if node != null and node.multimesh.mesh != null:
			var box: AABB = node.multimesh.mesh.get_aabb()
			bounds = bounds.merge(box) if bounds.has_surface() else box
	return bounds
