// The storms round the view as a small picture (air_view.gd), for the air pass to read once a sample
// instead of looking through the storm tables itself. The same rows and the same grain as the cloud shell
// draws (sky_storms.gdshaderinc), so what stands over the land is what was seen from above.
// r: thick cloud. g: rain, mm an hour over AIR_RAIN_MM. a: how far the ordinary cloud is kept away. (Dust is
// drawn from what stands where the camera looks: AirView.mood.)
shader_type canvas_item;
render_mode blend_disabled, unshaded;

uniform sampler3D cloud_volume : repeat_enable, filter_linear;
uniform float flow_time = 0.0;
uniform float drift = 1.0;
uniform float radius_m = 6371000.0;    // the planet's, for the eye's width (sky_storms.gdshaderinc)
#include "res://assets/shaders/sky_storms.gdshaderinc"

uniform vec3 up_ws = vec3(0.0, 1.0, 0.0);    // the place under the camera
uniform vec3 east_ws = vec3(1.0, 0.0, 0.0);  // and the air frame's x and z there
uniform vec3 north_ws = vec3(0.0, 0.0, -1.0);
uniform vec2 middle = vec2(0.0);             // of the picture, km from the camera
uniform float half_km = 200.0;
uniform float planet_km = 6371.0;
uniform float detail = 1.0;

const float AIR_RAIN_MM = 30.0;

// The rain of the storms over `up` and how far a cleared sky parts them. A cast's own rain (kind 5) is
// left out: the air pass draws it itself (AirView.LOOKS).
vec2 rain_and_clearing(vec3 up) {
	if (storm_count == 0) return vec2(0.0);
	float lon = atan(-up.z, up.x);
	float lat = asin(clamp(up.y, -1.0, 1.0));
	ivec2 cell = ivec2(int((lon / 6.2831853 + 0.5) * float(INDEX_W)) % INDEX_W,
			clamp(int((lat / 3.14159265 + 0.5) * float(INDEX_H)), 0, INDEX_H - 1));
	float rain = 0.0;
	float parted = 0.0;
	for (int slot = 0; slot < 8; slot++) {
		vec4 four = texelFetch(storm_index, ivec2(cell.x * 2 + slot / 4, cell.y), 0);
		int row = int(four[slot % 4] * 255.0 + 0.5) - 1;
		if (row < 0) break;
		vec4 place = texelFetch(storm_rows, ivec2(0, row), 0);
		vec4 turn = texelFetch(storm_rows, ivec2(1, row), 0);
		int kind = int(turn.x + 0.5);
		if (kind == 4 || kind == 5) continue;
		float cosd = dot(up, place.xyz);
		vec3 off = up - place.xyz * cosd;
		float l = length(off);
		float r = atan(l, cosd) / place.w;
		if (r >= 1.0) continue;
		vec4 force = texelFetch(storm_rows, ivec2(2, row), 0);
		vec4 way = texelFetch(storm_rows, ivec2(3, row), 0);
		vec3 east = normalize(vec3(place.z, 0.0, -place.x) + vec3(1e-6, 0.0, 0.0));
		vec3 north = cross(place.xyz, east);
		vec2 flat_at = l > 1e-6 ? vec2(dot(off, east), dot(off, north)) * (r / l) : vec2(0.0);
		vec2 p = storm_frame(flat_at.x, flat_at.y, turn.y, turn.z);
		if (kind == 6) {
			parted = max(parted, storm_clears(kind, p, force.x));
			continue;
		}
		rain = max(rain, storm_shape(kind, p, turn.w, way.w, force.x).y * force.x * force.w);
	}
	return vec2(rain, parted);
}

void fragment() {
	vec2 km = middle + (UV * 2.0 - 1.0) * half_km;
	vec3 up = normalize(up_ws + (east_ws * km.x + north_ws * km.y) / planet_km);
	float t = flow_time / 34.0;    // clouds.gdshader's two drifting copies
	vec2 ph = vec2(fract(t), fract(t + 0.5));
	float w = abs(1.0 - 2.0 * ph.x);
	Sky s = storms_at(up, vec3(0.0), ph * drift, mix(0.0, w, drift), 2.0 * half_km / 128.0 / planet_km, detail, false);
	vec2 rc = rain_and_clearing(up);
	float kept = 1.0 - rc.y;    // a sky held clear: storms_at has taken its share from the cloud already
	// The rain lies under the cloud: none where the grain has torn it open.
	float rain = rc.x * smoothstep(0.05, 0.45, s.cloud / max(kept, 0.05)) * kept;
	// Faded out at its rim, so that nothing smears on past it.
	vec2 rim = smoothstep(vec2(1.0), vec2(0.85), abs(UV * 2.0 - 1.0));
	float inside = rim.x * rim.y;
	COLOR = vec4(s.cloud, rain / AIR_RAIN_MM, 0.0, s.clear) * inside;
}
