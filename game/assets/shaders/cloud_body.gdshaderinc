// The ray meets the middle of the weather at up. March through the column on
// either side of it in km. Evaluate the expensive synoptic envelope only once.
// Return opacity, visible height and the light on the visible billows.
vec3 cloud_body(vec3 up, vec3 view, float cover, float top, float px,
		vec4 origin, float open_eye, float detail) {
	float km = radius_m * 0.001;
	float mu = max(dot(up, view), 0.16);
	float close_in = 1.0 - smoothstep(0.6, 4.5, px * km);
	float steps = mix(2.0, 3.0 + 4.0 * close_in, detail);
	float depth = 18.0 / steps;
	float ceiling = 3.0 + 13.0 * top;
	vec3 base = (up - origin.xyz) * km;
	float through = 1.0;
	float height = 0.0;
	float relief = 0.0;
	// Shorten the final interval continuously as projected size changes.
	for (float i = 0.0; i < steps; i += 1.0) {
		float span = min(steps - i, 1.0);
		float z = 18.0 - (i + 0.5 * span) * depth;
		if (z > ceiling + 8.25) continue; // even the tallest billow and its soft edge
		vec3 offset = view * ((z - 9.0) / mu);
		// Curvature of the planet under this ray, most visible at the limb.
		float h = z + (dot(offset, offset) - (z - 9.0) * (z - 9.0)) * (0.5 / km);
		vec3 q = (base + offset) * 0.010 + vec3(0.31, 0.73, 0.43);
		vec2 grain = sky_noise(q);
		float billow = (grain.r - 0.37) * 0.75 + (grain.g - 0.52);
		float roof = ceiling + billow * 6.0;
		float body = smoothstep(-0.5, 2.5, h) * smoothstep(-2.5, 2.5, roof - h);
		float face = 0.0;
		if (open_eye > 0.0) {
			// The eye narrows towards the sea. A slanting ray can meet the far
			// wall even when it misses the near lip.
			vec3 radial = base + offset - up * (z - 9.0);
			float r = length(radial) / origin.w;
			float inner = 0.70 + 0.044 * h + 0.32 * billow;
			body *= mix(1.0, smoothstep(inner - 0.18, inner + 0.14, r), open_eye);
			float sunward = dot(radial, sun_dir) / max(length(radial), 0.001);
			face = open_eye * (1.0 - smoothstep(inner, inner + 0.68, r)) * (0.65 + 0.65 * sunward * day_night);
		}
		float extinction = body * cover * (0.11 + 0.39 * cover + 0.38 * billow);
		float weight = through * (1.0 - exp(-max(extinction, 0.0) * span * depth / mu));
		through -= weight;
		height += weight * h;
		relief += weight * (billow - face * 0.72);
		if (through < 0.015) break;
	}
	float alpha = 1.0 - through;
	height /= max(alpha, 0.001);
	relief /= max(alpha, 0.001);
	if (detail > 0.0 && alpha > 0.01) {
		// One sunward neighbour of the visible mass, independent of step count.
		vec3 q = (base + view * ((height - 9.0) / mu)) * 0.010 + vec3(0.31, 0.73, 0.43);
		vec2 beside = sky_noise(q + sun_dir * 0.044);
		relief -= detail * ((beside.r - 0.37) * 0.75 + (beside.g - 0.52));
	}
	return vec3(alpha, height / 18.0, relief);
}
