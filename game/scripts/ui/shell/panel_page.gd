# Whole-game UI: a page that holds one of the longer tools (Part2Hud.PANELS). The
# tool keeps its own content current; the page borrows it and gives it back.
#   args: panel
extends ShellPage


func setup(owner_shell: Control, page_args: Dictionary) -> void:
	super.setup(owner_shell, page_args)
	hosts = true


func title() -> String:
	return main.ui.part2.panel_title(args["panel"])


func subtitle() -> String:
	return main.ui.part2.panel_subtitle(args["panel"])


func preferred_width() -> float:
	return main.ui.part2.panel_width(args["panel"])


func key() -> Array:
	return main.ui.part2.panel_key(args["panel"])


func footer() -> Array[Control]:
	return main.ui.part2.panel_footer(args["panel"])


func build() -> void:
	main.ui.part2.lend_panel(args["panel"], self)


func leave() -> void:
	main.ui.part2.take_panel_back(args["panel"])
