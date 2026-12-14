// A small map symbol at the site. Its projected size fades to zero as
// individual buildings become readable. No proxy geometry at any zoom.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled;
global uniform float u_planet_time;
uniform sampler2D cluster_look : source_color, filter_nearest, repeat_disable;
uniform vec3 sun_dir;
uniform float day_night;
uniform float night_level;
varying vec2 local;
varying vec4 tint;

void vertex() {
	local = VERTEX.xz;
	vec3 pos = MODEL_MATRIX[3].xyz;
	float r = length(MODEL_MATRIX[0].xyz);
	float dist = distance(CAMERA_POSITION_WORLD, pos);
	float shown = smoothstep(0.00018, 0.0013, dist);
	ivec2 at = ivec2(INSTANCE_ID % 256, (INSTANCE_ID / 256) * 2 + 1);
	vec4 roof = texelFetch(cluster_look, at, 0);
	float alarm = INSTANCE_CUSTOM.z;
	vec3 paint = mix(COLOR.rgb, roof.rgb, roof.a * 0.55 * (1.0 - alarm));
	float day = mix(1.0, smoothstep(-0.1, 0.16, dot(normalize(pos), sun_dir)), day_night);
	tint = vec4(paint * mix(1.3 + night_level, 0.95, day) * (1.0 + alarm * 0.18 * sin(u_planet_time * 4.0)), shown);
	VERTEX.y += min(0.24, dist * 0.004 / max(r, 1e-8));
	VERTEX *= min(0.72, dist * (0.004 + INSTANCE_CUSTOM.x * 0.003) / max(r, 1e-8)) * shown;
}

void fragment() {
	float r = length(local);
	ALBEDO = mix(tint.rgb, vec3(0.065, 0.033, 0.012), smoothstep(0.35, 0.65, r));
	ALPHA = tint.a * (1.0 - smoothstep(0.65, 1.0, r));
}
