# Save to a named slot: type a name (or pick an existing slot to overwrite)
# and save. The simulation writes the file on its own thread.
class_name SavePanel
extends PanelContainer

signal saved
signal closed

var main: Node
var _name: LineEdit
var _list: VBoxContainer


func _init(main_node: Node) -> void:
	main = main_node


func _ready() -> void:
	theme_type_variation = "DialogPanel"
	GildedOrnament.decorate(self, "dialog")
	custom_minimum_size = Vector2(640, 420)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	add_child(box)
	box.add_child(UiTheme.heading("Save game", ShellTheme.TITLE))
	box.add_child(GildedOrnament.divider("arc"))
	var row := HBoxContainer.new()
	_name = LineEdit.new()
	_name.text = main.slot_name if main.slot_name != "" else "Planet " + Game.now_text().left(10)
	_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_name.text_submitted.connect(func(_t): _save())
	row.add_child(_name)
	row.add_child(ShellTheme.button("Save", _save, "PrimaryButton"))
	box.add_child(row)
	box.add_child(UiTheme.note("Saving under an existing name replaces that save."))
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_list)
	for info in Game.list_slots():
		if String(info["slot"]).begins_with(Game.AUTOSAVE_SLOT):
			continue
		var b := Button.new()
		b.text = "%s  (%s)" % [info.get("name", ""), info.get("saved_at", "")]
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		var slot_name: String = info.get("name", "")
		b.pressed.connect(func(): _name.text = slot_name)
		_list.add_child(b)
	var bottom := HBoxContainer.new()
	bottom.alignment = BoxContainer.ALIGNMENT_END
	bottom.add_child(UiTheme.button("Back", func(): closed.emit()))
	box.add_child(bottom)
	_name.grab_focus()
	_name.select_all()


func _save() -> void:
	var name := _name.text.strip_edges()
	if name == "":
		return
	main.save_to_slot(name)
	saved.emit()
