# A held brush's clock (scripts/world_hand.gd). A press works once at full
# strength. Held past DELAY_S it goes on at RATE strengths a second, resting or
# moving, in whole steps of STEP_S, so what it lays down depends on the time
# held and never on the frame rate. A moving brush shares each step out along
# the way it travelled. It reads no input and gives no orders: it only says
# where to dab and how hard, so letting go stops it at once.
class_name BrushEngine
extends RefCounted

const DELAY_S := 0.2      # a click shorter than this is one dab
const STEP_S := 0.1
const RATE := 1.5         # full strengths a second while held
const SPACING := 0.3      # of the brush's radius: dabs along the way are no farther apart
const MAX_SPLIT := 16     # dabs a step at most, however fast the pointer flies
const MAX_BEHIND := 3     # steps made up after a long frame; the rest are let go

var active := false
var _clock := 0.0
var _trail := PackedVector3Array()   # the way since the last dab


# The first dab, as [place, share of the strength].
func press(at: Vector3) -> Array:
	active = true
	_clock = -DELAY_S
	_trail = PackedVector3Array([at])
	return [[at, 1.0]]


# Where the pointer went; Vector3.ZERO when it left the globe.
func move(at: Vector3) -> void:
	if not active:
		return
	if at == Vector3.ZERO:
		_trail.clear()   # nothing is painted across the gap
	elif _trail.is_empty() or _trail[-1].distance_squared_to(at) > 1e-12:
		_trail.append(at)


# The dabs due after `delta` seconds with the pointer at `at`.
func tick(delta: float, at: Vector3, radius_km: float, planet_km: float) -> Array:
	if not active:
		return []
	move(at)
	_clock += maxf(delta, 0.0)
	if _trail.is_empty():
		_clock = minf(_clock, 0.0)   # time off the globe is not saved up
		return []
	var steps := int((_clock + 1e-6) / STEP_S) if _clock > 0.0 else 0
	if steps <= 0:
		return []
	_clock -= steps * STEP_S
	steps = mini(steps, MAX_BEHIND)
	var length := 0.0
	for i in _trail.size() - 1:
		length += _trail[i].angle_to(_trail[i + 1])
	var count := clampi(ceili(length * planet_km / maxf(radius_km * SPACING, 1.0)), steps, MAX_SPLIT * steps)
	var share := RATE * STEP_S * steps / count
	var out: Array = []
	var leg := 0
	var before := 0.0
	for i in count:
		var want := length * (i + 1) / count
		while leg < _trail.size() - 2 and before + _trail[leg].angle_to(_trail[leg + 1]) < want:
			before += _trail[leg].angle_to(_trail[leg + 1])
			leg += 1
		var place := _trail[-1]
		if leg < _trail.size() - 1:
			var span := _trail[leg].angle_to(_trail[leg + 1])
			if span > 1e-6:
				place = _trail[leg].slerp(_trail[leg + 1], clampf((want - before) / span, 0.0, 1.0))
		out.append([place, share])
	_trail = PackedVector3Array([_trail[-1]])
	return out


func release() -> void:
	active = false
	_trail.clear()
