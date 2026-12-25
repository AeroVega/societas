# The named save slots, newest first, each with its name, when it was saved,
# how old the planet is and how it started. Used by the title screen and the
# pause menu. Only the slots' headers are read.
class_name LoadPanel
extends PanelContainer

signal slot_chosen(slot: String)
signal closed

var _list: VBoxContainer
var _title := "Load game"
var _action := "Load"


func _init(title := "Load game", action := "Load") -> void:
	_title = title
	_action = action


func _ready() -> void:
	theme_type_variation = "DialogPanel"
	GildedOrnament.decorate(self, "dialog")
	custom_minimum_size = Vector2(640, 460)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	add_child(box)
	box.add_child(UiTheme.heading(_title, ShellTheme.TITLE))
	box.add_child(GildedOrnament.divider("arc"))
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 8)
	scroll.add_child(_list)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_child(UiTheme.button("Back", func(): closed.emit()))
	box.add_child(row)
	refresh()


func refresh() -> void:
	if _list == null:
		return
	for c in _list.get_children():
		c.queue_free()
	var slots: Array = Game.list_slots()
	if slots.is_empty():
		_list.add_child(UiTheme.note(Controls.text("No saves yet. Save from the pause menu ({cancel}) during play.")))
		return
	for info in slots:
		_list.add_child(_slot_row(info))


func _slot_row(info: Dictionary) -> Control:
	var panel := PanelContainer.new()
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	panel.add_child(row)
	var text := VBoxContainer.new()
	text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var name := Label.new()
	name.text = String(info.get("name", info.get("slot", "")))
	name.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 1)
	text.add_child(name)
	if info.get("ok", false):
		var when := "%s  ·  planet age %s" % [info.get("saved_at", ""), Game.format_age(info.get("time_years", 0.0))]
		text.add_child(UiTheme.note(when))
		text.add_child(UiTheme.note(String(info.get("summary", ""))))
	else:
		var bad := UiTheme.note("Can't be read: %s" % info.get("error", "unknown error"))
		bad.add_theme_color_override("font_color", UiTheme.WARN)
		text.add_child(bad)
	row.add_child(text)
	var go := UiTheme.button(_action, func(): slot_chosen.emit(String(info["slot"])))
	go.disabled = not info.get("ok", false)
	go.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(go)
	return panel
