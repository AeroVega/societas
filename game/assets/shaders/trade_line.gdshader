// Trade routes on the map (sim_trade.cpp trade_line_chunks_from_data). A strip arrives as its middle line:
//   NORMAL = the way across it, UV = km along the route and km out from the middle, UV2.x = how the way
//   stands (TradeView.STATUS): 0 active, a full line; 1 quiet, thin and faint; 2 closed, broken in long
//   gaps; 3 the one lit up, in its own strength. UV2.y = when it was first drawn, by the engine's clock (s):
//   a new way fades in, bright at first, so that years passing show where the roads form. Peoples who have only met are dotted (trade_route.gdshader).
// It is never thinner than it can be seen nor broad enough to hide the land, and its dashes keep their length on the screen. It is laid in
// straight stretches of a few km, which the ground between their ends rises through: drawn nearer to
// the eye than it lies, it shows over such ground, and only a real hill in front still hides it.
// It is ink on the land and not a light: it darkens at night, and from high up, where whole countries of lines
// come together, it lies thinner over the ground.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform float fade = 1.0;                 // One Continuous Zoom: the lines come in as the camera comes down
uniform float planet_km = 6371.0;
global uniform vec3 u_world_origin;       // planet-space point drawn at the origin (CameraRig.world_origin)
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float now_s = 0.0;                // the engine's clock while any way is new (trade_view.gd)
const float LEAST_PX = 2.4;
const float EDGE_ON_PX = 1.5;
const float MOST_PX = 4.6;                // near the ground it is a line on the map still, not a road
const float NEARER = 0.12;                // the share of the way to the eye it is drawn nearer by

varying vec2 v_uv;
varying float v_style;
varying vec4 v_colour;
varying float v_km_px;                    // km to a pixel there
varying float v_lit;
varying float v_age;                      // seconds since it was first drawn

void vertex() {
	vec4 at = MODELVIEW_MATRIX * vec4(VERTEX, 1.0);
	float away = length(at.xyz);
	v_km_px = away * planet_km * 2.0 / (abs(PROJECTION_MATRIX[1][1]) * VIEWPORT_SIZE.y);
	v_style = UV2.x;
	v_age = now_s - UV2.y;
	float thin = v_style > 0.5 && v_style < 1.5 ? 0.6 : 1.0;
	thin = v_style > 2.5 ? 1.7 : thin;
	float half_km = clamp(abs(UV.y), 0.5 * LEAST_PX * v_km_px, 0.5 * MOST_PX * v_km_px) * thin;
	// Toward the horizon a line that runs across the view is seen edge on: it keeps its breadth on the screen, or
	// it would break up into dashes.
	vec3 side = normalize((MODELVIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	vec3 eye = at.xyz / max(away, 1e-9);
	half_km = max(half_km, 0.5 * EDGE_ON_PX * v_km_px * thin / max(length(side - eye * dot(side, eye)), 0.08));
	at.xyz += side * half_km * sign(UV.y) / planet_km;
	at.xyz *= 1.0 - NEARER;
	v_uv = vec2(UV.x, sign(UV.y));
	v_colour = COLOR;
	vec3 up = normalize((MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz + u_world_origin);
	v_lit = mix(1.0, mix(0.16, 1.0, smoothstep(-0.1, 0.16, dot(up, sun_dir))), day_night);
	POSITION = PROJECTION_MATRIX * at;
	VERTEX = at.xyz;
}

void fragment() {
	float d = abs(v_uv.y);
	float edge = max(fwidth(d), 0.02);
	float alpha = 1.0 - smoothstep(1.0 - edge, 1.0, d);
	// Dark goods (coal, iron) are lightened until they part from the land.
	vec3 colour = pow(v_colour.rgb, vec3(2.2));
	float light = max(colour.r, max(colour.g, colour.b));
	colour = mix(vec3(0.30), colour, smoothstep(0.0, 0.28, light));
	if (v_style < 0.5) {
		alpha *= 0.54;
	} else if (v_style < 1.5) {
		alpha *= 0.34;
	} else if (v_style < 2.5) {
		// A dash and its gap are some 24 px, in steps of twice the length so they do not crawl with the zoom.
		float period = exp2(round(log2(24.0 * v_km_px)));
		float u = abs(fract(v_uv.x / period) - 0.5) * 2.0;
		float soft = fwidth(v_uv.x) / period * 2.0;
		alpha *= 0.62 * smoothstep(0.58 - soft, 0.58 + soft, u);
	} else {
		alpha *= v_colour.a;
	}
	if (v_style < 2.5) {
		float young = 1.0 - smoothstep(2.0, 9.0, v_age);
		colour = mix(colour * 0.86, min(colour * 1.25, vec3(1.0)), young) * v_lit;
		alpha *= smoothstep(0.0, 2.0, v_age) * (1.0 + 0.45 * young);
		alpha *= mix(1.0, 0.72, smoothstep(0.03, 0.16, v_km_px));
	}
	ALBEDO = colour;
	ALPHA = alpha * fade;
}
