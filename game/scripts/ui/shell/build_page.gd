# Whole-game UI: shaping the planet, one group of controls at a time, with how
# hard the world will be always above them. The controls are the HUD's own
# (hud.gd _build_sections), borrowed while the page is open.
#   args: section
extends ShellPage

var _section: Control


func setup(owner_shell: Control, page_args: Dictionary) -> void:
	super.setup(owner_shell, page_args)
	hosts = true
	args["section"] = int(args.get("section", 0))


func title() -> String:
	return main.ui.SECTIONS[args["section"]][0]


func subtitle() -> String:
	return main.ui.SECTIONS[args["section"]][1]


# The next undo and redo, by name, always in view.
func footer() -> Array[Control]:
	return main.ui.toolbox.foot()


func key() -> Array:
	return [main.state.get("developer_mode", false)]


func tabs() -> Array[Control]:
	var out: Array[Control] = []
	for i in main.BUILD_TABS.size():
		var b := ShellTheme.button(main.BUILD_TABS[i], func(): shell.open("build", {"section": i}, "replace"), "TabButton")
		b.add_theme_font_size_override("font_size", ShellTheme.SMALL)
		Controls.tip(b, "%s ({tool_%d})" % [main.ui.SECTIONS[i][0], Controls.TOOL_BANK + i + 1])
		b.toggle_mode = true
		b.set_pressed_no_signal(i == args["section"])
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		out.append(b)
	return out


func build() -> void:
	main.ui.build_head.reparent(self, false)
	_section = main.ui._sections[args["section"]]
	_section.reparent(self, false)
	main.ui.toolbox.fill.call_deferred()   # its readings now, not at the next snapshot: time may be stopped


func leave() -> void:
	main.ui.build_head.reparent(main.ui.shelf, false)
	_section.reparent(main.ui.shelf, false)
