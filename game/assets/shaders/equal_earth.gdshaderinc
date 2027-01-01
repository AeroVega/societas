// Equal Earth global projection (Savric et al., 2018), matching MapProjection
// in game/scripts/map_projection.gd.
// Sphere convention: up = vec3(cos(lat)*cos(lon), sin(lat), -cos(lat)*sin(lon)).

const float EE_A1 = 1.340264;
const float EE_A2 = -0.081106;
const float EE_A3 = 0.000893;
const float EE_A4 = 0.003796;
const float EE_SQRT3 = 1.73205080757;
const float EE_M = 0.86602540378;         // sqrt(3) / 2
const float EE_THETA_MAX = 1.0471975512;  // PI / 3
const float EE_Y_MAX = 1.31736275916;
const float EE_X_MAX = 2.70663532732;

float ee_f(float theta) {
	float t2 = theta * theta;
	float t6 = t2 * t2 * t2;
	return theta * (EE_A1 + EE_A2 * t2 + t6 * (EE_A3 + EE_A4 * t2));
}

float ee_df(float theta) {
	float t2 = theta * theta;
	float t6 = t2 * t2 * t2;
	return EE_A1 + 3.0 * EE_A2 * t2 + t6 * (7.0 * EE_A3 + 9.0 * EE_A4 * t2);
}

// Inverse Equal Earth: map (x, y) -> lat, lon, dlon, and signed edge distances.
// Returns true when inside the Equal Earth world oval.
bool ee_inverse(vec2 xy, float center_lon, out float lat, out float lon, out float dlon, out float edge_x_dist, out float edge_y_dist) {
	edge_y_dist = EE_Y_MAX - abs(xy.y);
	float yc = clamp(xy.y, -EE_Y_MAX, EE_Y_MAX);
	float theta = clamp(yc / EE_A1, -EE_THETA_MAX, EE_THETA_MAX);
	for (int i = 0; i < 6; i++) {
		float f = ee_f(theta) - yc;
		float df = ee_df(theta);
		theta -= f / df;
	}
	theta = clamp(theta, -EE_THETA_MAX, EE_THETA_MAX);
	float df = ee_df(theta);
	float dx_dlon = (2.0 * EE_SQRT3 * cos(theta)) / (3.0 * df);
	float x_max_here = PI * dx_dlon;
	edge_x_dist = x_max_here - abs(xy.x);
	dlon = xy.x / max(dx_dlon, 1e-6);
	if (edge_y_dist < 0.0 || edge_x_dist < 0.0) {
		lat = 0.0;
		lon = 0.0;
		return false;
	}
	lat = asin(clamp(sin(theta) / EE_M, -1.0, 1.0));
	float raw_lon = center_lon + dlon;
	lon = mod(raw_lon + PI, TAU) - PI;
	return true;
}

vec3 ee_lat_lon_to_dir(float lat, float lon) {
	float cl = cos(lat);
	return vec3(cl * cos(lon), sin(lat), -cl * sin(lon));
}
