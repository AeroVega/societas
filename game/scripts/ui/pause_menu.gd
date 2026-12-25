# The pause menu (Esc during play): Resume, Save, Load, Options and Quit to
# title. Opening it pauses the simulation; closing it restores the previous
# pause state.
class_name PauseMenu
extends Control

var main: Node
var _menu: PanelContainer
var _overlay: CenterContainer
var _was_paused := false
var is_open := false  # visible stays true while the menu fades out
var _dim: ColorRect
var _revert_button: Button
var _before_life_button: Button


func setup(main_node: Node) -> void:
	main = main_node
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	visible = false
	var dim := ColorRect.new()
	dim.color = Color(0, 0, 0, 0.55)
	dim.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(dim)
	_dim = dim
	_overlay = CenterContainer.new()
	_overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(_overlay)
	_menu = PanelContainer.new()
	_menu.theme_type_variation = "DialogPanel"
	GildedOrnament.decorate(_menu, "dialog")
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(320, 0)
	box.add_theme_constant_override("separation", 10)
	_menu.add_child(box)
	box.add_child(UiTheme.heading("Paused", ShellTheme.TITLE))
	box.add_child(GildedOrnament.divider("arc"))
	for item in [["Resume", close], ["Save game", _show_save], ["Load game", _show_load],
			["Revert to last safe point", _revert], ["Back to before the age of life", _before_life],
			["Options", _show_options], ["Quit to title", main.quit_to_title]]:
		var b := UiTheme.button(item[0], item[1])
		b.custom_minimum_size = Vector2(0, 38)
		if item[0] == "Resume":
			b.theme_type_variation = "PrimaryButton"
		box.add_child(b)
		if item[0].begins_with("Revert"):
			_revert_button = b
			b.tooltip_text = "Back to when the first warning sign of a runaway appeared (saved then, automatically)."
		elif item[0].begins_with("Back to before"):
			_before_life_button = b
			b.tooltip_text = "Back to your world as it was when you began the age of life (saved then, automatically), to begin again."
	_overlay.add_child(_menu)


func open() -> void:
	if is_open:
		return
	is_open = true
	_was_paused = main.state.get("paused", false)
	main.set_paused(true)
	_revert_button.disabled = not main.has_safe_point()
	_revert_button.tooltip_text = "No safe point saved yet: one is saved automatically when the first warning sign of a runaway appears." if _revert_button.disabled else "Back to when the first warning sign of a runaway appeared (saved then, automatically)."
	_before_life_button.disabled = not main.has_before_life_save()
	_before_life_button.tooltip_text = "Available once you begin the age of life (saved automatically before locking the planet)." if _before_life_button.disabled else "Back to your world as it was when you began the age of life (saved then, automatically), to begin again."
	_show(_menu)
	# The world dims as the menu settles in front of it.
	UiMotion.reveal(self, Vector2(0.5, 0.5), false)
	UiMotion.reveal(_menu)


func close() -> void:
	if not is_open:
		return
	is_open = false
	main.set_paused(_was_paused)
	UiMotion.conceal(self, Vector2(0.5, 0.5), false)


# Esc: back out of a sub-panel first, then close.
func back() -> void:
	if _menu.get_parent() == _overlay:
		close()
	elif OptionsPanel.close_page(_overlay):
		pass
	else:
		_show(_menu)


func _show(panel: Control) -> void:
	for c in _overlay.get_children():
		if c != _menu:
			c.queue_free()
		else:
			_overlay.remove_child(c)
	_overlay.add_child(panel)
	if is_open:
		UiMotion.reveal(panel)


func _revert() -> void:
	close()
	main.revert_to_safe_point()


func _before_life() -> void:
	close()
	main.return_to_worldbuilding()


func _show_save() -> void:
	var p := SavePanel.new(main)
	p.closed.connect(func(): _show(_menu))
	p.saved.connect(func(): close())
	_show(p)


func _show_load() -> void:
	var p := LoadPanel.new()
	p.slot_chosen.connect(func(slot):
		close()
		main.load_slot(slot))
	p.closed.connect(func(): _show(_menu))
	_show(p)


func _show_options() -> void:
	var p := OptionsPanel.new()
	p.closed.connect(func(): _show(_menu))
	_show(p)


func _exit_tree() -> void:
	# The menu panel is detached while a sub-panel shows; free it with us.
	if _menu and not _menu.is_inside_tree():
		_menu.queue_free()


func _gui_input(event: InputEvent) -> void:
	accept_event()  # the globe below never sees clicks while the menu is up
