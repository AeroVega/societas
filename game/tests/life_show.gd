# Models of the age of life side by side, to judge them by themselves: a scene for life_lab.gd.
extends LifeScene


func build() -> void:
	var names := String(part["make"]).split(",")
	stage_set()
	var day := LifeCasting.air(world, -50.0, 40.0)
	sheet(func(_x, _z): return 0.0, ground_mat(SAND, GRAVEL, {"mixed": 0.2}), 40.0, 20)
	var m := mat("life_swim", {"gloss": 0.55, "reach": 0.04, "beat": 4.0, "sway": 0.03})
	var across := ceili(sqrt(names.size() * 1.6))
	var turning := []
	for i in names.size():
		var mesh := LifeStage.model(names[i].get_slice("/", 0), names[i].get_slice("/", 1))
		var box := mesh.get_aabb()
		var size := 1.0 / maxf(box.size.x, maxf(box.size.y, box.size.z))
		var pivot := Node3D.new()
		_set.add_child(pivot)
		pivot.position = Vector3((i % across - (across - 1) * 0.5) * 1.25, 0.55 + (i / across) * 1.05, 0)
		stand(mesh, mat("life_jelly") if names[i].ends_with("Jelly") else m, Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * size), -box.get_center() * size), pivot)
		turning.append(pivot)
	var rows := ceili(names.size() / float(across))
	var back := maxf(across * 1.25 / 1.05, rows * 1.05 / 0.58) + 0.6
	shot(0.0, {"look": {"sky": day["sky"], "sun": day["sun"], "sky_light": 1.0, "fill": 0.2, "ssao": 0.1}, "fov": 32.0, "eye": [[0.0, Vector3(0, rows * 0.55 + 0.5, back)]], "at": [[0.0, Vector3(0, rows * 0.52, 0)]], "sway": 0.0,
		"step": func(u: float, _d: float) -> void:
			for p: Node3D in turning:
				p.basis = Basis(Vector3.RIGHT, 0.35) * Basis(Vector3.UP, u)})
