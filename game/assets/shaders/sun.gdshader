// The star: a bright disc with a soft glow, drawn on a quad that always
// faces the camera, far out along the sun direction (the planet's frame is
// the world's, so the star circles the globe as the day turns). Its colour
// and brightness follow the light the planet's surface gets (globe.gd,
// set_sky): paler and redder through haze, dimmer under ash.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float distance = 40.0;
uniform float size = 5.0;          // half-width of the quad, in world units
uniform vec3 colour : source_color = vec3(1.0, 0.93, 0.78);
uniform float brightness = 1.0;
uniform float pulse = 0.0;         // 0 to 1, a slow shimmer of the corona

void vertex() {
	vec3 centre = (VIEW_MATRIX * vec4(normalize(sun_dir) * distance, 1.0)).xyz;
	VERTEX = centre + vec3(VERTEX.xy * size * 2.0, 0.0);
}

void fragment() {
	float r = length(UV - 0.5) * 2.0;
	float disc = 1.0 - smoothstep(0.085, 0.1, r);
	float corona = exp(-r * 9.0) * (0.75 + 0.08 * pulse) + exp(-r * 3.2) * 0.16;
	float fade = 1.0 - smoothstep(0.75, 1.0, r);
	vec3 core = mix(colour, vec3(1.0, 0.98, 0.93), 0.55);
	ALBEDO = (colour * corona + core * disc * 1.4) * fade * brightness;
}
