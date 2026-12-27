# Turns what game/assets/art/src/wildlife.py wrote (build/wildlife/*.beast) into the game's models
# (game/assets/art/wildlife/*.res). tools/wildlife-assets.ps1 runs both.
# godot --headless --path game --script <absolute path of this file>
extends SceneTree

const MODEL := preload("res://scripts/wildlife/wildlife_model.gd")
const CUSTOM := (Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT) | (Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM1_SHIFT) \
	| (Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM2_SHIFT)
const COVERS := {"fur": 0, "feather": 1, "scale": 2, "hide": 3}      # as animal.gdshader counts them


func _initialize() -> void:
	var from := ProjectSettings.globalize_path("res://").path_join("../build/wildlife").simplify_path()
	var bad := 0
	# What the view knows of every animal before it has read any of the models.
	var book_path := "res://assets/art/wildlife/catalogue.res"
	var book: Resource = load(book_path) if ResourceLoader.exists(book_path) else MODEL.new()
	for file in DirAccess.get_files_at(from):
		if file.ends_with(".beast"):
			var info := _convert(from.path_join(file))
			if info.is_empty():
				bad += 1
			else:
				book.info[info.name] = info
	if ResourceSaver.save(book, book_path, ResourceSaver.FLAG_COMPRESS) != OK:
		bad += 1
	quit(1 if bad > 0 else 0)


func _part(raw: PackedByteArray, at: int, span: Array) -> PackedByteArray:
	return raw.slice(at + int(span[0]), at + int(span[0]) + int(span[1]))


func _convert(path: String) -> Dictionary:
	var raw := FileAccess.get_file_as_bytes(path)
	var at := raw.find(10)
	var head: Dictionary = JSON.parse_string(raw.slice(0, at).get_string_from_utf8())
	at += 1
	var model: Resource = MODEL.new()
	for level: Dictionary in head.levels:
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = _part(raw, at, level.pos).to_vector3_array()
		arrays[Mesh.ARRAY_NORMAL] = _part(raw, at, level.nor).to_vector3_array()
		arrays[Mesh.ARRAY_COLOR] = _part(raw, at, level.col).to_color_array()
		arrays[Mesh.ARRAY_TEX_UV] = _part(raw, at, level.uv).to_vector2_array()
		arrays[Mesh.ARRAY_CUSTOM0] = _part(raw, at, level.bone)
		arrays[Mesh.ARRAY_CUSTOM1] = _part(raw, at, level.weight)
		arrays[Mesh.ARRAY_CUSTOM2] = _part(raw, at, level.lie)
		if level.has("wrap"):
			arrays[Mesh.ARRAY_TEX_UV2] = _part(raw, at, level.wrap).to_vector2_array()
		arrays[Mesh.ARRAY_INDEX] = _part(raw, at, level.index).to_int32_array()
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, CUSTOM)
		if mesh.get_surface_count() != 1 or mesh.surface_get_array_len(0) != int(level.points):
			push_error("%s: the mesh did not take" % path)
			return {}
		model.lods.append(mesh)
	var bones: int = (head.bones as Array).size()
	var rows: int = int(head.poses[1]) / (bones * 48)
	var image := Image.create_from_data(bones * 3, rows, false, Image.FORMAT_RGBAF, _part(raw, at, head.poses))
	image.convert(Image.FORMAT_RGBAH)
	model.poses = image
	var clips := {}
	for clip in head.clips:
		clips[clip] = [int(head.clips[clip].at), float(head.clips[clip].seconds), float(head.clips[clip].stride)]
	var c: Array = head.pat_col
	model.info = {"name": head.name, "tall": float(head.high[1]), "back": float(head.tall), "long": float(head.long), "bones": bones, "clips": clips,
		"pattern": int(head.pattern), "pat_col": Color(c[0], c[1], c[2]), "pat_scale": float(head.pat_scale), "body": head.body,
		"span": float(head.get("span", 0.0)), "belly": float(head.get("belly", 0.0)), "sideways": bool(head.get("sideways", false)), "warm": bool(head.get("warm", false))}
	model.info["cover"] = COVERS[head.get("cover", "fur")]
	if head.has("head"):          # the middle of its head and how long it is, for a portrait
		model.info["head"] = Vector3(head.head[0], head.head[2], -head.head[1])
		model.info["head_long"] = float(head.head_long)
	if head.has("eye"):
		model.info["eye"] = Vector3(head.eye[0], head.eye[2], -head.eye[1])
	var out := "res://assets/art/wildlife/%s.res" % head.name
	var err := ResourceSaver.save(model, out, ResourceSaver.FLAG_COMPRESS)
	if err != OK:
		push_error("%s: %s" % [out, error_string(err)])
		return {}
	print("%s  %d kB" % [out.get_file(), FileAccess.get_file_as_bytes(out).size() / 1024])
	return model.info
