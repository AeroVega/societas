# The worldbuilder's hand (Reimagine Part One): every tool that shapes the
# planet on the globe, before the age of life. One table says what each tool
# is, how it is used and what can be set about it; the toolbox
# (scripts/ui/toolbox.gd), the keys, the pointer's tip and the marks on the
# globe (scripts/ui/hand_marks.gd) all read it. The hand turns the pointer
# into orders for the simulation, which checks them and keeps the undo steps.
class_name WorldHand
extends RefCounted

signal changed   # another tool, or another setting
signal raising(at: Vector3)

# How a tool is used: held and drawn like a brush; along a path drawn freehand;
# at a place clicked; at a place, dragged to aim; from a place to another.
enum { BRUSH, PATH, PLACE, AIM, PULL }

# A page of the toolbox -> its tools, in the order of the number keys.
const PAGES := {
	"land": ["raise", "smooth", "roughen", "flatten", "move", "valley", "ridge", "plateau", "weather", "lower"],
	"water": ["river", "basin", "strait", "bridge", "delta"],
	"climate": ["warmer", "cooler", "wetter", "drier", "lift", "paler", "darker", "natural"],
	"geology": ["volcano", "plume", "age", "push", "split", "weld", "range", "rift"],
	"riches": ["deposit", "salt", "soil", "wild", "clear"],
	"events": ["impact", "moon"],
}

# name, gesture, its settings (the first is its size, the second its strength), what it does.
const TOOLS := {
	"raise": ["Raise", BRUSH, ["size", "raise_m", "edge"], "Left-click or drag to raise the land."],
	"lower": ["Lower", BRUSH, ["size", "raise_m", "edge"], "Left-click or drag to lower the land."],
	"smooth": ["Smooth", BRUSH, ["size", "smooth", "edge"], "Left-click or drag to smooth the land."],
	"roughen": ["Roughen", BRUSH, ["size", "roughen_m", "edge"], "Left-click or drag to break the land into hills."],
	"flatten": ["Flatten", BRUSH, ["size", "flatten", "edge", "level_m"], "Levels the land to the height where you press. Shift-left-click a place to keep its height, or set one below."],
	"move": ["Move", BRUSH, ["size"], "Drag the land itself: coasts and ranges slide with the pointer."],
	"valley": ["Valley", PATH, ["valley_km", "valley_m"], "Draw its course. The floor falls all the way, so water can follow it."],
	"ridge": ["Ridge", PATH, ["ridge_km", "ridge_m"], "Draw its crest. It parts the waters, and rain falls on the side the wind meets."],
	"plateau": ["Plateau", PLACE, ["area_km", "plateau_m", "area_edge"], "Click to lift a tableland with ragged scarps."],
	"weather": ["Weather", PLACE, ["area_km", "wear_m"], "Click to let rain and rivers wear the land here, a long age at once."],
	"river": ["River", PATH, ["river_km", "river_m"], "Draw from high ground to the sea, a lake or lower land. The bed is cut; the rain above it decides how much water comes."],
	"basin": ["Basin", PLACE, ["area_km", "basin_m", "area_edge"], "Click to sink a basin. Rain fills it to a lake where enough falls; below the sea and open to it, it is a gulf."],
	"strait": ["Strait", PATH, ["strait_km", "strait_m"], "Draw from sea to sea to cut the land between. Currents find the way through."],
	"bridge": ["Land bridge", PATH, ["strait_km", "bridge_m"], "Draw from coast to coast to raise land out of the sea, and part the waters."],
	"delta": ["Delta", PLACE, ["delta_km", "delta_m"], "Click a coast, best at a river's mouth, to build low ground out into the sea."],
	"warmer": ["Warmer", PLACE, ["influence_km", "influence", "fade"], "Click to warm a region for a time."],
	"cooler": ["Cooler", PLACE, ["influence_km", "influence", "fade"], "Click to cool a region for a time."],
	"wetter": ["Wetter", PLACE, ["influence_km", "influence", "fade"], "Click to bring rain to a region for a time."],
	"drier": ["Drier", PLACE, ["influence_km", "influence", "fade"], "Click to hold the rain back from a region for a time."],
	"lift": ["Lift", PLACE, ["influence_km"], "Click to end the influences that reach here."],
	"paler": ["Paler", PLACE, ["colour_km", "colour"], "Click to bleach the ground: pale land throws sunlight back and stays cooler. It lasts."],
	"darker": ["Darker", PLACE, ["colour_km", "colour"], "Click to darken the ground: dark land drinks sunlight and warms. It lasts."],
	"natural": ["Natural", PLACE, ["colour_km", "colour"], "Click to give the ground its own colour back."],
	"volcano": ["Volcano", PLACE, ["volcano_km", "volcano_m", "volcano_years", "form"], "Click to open a vent. Its first lava is out at once; the mountain grows as time runs."],
	"plume": ["Plume", PLACE, [], "Click to start a mantle plume, or click one to end it. It stays while the plate drifts over it, so time leaves a chain of islands."],
	"age": ["Volcanic age", PLACE, [], "Click to flood a province with lava. For 3 million years it gives off gas: ash cools first, then carbon dioxide warms."],
	"push": ["Push", PULL, ["push_mm"], "Drag from a plate toward where it should go. Where plates close, ranges and arcs rise; where they part, rifts open."],
	"split": ["Split", PULL, [], "Drag along the line where a plate should break in two. The halves drift apart."],
	"weld": ["Weld", PLACE, [], "Click a plate to join it to the neighbour it shares the longest edge with."],
	"range": ["Raise a range", PULL, ["push_mm"], "Drag across a plate, then run time: the halves close on the line and mountains rise."],
	"rift": ["Open a rift", PULL, ["push_mm"], "Drag across a plate, then run time: the halves part, and a rift or a new sea opens."],
	"deposit": ["Ore and stone", PLACE, ["riches_km", "", "mineral"], "Click land to lay a deposit."],
	"salt": ["Salt", PLACE, ["riches_km"], "Set what this land will hold when people arrive."],
	"soil": ["Soil", PLACE, ["riches_km", "soil"], "Click land to make its soil richer or poorer. Water and warmth still decide what grows."],
	"wild": ["Wild kinds", PLACE, ["riches_km", "", "wild"], "Click land to favour the ancestors of a plant or animal people can tame. It comes with life, where the climate suits it."],
	"clear": ["Clear", PLACE, ["riches_km"], "Click to take back what you placed or took away here."],
	"impact": ["Impact", AIM, ["body_km", "body_kms", "body_deg", "body"], "Click where it strikes, or press and drag to choose the way it flies."],
	"moon": ["Make a moon", PLACE, ["moon_mass", "moon_far"], "Once for each planet. Click where the young world strikes."],
}

# title, lowest, highest, on a log scale, first value, how it reads (say()).
const OPTIONS := {
	"size": ["Size", 8.0, 4000.0, true, 300.0, "across"],
	"raise_m": ["Height", 10.0, 3000.0, true, 250.0, "m"],
	"smooth": ["Strength", 0.05, 1.0, false, 0.5, "share"],
	"roughen_m": ["Relief", 10.0, 2000.0, true, 250.0, "m"],
	"flatten": ["Strength", 0.05, 1.0, false, 0.6, "share"],
	"edge": ["Edge", 0.0, 1.0, false, 0.15, "edge"],
	"level_m": ["Height kept", -6000.0, 6000.0, false, 300.0, "sea"],
	"valley_km": ["Width", 4.0, 200.0, true, 14.0, "across"],
	"valley_m": ["Depth", 50.0, 4000.0, true, 700.0, "m"],
	"ridge_km": ["Width", 4.0, 200.0, true, 30.0, "across"],
	"ridge_m": ["Height", 50.0, 6000.0, true, 1800.0, "m"],
	"area_km": ["Size", 20.0, 2500.0, true, 160.0, "across"],
	"area_edge": ["Edge", 0.0, 1.0, false, 0.5, "edge"],
	"plateau_m": ["Height", 50.0, 6000.0, true, 1200.0, "m"],
	"wear_m": ["Depth worn", 20.0, 3000.0, true, 400.0, "m"],
	"basin_m": ["Depth", 50.0, 6000.0, true, 900.0, "m"],
	"river_km": ["Valley width", 4.0, 60.0, true, 8.0, "across"],
	"river_m": ["Cut", 20.0, 2500.0, true, 250.0, "m"],
	"strait_km": ["Width", 4.0, 200.0, true, 45.0, "across"],
	"strait_m": ["Depth", 50.0, 4000.0, true, 400.0, "m"],
	"bridge_m": ["Height", 20.0, 2500.0, true, 220.0, "m"],
	"delta_km": ["Reach", 20.0, 400.0, true, 80.0, "across"],
	"delta_m": ["Height", 10.0, 120.0, true, 25.0, "m"],
	"influence_km": ["Size", 100.0, 5000.0, true, 900.0, "across"],
	"influence": ["Strength", 0.05, 1.0, false, 0.6, "share"],
	"fade": ["Fades over", 1.0e3, 2.0e7, true, 1.0e6, "years"],
	"colour_km": ["Size", 30.0, 3000.0, true, 400.0, "across"],
	"colour": ["Strength", 0.05, 1.0, false, 0.7, "share"],
	"volcano_km": ["Size", 12.0, 400.0, true, 75.0, "across"],
	"volcano_m": ["Height", 200.0, 9000.0, true, 3800.0, "m"],
	"volcano_years": ["Builds over", 1.0e3, 5.0e7, true, 1.0e6, "years"],
	"push_mm": ["Speed", 10.0, 100.0, false, 50.0, "mm"],
	"riches_km": ["Size", 10.0, 1500.0, true, 90.0, "across"],
	"soil": ["Richness", -0.9, 1.0, false, 0.6, "soil"],
	"body_km": ["Size of the body", 0.8, 250.0, true, 10.0, "km"],
	"body_kms": ["Speed", 5.0, 72.0, false, 20.0, "kms"],
	"body_deg": ["Angle", 8.0, 90.0, false, 45.0, "deg"],
	"moon_mass": ["Size of the moon", 0.2, 2.4, false, 1.0, "moons"],
	"moon_far": ["Distance", 20.0, 90.0, false, 60.0, "radii"],
	# Picked from a few: [title, names]; the resources' names come from the simulation.
	"form": ["Kind", ["Shield", "Cone", "Caldera", "Lava field"]],
	"body": ["Made of", ["Stone", "Iron", "Ice"]],
	"mineral": ["Which", []],
	"wild": ["Which", []],
}

# A volcano's kinds differ in shape: choosing one sets the size and height it is known for.
const FORM_SHAPES := [[75.0, 3800.0], [22.0, 3200.0], [40.0, 1500.0], [230.0, 500.0]]
# Bodies worth throwing: name, made of, km, km/s, degrees.
const BODIES := [["Meteorite", 1, 1.2, 18.0, 50.0], ["Comet", 2, 7.0, 50.0, 40.0], ["Grazing stone", 0, 9.0, 16.0, 9.0],
	["Dinosaur killer", 0, 12.0, 20.0, 60.0], ["Basin maker", 0, 75.0, 22.0, 55.0]]

const RESOURCE_KIND := {"deposit": 1, "salt": 2, "wild": 4, "soil": 6}   # sim/modes.h ResourceKind
const SCULPT := {"raise": 0, "lower": 1, "smooth": 2, "roughen": 3, "flatten": 4}
const PATHS := {"valley": 0, "ridge": 1, "river": 2, "strait": 3, "bridge": 4}
const AREAS := {"basin": 0, "plateau": 1, "delta": 2, "weather": 3}
const INFLUENCES := {"warmer": 0, "cooler": 1, "wetter": 2, "drier": 3, "lift": -1}
const COLOURS := {"paler": 0, "darker": 1, "natural": 2}
# Which of the ages' tools (sim/ages.h AgeTool) each tool of the hand is.
const AGE_TOOLS := {
	"raise": "ground", "lower": "ground", "smooth": "ground", "roughen": "ground", "flatten": "ground", "move": "ground",
	"valley": "path", "ridge": "path", "river": "path", "strait": "path", "bridge": "path",
	"plateau": "area", "weather": "area", "basin": "area", "delta": "area",
	"warmer": "influence", "cooler": "influence", "wetter": "influence", "drier": "influence", "lift": "influence",
	"paler": "ground_colour", "darker": "ground_colour", "natural": "ground_colour",
	"volcano": "volcano", "plume": "plates", "age": "volcanic_age",
	"push": "plates", "split": "plates", "weld": "plates", "range": "plates", "rift": "plates",
	"deposit": "endow", "salt": "endow", "soil": "endow", "wild": "endow", "clear": "endow",
	"impact": "impact", "moon": "moon",
}
const PLATES := {"push": 0, "split": 1, "weld": 2, "plume": 3, "range": 4, "rift": 5}
const MOVE_MAX_KM := 2500.0     # each step of the move resamples every cell under it
const MOVE_STEP_MS := 100       # the Move tool's drag, at most ten steps a second
# How each gesture is made, shown beside the pointer and in the toolbox.
const GESTURE_WORDS := {BRUSH: "Left-click once, hold to repeat or drag to paint", PATH: "Left-drag at least 20 km, then release",
	PLACE: "Click once", AIM: "Click, or drag to aim", PULL: "Drag across, then let go"}
# Sizes for one click, [broad, local, fine], in the tool's own size setting.
const DETAIL := {"size": [300.0, 40.0, 12.0], "area_km": [160.0, 50.0, 24.0], "valley_km": [14.0, 8.0, 4.0],
	"ridge_km": [30.0, 14.0, 6.0], "river_km": [14.0, 8.0, 4.0], "delta_km": [80.0, 40.0, 20.0], "strait_km": [45.0, 16.0, 6.0]}
const DETAIL_NAMES := ["Broad", "Local", "Fine"]

var main: Node
var tool := ""                  # what is in the hand ("" for nothing)
var page := "land"              # the page whose tools the number keys pick
var values := {}                # setting -> value
var flipped := false            # Resource removal only
var sample_level := true        # Flatten: to the height where the stroke began
var minerals: Array = []        # [{good, name}]
var wild_kinds: Array = []
var points := PackedVector3Array()   # the path or the pull being drawn
var hover := Vector3.ZERO       # where the pointer is on the globe
var _open := false              # a gesture is under way
var _layer_before := -1         # the layer the plate map took the place of, put back with the tool
var _last := Vector3.ZERO
var _last_ms := 0
var _level := 0.0
var _brush := BrushEngine.new()
var _begun := false             # the simulation has been told a stroke is open
var _told := ""                 # the refusal already said in this gesture
var seen := {"state": BrushCheck.OK, "reason": ""}   # the last verdict shown beside the pointer


func _init(main_node: Node) -> void:
	main = main_node
	for k in OPTIONS:
		values[k] = OPTIONS[k][4] if OPTIONS[k].size() > 2 else 0
	var rules: Dictionary = SimCore.shaping_rules()
	minerals = rules["minerals"]
	wild_kinds = rules["wild"]
	var plates: Dictionary = SimCore.plate_rules()
	values["push_mm"] = float(plates["default_rate_mm"])


# --- What is in the hand -----------------------------------------------------------

func take(id: String) -> void:
	abort()
	if id != "" and not can_use(id):
		id = ""
	if id != tool:
		flipped = false
	tool = id
	if id != "":
		page = page_of(id)
	if id in PLATES:
		if main.globe.overlay != Globe.PLATES:
			_layer_before = main.globe.overlay
			main.set_overlay(Globe.PLATES)
	elif _layer_before >= 0:
		if main.globe.overlay == Globe.PLATES:
			main.set_overlay(_layer_before)
		_layer_before = -1
	changed.emit()


func toggle(id: String) -> void:
	take(id if tool != id else "")


# Nothing drawn, held or armed carries over to another planet.
func reset() -> void:
	_open = false
	_begun = false
	_brush.release()
	seen = BrushCheck.ok()
	points.clear()
	tool = ""
	flipped = false
	hover = Vector3.ZERO
	_layer_before = -1
	changed.emit()


func can_use(id: String) -> bool:
	return why_not(id) == ""


# Why a tool cannot be used now, in words ("" when it can). In the ages of life each chapter says
# which of them still work on a living world (sim/ages.h tool_rule).
func why_not(id: String) -> String:
	if main.locked() or not TOOLS.has(id):
		return "The world is its people's now."
	if id == "moon" and main.state.get("fate", {}).get("has_moon", false):
		return "This planet has its moon."
	var rule := age_rule(id)
	return String(rule["text"]) if not rule.is_empty() and not rule["allowed"] else ""


# What the chapter says of a tool: {allowed, limit, text}, empty outside the ages of life.
func age_rule(id: String) -> Dictionary:
	if not main.in_ages():
		return {}
	return main.state["journey"]["tools"].get(AGE_TOOLS.get(id, ""), {})


static func page_of(id: String) -> String:
	for p in PAGES:
		if id in PAGES[p]:
			return p
	return ""


static func title(id: String) -> String:
	return TOOLS[id][0] if TOOLS.has(id) else ""


static func gesture(id: String) -> int:
	return TOOLS[id][1] if TOOLS.has(id) else -1


# The settings of a tool, in order, without the gaps.
static func options_of(id: String) -> Array:
	return (TOOLS[id][2] as Array).filter(func(k): return k != "") if TOOLS.has(id) else []


func names_of(option: String) -> Array:
	match option:
		"mineral":
			return minerals.map(func(e): return String(e["name"]).capitalize())
		"wild":
			return wild_kinds.map(func(e): return String(e["name"]).capitalize())
	return OPTIONS[option][1]


func set_value(option: String, v: float) -> void:
	if OPTIONS[option].size() > 2:
		v = clampf(v, OPTIONS[option][1], OPTIONS[option][2])
	else:
		v = clampi(int(v), 0, names_of(option).size() - 1)
	values[option] = v
	if option == "form":
		values["volcano_km"] = FORM_SHAPES[int(v)][0]
		values["volcano_m"] = FORM_SHAPES[int(v)][1]
	if option == "level_m":
		sample_level = false
	changed.emit()


func take_body(i: int) -> void:
	values["body"] = BODIES[i][1]
	values["body_km"] = BODIES[i][2]
	values["body_kms"] = BODIES[i][3]
	values["body_deg"] = BODIES[i][4]
	if tool != "impact":
		take("impact")
	changed.emit()


# Move has a smaller maximum than the other brushes sharing the size slider.
func maximum(option: String) -> float:
	return MOVE_MAX_KM if tool == "move" and option == "size" else OPTIONS[option][2]


func setting(option: String) -> float:
	return minf(values[option], maximum(option))


func step(which: int, up: bool, factor := 1.12) -> bool:
	var keys: Array = TOOLS[tool][2] if TOOLS.has(tool) else []
	if which >= keys.size() or keys[which] == "":
		return false
	var o: Array = OPTIONS[keys[which]]
	var v := setting(keys[which])
	if up and v >= maximum(keys[which]):
		return true
	set_value(keys[which], v * (factor if up else 1.0 / factor) if o[3] else v + (o[2] - o[1]) * (0.05 if up else -0.05))
	return true


const PAIRS := {"raise": "lower", "lower": "raise", "smooth": "roughen", "roughen": "smooth"}


func flip() -> void:
	if tool in PAIRS:
		take(PAIRS[tool])
	elif tool in RESOURCE_KIND:
		flipped = not flipped
		changed.emit()


func flip_text() -> String:
	if tool in PAIRS:
		return "Left button: " + String(TOOLS[tool][0])
	if tool == "soil":
		return say("soil", -values["soil"] if flipped else values["soil"])
	if tool in RESOURCE_KIND:
		return "Takes it away" if flipped else "Adds it"
	return ""


# --- The pointer ---------------------------------------------------------------------

func sample_height(at: Vector3) -> void:
	set_value("level_m", main.sim.ground_height_m(at) - _sea())


# Only left presses reach the hand. The selected tool owns the whole stroke.
func press(at: Vector3) -> bool:
	if tool == "" or main.locked():
		return false
	abort()
	if at == Vector3.ZERO:
		return true
	_open = true
	if tool == "raise":
		raising.emit(at)
	_last = at
	_told = ""
	match gesture(tool):
		BRUSH:
			_level = main.sim.ground_height_m(at) if sample_level else float(values["level_m"]) + _sea()
			if tool == "move":
				_begin()
			else:
				for d in _brush.press(at):
					_dab(d[0], d[1])
		PATH, PULL, AIM:
			points = PackedVector3Array([at])
		PLACE:
			_open = false
			_place(at)
	return true


func drag(at: Vector3) -> void:
	if not _open:
		return
	if gesture(tool) == BRUSH and tool != "move":
		_brush.move(at)   # the work itself keeps the brush's own time, in hold()
		return
	if at == Vector3.ZERO:
		return
	var now := Time.get_ticks_msec()
	match gesture(tool):
		BRUSH:
			if now - _last_ms >= MOVE_STEP_MS and _last.distance_to(at) > 1e-5:
				main.sim.brush_drag(_last, at, setting("size"))
				_edited()
				_last = at
				_last_ms = now
		PATH:
			if points[-1].angle_to(at) * _planet_km() > maxf(3.0, float(values[options_of(tool)[0]]) * 0.5):
				points.append(at)
		PULL, AIM:
			points = PackedVector3Array([points[0], at])


# Each frame: a held brush keeps working, resting or moving.
func hold(delta: float) -> void:
	if _open and gesture(tool) == BRUSH and tool != "move":
		for d in _brush.tick(delta, hover, float(values["size"]), _planet_km()):
			_dab(d[0], d[1])


# The same last kilometre tolerance for the visible line, verdict and order.
func course(at: Vector3) -> PackedVector3Array:
	var way := points.duplicate()
	if not way.is_empty() and at != Vector3.ZERO and way[-1].angle_to(at) * _planet_km() > 1.0:
		way.append(at)
	return way


func release(at: Vector3) -> void:
	if not _open:
		return
	_open = false
	var drawn := course(at) if gesture(tool) == PATH else points
	points = PackedVector3Array()
	if at == Vector3.ZERO and drawn.size() > 1:
		at = drawn[-1]   # let go off the globe: where the pointer left it
	match gesture(tool):
		BRUSH:
			_end()
		PATH:
			var o := options_of(tool)
			if _refused(BrushCheck.check(self, tool, drawn[0], drawn, 0.0)):
				return
			if _previewing():
				main.water_preview.propose(tool, {"tool": PATHS[tool], "path": _thin(drawn, 60), "half_km": values[o[0]], "amount_m": values[o[1]]})
			elif main.sim.shape_path(PATHS[tool], _thin(drawn, 60), values[o[0]], values[o[1]]):
				_edited()
		PULL:
			if at == Vector3.ZERO or drawn[0].angle_to(at) < 0.01:
				_say("Drag across the globe: " + ("from a plate toward where it should go" if tool == "push" else "along the line"))
				return
			main.sim.edit_plates(PLATES[tool], drawn[0], at, values["push_mm"])
			_edited()
		AIM:
			main._guard_safe_point()
			main.throw_impactor(drawn[0], body_order(drawn[0], at))


# A gesture given up (Esc, the window lost, another tool): a stroke keeps what it did, as one step.
func abort() -> void:
	if _open and gesture(tool) == BRUSH:
		_end()
	_open = false
	points = PackedVector3Array()


func working() -> bool:
	return _open


# --- Orders ----------------------------------------------------------------------------

func _begin() -> void:
	if not _begun:
		main.sim.begin_stroke()
		_begun = true


# The brush stops at once; a stroke that changed nothing was never opened.
func _end() -> void:
	_brush.release()
	if _begun:
		main.sim.end_stroke()
		_begun = false
		_edited()


# A verdict that forbids the use: said once a gesture, and nothing is ordered.
func _refused(verdict: Dictionary) -> bool:
	if verdict["state"] == BrushCheck.OK:
		return false
	if String(verdict["reason"]) != _told:
		_told = verdict["reason"]
		Game.onboarding.note_refusal()
		_say(_told)
	return true


# What using the tool where the pointer is would come to.
func look(at: Vector3) -> Dictionary:
	if tool == "" or at == Vector3.ZERO or tool == "move":
		return BrushCheck.ok()
	if gesture(tool) == PATH:
		if not _open:
			return BrushCheck.ok()
		var way := course(at)
		return BrushCheck.check(self, tool, way[0], way, 0.0)
	var level := _level
	if not _open:
		level = main.sim.ground_height_m(at) if sample_level else float(values["level_m"]) + _sea()
	return BrushCheck.check(self, tool, at, PackedVector3Array(), level)


func _dab(at: Vector3, share: float) -> void:
	if _refused(BrushCheck.check(self, tool, at, PackedVector3Array(), _level)):
		return
	_begin()
	var strength := share
	match tool:
		"raise", "lower":
			strength *= float(values["raise_m"])
		"roughen":
			strength *= float(values["roughen_m"])
		"smooth":
			strength = 1.0 - pow(1.0 - minf(values["smooth"], 0.98), share)
		"flatten":
			strength = 1.0 - pow(1.0 - minf(values["flatten"], 0.98), share)
	main.sim.shape("sculpt", {"act": SCULPT[tool], "at": at, "radius_km": values["size"], "strength": strength,
		"hardness": values["edge"], "level": _level})
	_last = at
	_last_ms = Time.get_ticks_msec()
	_edited()


func _place(at: Vector3) -> void:
	if _refused(BrushCheck.check(self, tool, at, PackedVector3Array(), 0.0)):
		return
	if tool in AREAS:
		var o := options_of(tool)
		var order := {"act": AREAS[tool], "at": at, "radius_km": values[o[0]], "strength": values[o[1]], "hardness": values["area_edge"]}
		if _previewing():
			main.water_preview.propose(tool, {"area": order})
			return
		main.sim.shape("area", order)
	elif tool in INFLUENCES:
		main.sim.shape("influence", {"act": INFLUENCES[tool], "at": at, "radius_km": values["influence_km"],
			"strength": values["influence"], "level": values["fade"]})
	elif tool in COLOURS:
		main.sim.shape("ground", {"act": COLOURS[tool], "at": at, "radius_km": values["colour_km"], "strength": values["colour"]})
	elif tool in PLATES:
		main.sim.edit_plates(PLATES[tool], at, at, values["push_mm"])
	elif tool in RESOURCE_KIND:
		main.sim.shape("endow", {"act": RESOURCE_KIND[tool], "at": at, "radius_km": values["riches_km"], "add": not flipped or tool == "soil",
			"strength": (-values["soil"] if flipped else values["soil"]) if tool == "soil" else 0.0, "good": good()})
	else:
		match tool:
			"clear":
				main.sim.shape("endow", {"act": 0, "at": at, "radius_km": values["riches_km"], "good": -2})
			"volcano":
				main.sim.shape("volcano", {"act": values["form"], "at": at, "radius_km": values["volcano_km"],
					"strength": values["volcano_m"], "level": values["volcano_years"]})
			"age":
				main._guard_safe_point()
				main.sim.act(2, at)
			"moon":
				main._guard_safe_point()
				main.make_moon(at, moon_mass(), values["moon_far"])
				take("")
				return
	_edited()


func body_order(at: Vector3, toward: Vector3) -> Dictionary:
	return {"at": at, "kind": values["body"], "diameter_km": values["body_km"], "speed_kms": values["body_kms"],
		"angle_deg": values["body_deg"], "heading": heading(at, toward)}


# The way over the ground from one place toward another, from east toward north. A plain click
# leaves it to chance: each place has its own, so two craters are never cast from one mould.
static func heading(at: Vector3, toward: Vector3) -> float:
	var east := Vector3.UP.cross(at)
	if toward == Vector3.ZERO or at.angle_to(toward) < 0.004 or east.length() < 1e-4:
		return fposmod(at.x * 97.0 + at.y * 57.0 + at.z * 131.0, 1.0) * TAU
	east = east.normalized()
	return atan2(toward.dot(at.cross(east)), toward.dot(east))


# The moon in the planet's own mass.
func moon_mass() -> float:
	return float(values["moon_mass"]) * 0.0123


func good() -> int:
	match tool:
		"deposit":
			return int(minerals[int(values["mineral"])]["good"])
		"wild":
			return int(wild_kinds[int(values["wild"])]["good"])
	return -1


# The whole planet's water: metres of its sea, more or less.
func add_water(metres: float) -> void:
	main._guard_safe_point()
	main.sim.shape("water", {"strength": metres})
	_edited()


func set_gas(gas: int, bar: float) -> void:
	main._guard_safe_point()
	main.sim.shape("air", {"act": gas, "strength": bar})
	_edited()


# With the water preview open, a path or an area is proposed and forecast before it is made.
func _previewing() -> bool:
	return main.water_preview != null and main.water_preview.on


func _edited() -> void:
	main.last_edit_ms = Time.get_ticks_msec()


func _say(text: String) -> void:
	if main.ui:
		main.ui.flash(text)


func _planet_km() -> float:
	return main.state.get("params", {}).get("radius_km", 6371.0)


func _sea() -> float:
	return main.state.get("params", {}).get("ocean_level_m", 0.0)


func _length_km(path: PackedVector3Array) -> float:
	var km := 0.0
	for i in path.size() - 1:
		km += path[i].angle_to(path[i + 1]) * _planet_km()
	return km


# At most `most` points, evenly along the path, its ends kept.
func _thin(path: PackedVector3Array, most: int) -> PackedVector3Array:
	if path.size() <= most:
		return path
	var out := PackedVector3Array()
	var total := _length_km(path)
	var passed := 0.0
	for i in path.size():
		if i > 0:
			passed += path[i - 1].angle_to(path[i]) * _planet_km()
		if i == path.size() - 1 or passed >= total * out.size() / (most - 1):
			out.append(path[i])
	return out


# --- What it is about to do --------------------------------------------------------------

var _impact_plan_key := ""
var _impact_plan_cache := {}


func _cached_impact_plan(at: Vector3) -> Dictionary:
	var key := "%d|%.3f|%.3f|%.3f|%d|%.1f|%.1f|%.1f" % [
		int(main.state.get("terrain_serial", 0)), at.x, at.y, at.z,
		int(values.get("body", 0)), float(values.get("diameter_km", 0.0)),
		float(values.get("speed_kms", 0.0)), float(values.get("angle_deg", 0.0))]
	if key != _impact_plan_key:
		_impact_plan_key = key
		_impact_plan_cache = main.sim.plan_impact(body_order(at, Vector3.ZERO))
	return _impact_plan_cache


# The rings the tool would reach round a place: [km, how strongly to draw it].
func rings() -> Array:
	match gesture(tool):
		BRUSH:
			var r: float = setting("size")
			return [[r, 1.0], [r * lerpf(0.5, 0.95, values["edge"]), 0.35]] if tool != "move" else [[r, 1.0]]
		PATH:
			return [[values[options_of(tool)[0]], 1.0]]
		PULL:
			return [[60.0, 1.0]]
	match tool:
		"age":
			return [[700.0, 1.0]]
		"moon":
			return [[1200.0, 1.0]]
		"plume", "weld":
			return [[60.0, 1.0]]
		"impact":
			var p: Dictionary = _cached_impact_plan(hover)
			return [[float(p.get("crater_km", 0.0)) * 0.5, 1.0], [float(p.get("ejecta_km", 0.0)), 0.3]]
		"volcano":
			return [[values["volcano_km"], 1.0], [float(values["volcano_km"]) * 0.25, 0.35]]
	return [[values[options_of(tool)[0]], 1.0]]


# How the tool in hand is used, how wide it reaches and how strongly.
func use_text() -> String:
	var words := title(tool)
	if _previewing() and (tool in PATHS or tool in AREAS):
		words += " preview"
	elif _open and tool in SCULPT:
		words += " held"
	elif tool in RESOURCE_KIND and flipped and tool != "soil":
		words = "Remove " + words.to_lower()
	var set_to: PackedStringArray = []
	var options := options_of(tool)
	for i in mini(options.size(), 2):
		var o: Array = OPTIONS[options[i]]
		if o.size() > 2 and not (main.in_ages() and options[i] == "fade"):
			var value := setting(options[i])
			set_to.append(say(o[5], -value if flipped and options[i] == "soil" else value))
	return words if set_to.is_empty() else "%s · %s" % [words, " · ".join(set_to)]


# What the tool would do where the pointer is, in a line or two.
func preview_text(at: Vector3) -> String:
	if at == Vector3.ZERO or tool == "":
		return ""
	var sim = main.sim
	var above: float = sim.ground_height_m(at) - _sea()
	var here := "%s m %s" % [Part2Hud.num(absf(above)), "above the sea" if above >= 0.0 else "deep"]
	match tool:
		"raise", "lower", "smooth", "roughen", "move":
			return here
		"flatten":
			return "%s\nto %s" % [here, "this height" if sample_level and not _open else say("sea", _level - _sea() if _open else values["level_m"])]
		"valley", "ridge", "river", "strait", "bridge":
			if not _open:
				return here + _water_text(at) if tool in ["river", "valley"] else here
			var way := course(at)
			var words := "%.1f km drawn" % (floorf(_length_km(way) * 10.0) / 10.0)
			if tool in ["river", "valley"] and way.size() > 1:
				var change: float = sim.ground_height_m(way[-1]) - sim.ground_height_m(way[0])
				words += " · " + slope_text(change)
			return words
		"basin":
			return here + _water_text(at)
		"delta":
			return here if absf(above) < 60.0 else here + "\nbest at a coast"
		"paler", "darker", "natural", "warmer", "cooler", "wetter", "drier", "lift":
			var c: Dictionary = sim.cell_info(sim.cell_at(at))
			return "%.1f °C over a year, %s mm of rain" % [c.get("annual_temperature_c", 0.0), Part2Hud.num(c.get("annual_precipitation_mm", 0.0))]
		"volcano", "plume", "age":
			var v: Dictionary = sim.volcanic_setting(at)
			return "%s\n%s" % [here, v.get("text", "")]
		"salt":
			if above <= 0.0:
				return ""
			return "Salt source → %s" % ("remove" if flipped else "place")
		"deposit", "soil", "wild", "clear":
			if above <= 0.0:
				return ""
			var land: Dictionary = sim.cell_info(sim.cell_at(at))
			return "%s\n%s mm of rain a year" % [here, Part2Hud.num(land.get("annual_precipitation_mm", 0.0))]
		"impact":
			return impact_text(sim.plan_impact(body_order(points[0] if _open else at, Vector3.ZERO)))
	return ""


static func slope_text(change_m: float) -> String:
	if absf(change_m) <= 5.0:
		return "nearly level"
	return "%s %s m" % ["rises" if change_m > 0.0 else "falls", Part2Hud.num(absf(change_m))]


# Read the drainage cell, never infer a lake from the proposed depth.
func _water_text(at: Vector3) -> String:
	var water: Dictionary = main.sim.water_at(at)
	if water.is_empty() or water.get("behind", false):
		return "\nUpdating drainage…"
	if not water["land"]:
		return "\nSea floor · no lake" if tool == "basin" else "\nSea"
	if water.has("lake_km2"):
		return "\nLake · %s km²" % Part2Hud.num(water["lake_km2"])
	if water["river"]:
		return "\nRiver · %.2f km³ a year" % water["flow_km3"]
	return "\nRunoff · %s mm a year" % Part2Hud.num(water["runoff_mm"])


static func impact_text(p: Dictionary) -> String:
	if p.is_empty():
		return ""
	var parts: PackedStringArray = ["Crater %s km wide, %s m deep" % [Part2Hud.num(p["crater_km"]), Part2Hud.num(p["depth_m"])]]
	if p["dust_wm2"] < -2.0:
		parts.append("Dust dims the sun by %.0f W/m² for years" % absf(p["dust_wm2"]))
	if p["heat_wm2"] > 1.0:
		parts.append("then steam and gas warm for thousands of years")
	if p["water_m"] > 0.05:
		parts.append("brings water: the sea +%.1f m" % p["water_m"])
	return "%s\n%s" % [p["severity_name"], "\n".join(parts)]


# A value as the player reads it.
static func say(kind: String, v: float) -> String:
	match kind:
		"across":
			return "%s km across" % _figures(v * 2.0)
		"m":
			return "%s m" % Part2Hud.num(v)
		"sea":
			return "%s m %s" % [Part2Hud.num(absf(v)), "above the sea" if v >= 0.0 else "below the sea"]
		"share":
			return "%.0f%%" % (v * 100.0)
		"edge":
			return "soft" if v < 0.12 else ("gentle" if v < 0.4 else ("firm" if v < 0.75 else "sharp"))
		"years":
			return "%s years" % Part2Hud.num(v) if v < 1e6 else "%.1f million years" % (v / 1e6)
		"km":
			return "%s km" % _figures(v)
		"kms":
			return "%.0f km/s" % v
		"deg":
			return "straight down" if v > 88.0 else ("%.0f°, grazing" % v if v < 14.0 else "%.0f° from level" % v)
		"mm":
			return "%.0f mm a year" % v
		"moons":
			return "%.2f × the Moon" % v
		"radii":
			return "%.0f planet radii" % v
		"soil":
			return "as nature makes it" if absf(v) < 0.025 else "%.0f%% %s" % [absf(v) * 100.0, "richer" if v > 0.0 else "poorer"]
	return str(v)


# Two or three figures, as large as a slider can be read.
static func _figures(v: float) -> String:
	if v < 10.0:
		return "%.1f" % v
	var unit := 1.0 if v < 100.0 else (5.0 if v < 1000.0 else 50.0)
	return Part2Hud.num(roundf(v / unit) * unit)
