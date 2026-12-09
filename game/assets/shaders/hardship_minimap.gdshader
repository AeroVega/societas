shader_type canvas_item;
render_mode unshaded;

#include "res://assets/shaders/hardship_map.gdshaderinc"

uniform sampler2D hardship_map : filter_linear, repeat_disable;
uniform vec2 marker = vec2(-1.0);

void fragment() {
	vec2 sample_data = texture(hardship_map, UV).rg;
	float strength = sample_data.r / max(0.01, sample_data.g);
	vec3 col = mix(hardship_sea(), hardship_land(strength), smoothstep(0.20, 0.8, sample_data.g));
	vec2 delta = abs(UV - marker);
	delta.x = min(delta.x, 1.0 - delta.x);
	float ring = 1.0 - smoothstep(0.002, 0.012, abs(length(delta * vec2(2.0, 1.0)) - 0.075));
	COLOR = vec4(mix(col, vec3(0.97, 0.97, 0.86), ring * float(marker.x >= 0.0)), 1.0);
}
