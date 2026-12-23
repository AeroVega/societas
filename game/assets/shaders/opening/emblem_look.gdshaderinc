// How the emblem is shown: deeper than the picture is stored, multiplied by itself. The whole mark
// and every part of it go through this, so that nothing changes when the one replaces the other.
vec4 deepened(vec4 c) {
	return c * c;
}
