# (being built)
class_name LifeStage
extends RefCounted

var main: Node

func setup(m: Node) -> void:
	main = m
func prepare(_c: Dictionary, _p: Dictionary) -> void: pass
func show_at(_a: float, _b: float) -> void: pass
func advance(_d: float) -> void: pass
func active() -> bool: return false
func leave(_now := false) -> void: pass
func hold(_on: bool) -> void: pass
func dismiss() -> void: pass
