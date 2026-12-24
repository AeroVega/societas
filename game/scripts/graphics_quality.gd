# Sprint 12: graphics quality presets, the one place the view's cost knobs
# live. Each preset is a table of rendering settings; apply() sets them on the
# running scene (viewport, environment, sun) and the view reads the rest
# (the close-up patch's detail) from here. High is what the game drew before
# the presets existed, and stays the default. A new knob is one more entry in
# PRESETS and one line in apply() or in the view that reads it.
#
# Rendering itself always runs on Vulkan (Forward+), set in project.godot;
# driver_report() says what the running game actually got.
class_name GraphicsQuality
extends RefCounted

const LOW := 0
const MEDIUM := 1
const HIGH := 2
const NAMES := ["Low", "Medium", "High"]
const DEFAULT := HIGH

const PRESETS := [
	{  # Low: for weaker GPUs. 3D at three quarters of the resolution, upscaled with FSR.
		"shadow_atlas": 2048, "soft_shadows": RenderingServer.SHADOW_QUALITY_SOFT_VERY_LOW, "shadow_splits": 2,
		"msaa": Viewport.MSAA_DISABLED, "ssao": false, "ssil": false,
		"ssao_quality": RenderingServer.ENV_SSAO_QUALITY_VERY_LOW, "ssil_quality": RenderingServer.ENV_SSIL_QUALITY_VERY_LOW,
		"scale_3d": 0.75, "region_detail": 0.7, "cloud_detail": 0.5, "scenery_range": 0.65,
		"tile_side": 33, "tile_cache": 128, "tile_split": 1.6, "surface_detail": 0.0,
	},
	{  # Medium.
		"shadow_atlas": 2048, "soft_shadows": RenderingServer.SHADOW_QUALITY_SOFT_LOW, "shadow_splits": 4,
		"msaa": Viewport.MSAA_2X, "ssao": true, "ssil": false,
		"ssao_quality": RenderingServer.ENV_SSAO_QUALITY_LOW, "ssil_quality": RenderingServer.ENV_SSIL_QUALITY_VERY_LOW,
		"scale_3d": 1.0, "region_detail": 0.85, "cloud_detail": 0.75, "scenery_range": 0.85,
		"tile_side": 33, "tile_cache": 192, "tile_split": 1.45, "surface_detail": 1.0,
	},
	{  # High: project.godot's values, with tight close-up cascades for sharp evening shadows.
		"shadow_atlas": 4096, "soft_shadows": RenderingServer.SHADOW_QUALITY_SOFT_MEDIUM, "shadow_splits": 4,
		"msaa": Viewport.MSAA_2X, "ssao": true, "ssil": true,
		"ssao_quality": RenderingServer.ENV_SSAO_QUALITY_MEDIUM, "ssil_quality": RenderingServer.ENV_SSIL_QUALITY_LOW,
		"scale_3d": 1.0, "region_detail": 1.0, "cloud_detail": 1.0, "scenery_range": 1.0,
		"tile_side": 33, "tile_cache": 256, "tile_split": 1.65, "surface_detail": 1.0,
	},
]


static func level() -> int:
	return clampi(int(Game.settings.get("graphics", DEFAULT)), 0, PRESETS.size() - 1)


static func preset(at: int = -1) -> Dictionary:
	return PRESETS[level() if at < 0 else clampi(at, 0, PRESETS.size() - 1)]


static func value(key: String):
	return preset()[key]


static func range_scale() -> float:
	return float(value("scenery_range"))


static var _soft_shadows := -1   # the shadow filter last set


# Applies the current preset to a viewport and, when given, the environment and the sun.
static func apply(viewport: Viewport, env: Environment = null, sun: DirectionalLight3D = null) -> void:
	var p := preset()
	RenderingServer.directional_shadow_atlas_set_size(int(p["shadow_atlas"]), true)
	# Setting this drops every pipeline the renderer has built, even when the value is the same.
	if _soft_shadows != int(p["soft_shadows"]):
		_soft_shadows = int(p["soft_shadows"])
		RenderingServer.directional_soft_shadow_filter_set_quality(p["soft_shadows"])
	# The close-range textures on the ground and the models (surface_detail.gdshaderinc).
	RenderingServer.global_shader_parameter_set("u_surface_detail", p["surface_detail"])
	if viewport:
		viewport.msaa_3d = p["msaa"]
		# The renderer builds pipelines ahead, on its worker threads, for the level in the project's
		# settings and not the viewport's: with another there, each was built again when it was drawn.
		ProjectSettings.set_setting("rendering/anti_aliasing/quality/msaa_3d", p["msaa"])
		var scale: float = p["scale_3d"]
		viewport.scaling_3d_scale = scale
		viewport.scaling_3d_mode = Viewport.SCALING_3D_MODE_FSR if scale < 1.0 else Viewport.SCALING_3D_MODE_BILINEAR
	if env:
		env.ssao_enabled = p["ssao"]
		env.ssil_enabled = p["ssil"]
		# Half size, as project.godot had it.
		RenderingServer.environment_set_ssao_quality(p["ssao_quality"], true, 0.5, 2, 50.0, 300.0)
		RenderingServer.environment_set_ssil_quality(p["ssil_quality"], true, 0.5, 4, 50.0, 300.0)
	if sun:
		sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS if int(p["shadow_splits"]) >= 4 \
				else DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS


# What the running game renders with, for logs and the benchmark.
static func driver_report() -> Dictionary:
	return {
		"rendering_driver": RenderingServer.get_current_rendering_driver_name(),
		"rendering_method": RenderingServer.get_current_rendering_method(),
		"driver_setting": str(ProjectSettings.get_setting("rendering/rendering_device/driver.windows", "")),
		"graphics_quality": NAMES[level()],
	}
