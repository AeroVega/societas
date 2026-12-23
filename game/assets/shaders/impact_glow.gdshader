// The burst of light where a giant impact strikes (moon_view.gd): brightest in its middle, gone at its rim.
shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled;

uniform vec4 tone : source_color = vec4(1.0, 0.72, 0.42, 1.0);

void fragment() {
	float facing = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	ALBEDO = tone.rgb * tone.a * (pow(facing, 2.5) * 0.55 + pow(facing, 12.0) * 1.1);
}
