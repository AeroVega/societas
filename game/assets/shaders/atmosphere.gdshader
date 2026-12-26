// Custom planetary atmospheric Fresnel rim-light & Rayleigh/Mie scattering shader.
// Renders on a sphere enclosing the globe (radius ~1.036):
//   - Rayleigh azure/sky-tinted Fresnel limb glow on the day side
//   - Warm amber/crimson sunset scattering across the day-night terminator
//   - Forward-scattering Mie solar aureole near the sun direction
//   - Gentle HDR emission (> 1.0) so WorldEnvironment ACES bloom catches the horizon rim
//   - Smoothly attenuates as the camera enters regional close-up (u_camera_altitude).
shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled;

global uniform float u_camera_altitude;
global uniform float u_early_air;  // the air before oxygen (Globe.set_early_air)

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform vec3 tint : source_color = vec3(0.35, 0.62, 1.0);
uniform float strength = 0.6;
uniform float thickness = 0.0;  // 0 thin clear air, 1 thick hazy envelope

// Henyey-Greenstein forward scattering phase function for Mie solar aureole.
float hg_phase(float cos_theta, float g) {
	float g2 = g * g;
	return (1.0 - g2) / (4.0 * PI * pow(max(1.0 + g2 - 2.0 * g * cos_theta, 0.02), 1.5));
}

void fragment() {
	// Fade outer orbital rim smoothly when camera dives inside the atmosphere close up.
	float alt_fade = smoothstep(0.04, 0.22, u_camera_altitude);
	if (alt_fade <= 0.001) discard;

	float facing = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	vec3 nw = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	vec3 view_ws = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
	vec3 sun = normalize(sun_dir);

	// The air is a thin bright line along the planet's edge: from there it falls away quickly into
	// space, and more slowly inward over the disc.
	float thick = max(thickness, 0.42 * u_early_air);
	vec3 hue = mix(tint, vec3(0.92, 0.55, 0.26), 0.86 * u_early_air);
	float edge = 0.262;   // how the shell faces the eye where the planet's own edge lies behind it
	float outside = pow(clamp(facing / edge, 0.0, 1.0), mix(3.4, 1.6, thick));
	float inside = pow(clamp((1.0 - facing) / (1.0 - edge), 0.0, 1.0), mix(16.0, 4.0, thick));
	float line = facing < edge ? outside : inside;
	float outer_fade = smoothstep(0.0, edge, facing);
	float limb_profile = line * 1.05 + pow(1.0 - facing, 3.0) * 0.07 * outer_fade;

	// Day-side Rayleigh illumination & warm sunset band across the terminator.
	float sun_dot = dot(nw, sun);
	float day_lit = mix(1.0, smoothstep(-0.28, 0.32, sun_dot), day_night);
	float sunset_band = day_night * exp(-pow((sun_dot + 0.05) / (0.16 + 0.08 * thick), 2.0));

	vec3 day_col = hue * mix(mix(vec3(0.62, 0.95, 1.28), vec3(1.05, 1.0, 0.9), u_early_air), vec3(1.25, 1.22, 1.15), line * line);
	vec3 sunset_col = vec3(1.0, 0.42, 0.14);
	vec3 col = mix(day_col, sunset_col, clamp(sunset_band * 0.72, 0.0, 0.80));

	// Mie forward-scattering golden aureole when looking toward the sun across the limb.
	float cos_theta = dot(-view_ws, sun);
	float mie = clamp(hg_phase(cos_theta, 0.72) * 0.45, 0.0, 1.4) * smoothstep(-0.35, 0.20, sun_dot) * day_night;
	vec3 mie_col = vec3(1.0, 0.88, 0.68) * mie * pow(1.0 - facing, 3.0) * outer_fade;

	// Subtle deep-indigo night-side airglow so the dark horizon separates cleanly from space.
	vec3 night_rim = hue * vec3(0.18, 0.28, 0.48) * 0.12 * (1.0 - day_lit) * day_night;

	// Drive sunlit rim slightly into HDR (> 1.1) so ACES bloom creates a soft atmospheric halo.
	vec3 hdr_rim = (col * (0.10 + 1.38 * day_lit) + night_rim) * limb_profile + mie_col * 0.65;
	ALBEDO = hdr_rim * strength * 1.15 * alt_fade;
}
