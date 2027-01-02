# Equal Earth global cartographic projection (Savric et al., 2018) and exact
# 2D <-> 3D scale correspondence.
#
# Why Equal Earth for Societas's thematic maps:
# - Equal-area: population density, empire territories, biomes, rainfall and
#   ice cover are visually honest across latitudes (no Mercator polar inflation).
# - Pseudocylindrical with finite pole lines (cos(theta) = 0.5 at +-90 deg):
#   zero polar singularity, smooth horizontal panning at every latitude, clean
#   curved world frame that matches 16:9 displays (~2.05:1 aspect ratio).
# - Dynamic central meridian (center_lon): panning east/west rotates longitude
#   continuously so the antimeridian seam stays 180 deg opposite the focal view
#   and never blocks exploring a continent that straddles +-180 deg.
#
# Matches game/assets/shaders/equal_earth.gdshaderinc and Societas's Godot
# sphere convention: up = (cos(lat)*cos(lon), sin(lat), -cos(lat)*sin(lon)).
class_name MapProjection
extends RefCounted

const A1 := 1.340264
const A2 := -0.081106
const A3 := 0.000893
const A4 := 0.003796
const SQRT3 := 1.7320508075688772
const M := 0.8660254037844386          # sqrt(3) / 2
const THETA_MAX := PI / 3.0            # asin(M) at +-90 deg latitude
const Y_MAX := 1.3173627591574         # y(THETA_MAX)
const X_MAX := 2.7066353273218         # x(lat=0, dlon=PI)

# 3D <-> 2D angular scale correspondence (vertical half-FOV = 20 deg on globe).
const GLOBE_HALF_FOV := 0.3490658503988659    # deg_to_rad(20.0)
const GLOBE_SIN_HALF_FOV := 0.3420201433256687
const PLANET_FIT_DIST := 1.9                  # dist where whole hemisphere fills frame -> 2D scale 1.0
const PLANET_DIST := 2.2                      # whole-planet 3D distance (matches GameShell.PLANET)
const PLANET_HALF_ARC := 1.0954524372398      # asin((1 + 1.9) * sin(20 deg)) - 20 deg


static func wrap_lon(lon: float) -> float:
	var w := fposmod(lon + PI, TAU) - PI
	return w


# Unit direction on Godot's sphere -> Vector2(lat_rad, lon_rad).
static func dir_to_lat_lon(dir: Vector3) -> Vector2:
	if dir.length_squared() < 1e-12:
		return Vector2.ZERO
	var d := dir.normalized()
	return Vector2(asin(clampf(d.y, -1.0, 1.0)), atan2(-d.z, d.x))


# (lat_rad, lon_rad) -> unit direction on Godot's sphere.
static func lat_lon_to_dir(lat: float, lon: float) -> Vector3:
	var cl := cos(lat)
	return Vector3(cl * cos(lon), sin(lat), -cl * sin(lon))


static func _df(theta: float) -> float:
	var t2 := theta * theta
	var t6 := t2 * t2 * t2
	return A1 + 3.0 * A2 * t2 + t6 * (7.0 * A3 + 9.0 * A4 * t2)


static func _f(theta: float) -> float:
	var t2 := theta * theta
	var t6 := t2 * t2 * t2
	return theta * (A1 + A2 * t2 + t6 * (A3 + A4 * t2))


static func lat_to_y(lat: float) -> float:
	var sin_t := clampf(M * sin(clampf(lat, -PI * 0.5, PI * 0.5)), -M, M)
	return _f(asin(sin_t))


static func y_to_theta(y: float) -> float:
	var yc := clampf(y, -Y_MAX, Y_MAX)
	var theta := clampf(yc / A1, -THETA_MAX, THETA_MAX)
	for _i in 6:
		var f := _f(theta) - yc
		var df := _df(theta)
		var step := f / df
		theta -= step
		if absf(step) < 1e-11:
			break
	return clampf(theta, -THETA_MAX, THETA_MAX)


static func y_to_lat(y: float) -> float:
	var theta := y_to_theta(y)
	return asin(clampf(sin(theta) / M, -1.0, 1.0))


# Local horizontal derivative dx/dlon at map y (always in [0.43, 0.86], never 0 even at poles).
static func dx_dlon_at_y(y: float) -> float:
	var theta := y_to_theta(y)
	return (2.0 * SQRT3 * cos(theta)) / (3.0 * _df(theta))


# Half-width of the Equal Earth oval at map y.
static func x_bound_at_y(y: float) -> float:
	return PI * dx_dlon_at_y(y)


# Forward Equal Earth: (lat, lon) in radians -> map (x, y) centred on center_lon.
static func forward_lat_lon(lat: float, lon: float, center_lon := 0.0) -> Vector2:
	var dlon := wrap_lon(lon - center_lon)
	var sin_t := clampf(M * sin(clampf(lat, -PI * 0.5, PI * 0.5)), -M, M)
	var theta := asin(sin_t)
	var x := (2.0 * SQRT3 * dlon * cos(theta)) / (3.0 * _df(theta))
	var y := _f(theta)
	return Vector2(x, y)


static func forward_dir(dir: Vector3, center_lon := 0.0) -> Vector2:
	var ll := dir_to_lat_lon(dir)
	return forward_lat_lon(ll.x, ll.y, center_lon)


# Inverse Equal Earth: map (x, y) -> {valid, lat, lon, dir, dlon}.
# Points outside the curved oval boundary or beyond +-90 deg poles return valid=false.
static func inverse_xy(xy: Vector2, center_lon := 0.0) -> Dictionary:
	if absf(xy.y) > Y_MAX + 1e-5:
		return {"valid": false, "lat": 0.0, "lon": 0.0, "dir": Vector3.ZERO, "dlon": 0.0}
	var theta := y_to_theta(clampf(xy.y, -Y_MAX, Y_MAX))
	var df := _df(theta)
	var dlon := (3.0 * xy.x * df) / (2.0 * SQRT3 * cos(theta))
	if absf(dlon) > PI + 1e-5:
		return {"valid": false, "lat": 0.0, "lon": 0.0, "dir": Vector3.ZERO, "dlon": dlon}
	dlon = clampf(dlon, -PI, PI)
	var lat := asin(clampf(sin(theta) / M, -1.0, 1.0))
	var lon := wrap_lon(center_lon + dlon)
	return {"valid": true, "lat": lat, "lon": lon, "dir": lat_lon_to_dir(lat, lon), "dlon": dlon}


# Exact angular correspondence between 3D globe distance (planet radii) and 2D zoom scale.
static func dist_to_scale(dist: float) -> float:
	if dist >= PLANET_FIT_DIST:
		return 1.0
	var d := maxf(dist, 0.001)
	var s := (1.0 + d) * GLOBE_SIN_HALF_FOV
	var half_arc := acos(1.0 / (1.0 + d)) if s >= 1.0 else (asin(s) - GLOBE_HALF_FOV)
	return maxf(1.0, PLANET_HALF_ARC / maxf(half_arc, 1e-4))


static func scale_to_dist(zoom_scale: float) -> float:
	if zoom_scale <= 1.0005:
		return PLANET_DIST
	var half_arc := PLANET_HALF_ARC / zoom_scale
	var ang := half_arc + GLOBE_HALF_FOV
	if ang >= PI * 0.5 - 1e-4:
		return PLANET_FIT_DIST
	return maxf(0.001, sin(ang) / GLOBE_SIN_HALF_FOV - 1.0)


# Splits a 3D unit-direction polyline into one or more 2D map-space polylines so
# segments crossing the outer antimeridian seam (center_lon +- PI) end cleanly
# on one oval edge and resume on the opposite edge without horizontal streaks.
static func split_polyline(dirs: PackedVector3Array, center_lon: float) -> Array:
	var result: Array = []
	if dirs.size() < 2:
		return result
	var cur := PackedVector2Array()
	var prev_lat := 0.0
	var prev_dlon := 0.0
	var have_prev := false
	for i in dirs.size():
		var d := dirs[i]
		if d.length_squared() < 1e-12:
			if cur.size() >= 2:
				result.append(cur)
			cur = PackedVector2Array()
			have_prev = false
			continue
		var ll := dir_to_lat_lon(d)
		var lat := ll.x
		var dlon := wrap_lon(ll.y - center_lon)
		var pt := forward_lat_lon(lat, ll.y, center_lon)
		if have_prev and absf(dlon - prev_dlon) > PI:
			# Crosses the outer antimeridian seam: interpolate crossing latitude at +-PI.
			var exit_sign := 1.0 if prev_dlon >= 0.0 else -1.0
			var d_exit := exit_sign * PI - prev_dlon
			var d_enter := dlon - (-exit_sign * PI)
			var denom := absf(d_exit) + absf(d_enter)
			var t := clampf(absf(d_exit) / maxf(denom, 1e-9), 0.0, 1.0)
			var cross_lat := lerpf(prev_lat, lat, t)
			var cross_y := lat_to_y(cross_lat)
			var edge_x := x_bound_at_y(cross_y)
			cur.append(Vector2(exit_sign * edge_x, cross_y))
			if cur.size() >= 2:
				result.append(cur)
			cur = PackedVector2Array([Vector2(-exit_sign * edge_x, cross_y), pt])
		else:
			cur.append(pt)
		prev_lat = lat
		prev_dlon = dlon
		have_prev = true
	if cur.size() >= 2:
		result.append(cur)
	return result


# Readable latitude/longitude text, e.g. "24.5° N, 118.2° E".
static func format_lat_lon(lat_rad: float, lon_rad: float) -> String:
	var lat_d := rad_to_deg(lat_rad)
	var lon_d := rad_to_deg(wrap_lon(lon_rad))
	var ns := "N" if lat_d >= 0.0 else "S"
	var ew := "E" if lon_d >= 0.0 else "W"
	return "%.1f° %s, %.1f° %s" % [absf(lat_d), ns, absf(lon_d), ew]
