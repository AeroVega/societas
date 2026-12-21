// Between individual scenery and the distant canopy, resolve stands and
// eroded rock in metres. Sample the sphere so neither tile nor face changes
// move the pattern. The height field affects lighting only.
void aerial_land(vec3 up, vec3 base, vec3 dx, vec3 dy, float grade, float bank,
		float plants, float trees, float farm, float weight, inout vec3 colour, inout vec3 normal_ws) {
	vec3 p = up * radius_m;
	vec3 w = triplanar_weights(up);
	vec3 patch = sample_triplanar_rgb(terrain_noise_tex, p, w, 1.0 / 3600.0);
	vec3 warped = p + (patch - 0.5) * 55.0;
	// Average across a short stretch downhill to draw out the ribs of a slope.
	vec3 downhill = (base - up * dot(base, up)) * 105.0;
	vec3 spur = sample_triplanar_rgb(terrain_noise_tex, warped, w, 1.0 / 1050.0);
	spur.g = 0.5 * spur.g + 0.25 * (
		sample_triplanar_rgb(terrain_noise_tex, warped + downhill, w, 1.0 / 1050.0).g +
		sample_triplanar_rgb(terrain_noise_tex, warped - downhill, w, 1.0 / 1050.0).g);
	vec3 rock = sample_triplanar_rgb(terrain_noise_tex, warped, w, 1.0 / 285.0);
	float exposed = smoothstep(0.06, 0.36, grade) * (1.0 - bank);
	float ridge = 0.64 * spur.g + 0.36 * rock.g;
	float height = exposed * (25.0 * (spur.g - 0.5) + 2.4 * (rock.g - 0.5));

	// Let stands follow damp hollows and the banks, leaving open pasture
	// and broken clearings. Sample up-sun to shade the ground behind trees.
	float habitat = clamp(plants, 0.0, 1.0) * (1.0 - exposed);
	float density = trees * habitat * (1.0 - 0.86 * farm);
	float stand = smoothstep(0.51, 0.70, patch.r * 0.43 + spur.r * 0.33 + rock.r * 0.24 + 0.24 * density);
	stand *= smoothstep(0.01, 0.19, density);
	stand = max(stand, smoothstep(0.08, 0.76, bank) * smoothstep(0.02, 0.26, plants));
	vec3 sunward = sun_dir - up * dot(sun_dir, up);
	vec3 crowns = sample_triplanar_rgb(terrain_noise_tex, p, w, 1.0 / 215.0);
	float neighbour = sample_triplanar_rgb(terrain_noise_tex, p + sunward * 8.0, w, 1.0 / 215.0).b;
	float leaf = smoothstep(0.22, 0.60, crowns.b) * stand;
	float shadow = smoothstep(0.40, 0.63, neighbour) * stand;
	height += 2.7 * leaf;

	// Recover the surface gradient in world space from screen derivatives.
	// Limit it on grazing triangles to keep the large-scale silhouette lit.
	vec3 a = cross(dy, base);
	vec3 b = cross(base, dx);
	float det = dot(dx, a);
	vec3 grad = (a * dFdx(height) + b * dFdy(height)) * sign(det) / max(abs(det), 1e-5);
	normal_ws = normalize(normal_ws - grad * weight / (1.0 + length(grad)));

	float luma = dot(colour, vec3(0.21, 0.72, 0.07));
	vec3 ground = mix(colour, vec3(luma), 0.32) * vec3(0.82, 0.73, 0.70);
	ground *= 0.74 + 0.32 * rock.b + 0.20 * spur.r;
	ground *= 1.0 + exposed * (ridge - 0.55) * 1.1;
	ground *= 1.0 - 0.54 * shadow;
	ground *= 1.0 - 0.38 * stand;
	vec3 foliage = mix(vec3(0.012, 0.031, 0.018), vec3(0.096, 0.13, 0.046), crowns.r);
	// Keep groups of crowns distinct once the individual leaves mip away.
	foliage *= 0.58 + 0.74 * rock.r;
	colour = mix(colour, mix(ground, foliage, leaf), weight);
}
