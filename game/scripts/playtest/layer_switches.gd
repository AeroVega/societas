# Parts of the picture a playtester can take away one at a time, to see which of them draws what is
# wrong. A layer's nodes are put on no render layer, so the views go on showing and hiding them as
# they always do and nothing has to know; rain and the near clouds are drawn within the air pass,
# which leaves them out itself.
class_name LayerSwitches
extends RefCounted

const LAYERS := [
	["air", "Air pass", "The sky, haze and near clouds drawn over the picture close in"],
	["rain", "Rain and storm", "Rain, storm light and lightning within the air pass"],
	["near_clouds", "Near clouds", "The clouds within the air pass, and their shadows"],
	["cloud_shell", "Cloud shell", "The clouds drawn round the globe, at 102 km"],
	["rim", "Atmosphere rim", "The planet's edge glow and the horizon's sky"],
	["globe", "Globe surface", "The whole planet's own surface"],
	["tiles", "Terrain tiles", "The detailed land streamed in close to"],
	["trees_near", "Trees: near models", ""],
	["trees_middle", "Trees: middle models", ""],
	["trees_cards", "Trees: far cards", ""],
	["rocks_plants", "Rocks and plants", "Rocks, ground cover and bank stones, at every distance"],
	["buildings", "Buildings and fields", "Every model of the settlements"],
	["roads", "Roads", "Near and far roads"],
	["crossings", "River crossings", "Bridges, ferries and fords"],
	["routes", "Routes on the land", "The society's route lines and the dots on them"],
	["trade_lines", "Trade lines", "The goods' routes"],
	["traffic", "Boats and wagons", "Goods on the move, boats, carts and people"],
	["symbols", "Map symbols", "Settlement symbols, marks and glyphs"],
	["borders", "Borders and land tint", ""],
	["falls", "Waterfalls", ""],
	["contact", "Contact shade", "The small shadows where things meet the ground"],
]

var main: Node
var off := {}   # layer id -> true
var _taken: Array = []   # [node, its render layers] for what is off now


static func ids() -> Array:
	return LAYERS.map(func(l: Array) -> String: return l[0])


func set_on(id: String, on: bool) -> void:
	if not id in ids() or on == not off.has(id):
		return
	if on:
		off.erase(id)
	else:
		off[id] = true
	_give_back()
	keep()


func all_on() -> void:
	off.clear()
	_give_back()
	keep()


# Every frame while a layer is off: tiles and models come and go.
func keep() -> void:
	main.air.leave_out(off.has("rain"), off.has("near_clouds"))
	for id in off:
		for root in _roots(id):
			_take(root)


func _take(node: Node) -> void:
	if node is VisualInstance3D and (node as VisualInstance3D).layers != 0:
		_taken.append([node, (node as VisualInstance3D).layers])
		(node as VisualInstance3D).layers = 0
	for c in node.get_children():
		_take(c)


func _give_back() -> void:
	for pair in _taken:
		if is_instance_valid(pair[0]):
			(pair[0] as VisualInstance3D).layers = pair[1]
	_taken.clear()


func _roots(id: String) -> Array:
	var view: SocietyView = main.society_view
	var globe: Globe = main.globe
	var found: Array = []
	match id:
		"air":
			found = [main.air]
		"cloud_shell":
			found = [globe._clouds]
		"rim":
			found = [globe.get_node_or_null("Atmosphere"), globe._horizon_sky]
		"globe":
			found = [globe._smooth, globe._cells]
		"tiles":
			found = [main.region_view._terrain]
		"trees_near", "trees_middle", "trees_cards", "rocks_plants":
			found = _scenery(view.scenery, id)
		"buildings":
			found = view.places._mmi.values()
		"roads":
			found = [view.places._far_roads, view.places._near_roads]
		"crossings":
			found = [view.crossings]
		"routes":
			found = [view._routes, view._traffic]
		"trade_lines":
			found = [view.trade._lines]
		"traffic":
			found = view.trade.get_children().filter(func(n: Node) -> bool: return n != view.trade._lines) + [view.town_activity]
		"symbols":
			found = [view._settlements, view.glyphs, view.get_node_or_null("Marks"), view.get_node_or_null("Volcanoes")]
		"borders":
			found = [view._territory, view._outline, view.get_node_or_null("PeoplesLand")]
		"falls":
			found = [main.falls_view]
		"contact":
			found = [main._land_contact]
	return found.filter(func(n) -> bool: return n != null)


static func _scenery(scenery: SceneryView, id: String) -> Array:
	var want: String = {"trees_near": "LOD0", "trees_middle": "LOD1", "trees_cards": "CARD"}.get(id, "")
	var out := []
	for held: Dictionary in [scenery._mmi, scenery._fmmi]:
		for key: String in held:
			var tree := SceneryView.class_of(key.get_slice("/", 0)) == SceneryView.CLASS_TREE
			if tree != (want == "") and (want == "" or key.get_file() == want):
				out.append(held[key])
	return out
