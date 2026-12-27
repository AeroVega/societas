// The climate and weather preview's picture over the planet (scripts/ui/weather_preview.gd): SimCore.forecast_layer's
// 180 x 90 values, smoothed, coloured by a ramp, with contour lines, and hatching or dots where the picture marks a
// place. The land stays in sight under it.
uniform sampler2D forecast_map : filter_linear, repeat_enable;
uniform float forecast_on = 0.0;
uniform vec4 forecast_ramp[5];
uniform int forecast_style = 0;      // 0: everywhere; 1: nothing where it is zero; 2: a change, nothing at the middle
uniform float forecast_steps = 6.0;  // contour lines from one end to the other
uniform float forecast_sea_only = 0.0;

// A cubic B-spline through the cells, in four reads: no squares, and it closes on itself round the planet.
vec2 forecast_at(vec2 uv) {
	vec2 size = vec2(textureSize(forecast_map, 0));
	vec2 p = uv * size - 0.5;
	vec2 i = floor(p), f = p - i;
	vec2 f2 = f * f, f3 = f2 * f;
	vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0, w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0;
	vec2 w3 = f3 / 6.0, w2 = 1.0 - w0 - w1 - w3;
	vec2 g0 = w0 + w1, g1 = w2 + w3;
	vec2 a = (i - 1.0 + w1 / g0 + 0.5) / size, b = (i + 1.0 + w3 / g1 + 0.5) / size;
	a.y = clamp(a.y, 0.5 / size.y, 1.0 - 0.5 / size.y);
	b.y = clamp(b.y, 0.5 / size.y, 1.0 - 0.5 / size.y);
	return g0.y * (g0.x * textureLod(forecast_map, a, 0.0).rg + g1.x * textureLod(forecast_map, vec2(b.x, a.y), 0.0).rg)
		+ g1.y * (g0.x * textureLod(forecast_map, vec2(a.x, b.y), 0.0).rg + g1.x * textureLod(forecast_map, b, 0.0).rg);
}

vec3 forecast_colour(float v) {
	float x = clamp(v, 0.0, 1.0) * 4.0;
	int i = min(int(x), 3);
	return mix(forecast_ramp[i].rgb, forecast_ramp[i + 1].rgb, x - float(i));
}

// The planet's dimming under the picture's own colours, to keep the land's shape in them.
vec3 forecast_paint(vec3 col, float land, vec3 up) {
	if (forecast_on <= 0.0) return col;
	// Row 0 of the picture is the south pole, column 0 longitude -180.
	vec2 uv = vec2(0.5 + atan(-up.z, up.x) / 6.2831853, 0.5 + asin(clamp(up.y, -1.0, 1.0)) / 3.14159265);
	vec2 data = forecast_at(uv);
	float v = data.r;
	float grey = dot(col, vec3(0.3, 0.59, 0.11));
	vec3 base = mix(col, vec3(grey), 0.55);
	float alpha = 0.70;
	if (forecast_style == 1) alpha = 0.80 * smoothstep(0.03, 0.24, v);
	// No change is a plain grey, so that it does not read as a band of its own.
	else if (forecast_style == 2) alpha = mix(0.55, 0.85, smoothstep(0.03, 0.22, abs(v - 0.5) * 2.0));
	float shown = forecast_sea_only > 0.0 ? 1.0 - land : 1.0;
	vec3 tone = forecast_colour(v) * (0.82 + 0.5 * smoothstep(0.0, 0.45, grey));
	vec3 out_col = mix(base, tone, alpha * shown);
	// Contour lines, a pixel wide, where the values step.
	float x = v * forecast_steps;
	float line = 1.0 - smoothstep(0.6, 1.5, abs(x - floor(x + 0.5)) / max(fwidth(x), 1e-5));
	// No line at either end: where the values sit flat against one, the whole patch would darken.
	float away = (forecast_style == 2 ? step(0.5, abs(x - forecast_steps * 0.5)) : 1.0) * step(0.5, x) * step(x, forecast_steps - 0.5);
	out_col = mix(out_col, out_col * 0.45, line * away * 0.8 * shown);
	// Stripes (an exposed coast, a rain shadow) and dots (where cyclones are born), about as wide on screen at any height.
	float mark = data.g;
	float pixel = max(length(fwidth(up)), 1e-6);
	float freq = exp2(floor(log2(1.0 / (pixel * 5.0))));
	if (mark > 0.55) {
		float s = dot(up, vec3(0.83, 0.41, 0.38)) * freq;
		float stripe = 1.0 - smoothstep(0.18, 0.30, abs(fract(s) - 0.5));
		out_col = mix(out_col, vec3(0.06, 0.04, 0.02), stripe * 0.6);
		out_col = mix(out_col, vec3(1.0, 0.97, 0.90), (1.0 - smoothstep(0.55, 0.75, mark)) * 0.45);
	} else if (mark < -0.45) {
		vec3 cell = fract(up * freq * 0.5) - 0.5;
		float dot_on = 1.0 - smoothstep(0.13, 0.21, length(cell));
		out_col = mix(out_col, vec3(1.0, 0.98, 0.92), dot_on * 0.85);
	}
	// The coast stays drawn under any colour.
	float coast = clamp(4.0 * land * (1.0 - land), 0.0, 1.0);
	return mix(out_col, vec3(0.97, 0.94, 0.86), coast * 0.55);
}
