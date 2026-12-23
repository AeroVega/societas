# Whole-game UI: one district of the planet, before the age of life (and for
# developers after it): what it is, and why it is as warm and as wet as it is.
#   args: cell
extends ShellPage

var _info := {}
var _ruin := {}
var _water := {}    # SimCore.water_at, before the age of life


func title() -> String:
	if not _ruin.is_empty():
		return SocietyView.ruin_title(_ruin)
	if _info.is_empty():
		return "This place"
	return String(_info["biome_name"]) if _info["land"] else "Sea"


func subtitle() -> String:
	if _info.is_empty():
		return ""
	var lat: float = _info["latitude_deg"]
	var lon: float = _info["longitude_deg"]
	return "%.1f° %s, %.1f° %s, %s %s" % [absf(lat), "north" if lat >= 0.0 else "south", absf(lon), "east" if lon >= 0.0 else "west",
		"%s m" % Part2Hud.num(absf(_info["elevation_m"])), "high" if _info["elevation_m"] >= 0.0 else "deep"]


func key() -> Array:
	return [main.state.get("version", 0), main.sim.get_watched_explanation().get("cell", -1)]


func leave() -> void:
	main.selected_cell = -1
	main.globe.set_selected(-1)
	main.sim.set_watched_cell(-1)


func build() -> void:
	var cell := int(args["cell"])
	if main.selected_cell != cell:
		main.selected_cell = cell
		main.globe.set_selected(cell)
	main.sim.set_watched_cell(cell)
	_info = main.sim.cell_info(cell)
	if _info.is_empty():
		add_child(para("Nothing can be read here."))
		return
	# Ruins That Remain: a ruin says what it knows about itself first (how it ended, when, what is left).
	_ruin = SocietyView.ruin_on(main.state, cell)
	if not _ruin.is_empty():
		_tell_ruin()
	var box := section("")
	box.add_child(fact("Temperature over a year", "%.1f °C" % _info["annual_temperature_c"]))
	box.add_child(fact("Now", "%.1f °C" % _info["temperature_c"], ShellTheme.MUTED))
	box.add_child(fact("Rain over a year", "%s mm" % Part2Hud.num(_info["annual_precipitation_mm"])))
	box.add_child(fact("Ice or snow", "%.0f%%" % (_info["ice"] * 100.0)))
	box.add_child(fact("Wind", "%.0f m/s %s" % [Vector2(_info["wind_east_ms"], _info["wind_north_ms"]).length(),
		_toward(_info["wind_east_ms"], _info["wind_north_ms"])]))
	box.add_child(fact("What would grow", String(_info["biome_name"])))
	var ground: Dictionary = main.sim.ground_at(_info["direction"])
	if String(ground.get("text", "")) != "":
		box.add_child(small("The ground: " + String(ground["text"])))
	var relief: Dictionary = main.state.get("relief", {})
	if _info["elevation_m"] >= float(relief.get("max_height_m", 1e9)) - 1.0:
		box.add_child(small("Rock can stand no higher here: gravity's limit is %.1f km." % (float(relief["max_height_m"]) / 1000.0)))
	elif _info["elevation_m"] <= 1.0 - float(relief.get("max_depth_m", 1e9)):
		box.add_child(small("A basin can go no deeper here: gravity's limit is %.1f km." % (float(relief["max_depth_m"]) / 1000.0)))
	if not main.state.get("locked", false):
		_tell_water()
	var x: Dictionary = main.sim.get_watched_explanation()
	if int(x.get("cell", -1)) != cell:
		add_child(small("Working out why…"))
		return
	_why("Why it is this warm", x["temperature_parts"], "%+.1f °C", "%.1f °C" % x["temperature_c"])
	_why("Why this much rain falls", x["precipitation_parts"], "%+.0f mm", "%.0f mm a year" % x["precipitation_mm_yr"])
	add_child(small("The air here carries %.0f mm of water, %.0f%% of what it could hold." % [x["moisture_mm"], x["moisture_vs_saturation"] * 100.0]))


# The way its rain takes to the sea or a lake, lit on the map.
func lit_path() -> PackedVector3Array:
	return _water.get("way", PackedVector3Array()) if _water.get("land", false) else PackedVector3Array()


func _tell_water() -> void:
	_water = main.sim.water_at(_info["direction"])
	if not _water.get("land", false):
		return
	var box := section("Where its water goes")
	if _water.has("lake_km2"):
		box.add_child(fact("A salt lake" if _water["lake_salty"] else "A lake", "%s km², %.0f m deep" % [Part2Hud.num(_water["lake_km2"]), _water["lake_deep_m"]]))
	elif _water.get("river", false):
		box.add_child(fact("A river", "%.1f km³ a year" % _water["flow_km3"]))
	box.add_child(fact("Runs off here", "%s mm a year" % Part2Hud.num(_water["runoff_mm"])))
	if float(_water["basin_km2"]) > 0.0:
		box.add_child(fact("Land that drains through here", "%s km²" % Part2Hud.num(_water["basin_km2"])))
	box.add_child(small(("It ends in a lake with no way out, and dries or turns salt there." if _water.get("ends_in_lake", false) else "It reaches the sea.") + " The way is lit on the map."))


func _tell_ruin() -> void:
	var box := section("")
	box.add_child(para(String(_ruin.get("clue", ""))))
	for line in SocietyView.ruin_lines(_ruin):
		box.add_child(small(String(line)))
	if int(_ruin.get("kind", 0)) == 2:
		box.add_child(small("%s keep their village above the flood line, on the valley side." % sentence(String(_ruin.get("people_name", "its people")))))
	var record_id := int(_ruin.get("record", -1))
	if record_id >= 0:
		box.add_child(choice("Trace it in the record", "What ended it, and what caused that", "", func(): main.show_record_chain(record_id)))


# What adds and what takes away, each with its share as a bar, and the sum.
func _why(heading: String, parts: Array, fmt: String, total: String) -> void:
	var box := section(heading)
	var most := 0.001
	for p in parts:
		most = maxf(most, absf(p["value"]))
	for p in parts:
		var v: float = p["value"]
		var row := VBoxContainer.new()
		row.add_theme_constant_override("separation", 2)
		row.add_child(fact(String(p["name"]), fmt % v))
		row.add_child(meter(absf(v) / most, Color(0.90, 0.50, 0.30) if v >= 0.0 else Color(0.35, 0.60, 0.95)))
		box.add_child(row)
	var sum := fact("Together", total)
	(sum.get_child(0) as Label).add_theme_font_override("font", ShellTheme.bold())
	box.add_child(sum)


static func _toward(u: float, v: float) -> String:
	if Vector2(u, v).length() < 0.2:
		return "(calm)"
	var dirs := ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
	return "to the " + dirs[int(round(fposmod(atan2(v, u), TAU) / (TAU / 8.0))) % 8]
