# RenderingDevice compute-shader path for texture D season easing (clouds + snow).
# Mirrors SimCore::ease_seasons (sim/bindings/sim_core.cpp) on Vulkan forward_plus,
# writing straight into a Texture2DRD bound as `data_d`. On headless dummy or
# Compatibility renderers (where get_rendering_device() is null), is_active()
# stays false and Globe falls back seamlessly to the CPU ImageTexture path.
class_name SeasonEaserRD
extends RefCounted

const SHADER_PATH := "res://assets/shaders/ease_seasons.glsl"
const CLOUDS_S := 10.0
const SNOW_S := 5.0

var _rd: RenderingDevice
var _shader: RID
var _pipeline: RID
var _raw_a: RID
var _raw_d: RID
var _out_d: RID
var _state_buf: RID
var _uniform_set: RID
var _tex_rd: Texture2DRD
var _w := 0
var _h := 0
var _cells := 0
var _grid_gen := -1
var _has_state := false
var _seasons_since_ms := 0
var _active := false
var _failed := false


func is_active() -> bool:
	return _active


func texture() -> Texture2DRD:
	return _tex_rd


func clouds_shown() -> float:
	return _eased(_seasons_since_ms, CLOUDS_S)


func snow_shown() -> float:
	return _eased(_seasons_since_ms, SNOW_S)


func _eased(since_ms: int, two_thirds_s: float) -> float:
	if since_ms == 0:
		return 1.0
	var shown := 1.0 - exp(-0.001 * float(Time.get_ticks_msec() - since_ms) / two_thirds_s)
	return 1.0 if shown > 0.99 else shown


func try_init() -> bool:
	if _active:
		return true
	if _failed:
		return false
	_rd = RenderingServer.get_rendering_device()
	if _rd == null:
		_failed = true
		return false
	var shader_file := ResourceLoader.load(SHADER_PATH) as RDShaderFile
	if shader_file == null:
		_failed = true
		return false
	var spirv := shader_file.get_spirv()
	if spirv == null or not spirv.compile_error_compute.is_empty():
		_failed = true
		return false
	_tex_rd = Texture2DRD.new()
	RenderingServer.call_on_render_thread(_init_on_render_thread.bind(spirv))
	if not _active:
		_failed = true
		_tex_rd = null
	return _active


func _init_on_render_thread(spirv: RDShaderSPIRV) -> void:
	_shader = _rd.shader_create_from_spirv(spirv)
	if not _shader.is_valid():
		return
	_pipeline = _rd.compute_pipeline_create(_shader)
	if not _pipeline.is_valid():
		_rd.free_rid(_shader)
		_shader = RID()
		return
	_active = true


func update(raw_a_bytes: PackedByteArray, raw_d_bytes: PackedByteArray, w: int, h: int,
		active_cells: int, grid_gen: int, want_ease: bool) -> void:
	if not _active or w <= 0 or h <= 0 or raw_d_bytes.is_empty():
		return
	var total := w * h
	var expected := total * 8
	if raw_d_bytes.size() < expected:
		return
	var use_a := raw_a_bytes.size() >= expected
	var resized := (w != _w or h != _h or not _raw_d.is_valid())
	var do_ease := want_ease and _has_state and not resized and _grid_gen == grid_gen and _cells == total
	var shown := clouds_shown()
	var settled := snow_shown()
	var clamped_cells := clampi(active_cells, 0, total)
	_grid_gen = grid_gen
	_has_state = true
	_seasons_since_ms = Time.get_ticks_msec() if do_ease else 0
	var a_arg := raw_a_bytes if use_a else PackedByteArray()
	RenderingServer.call_on_render_thread(
		_dispatch_on_render_thread.bind(a_arg, raw_d_bytes, w, h, clamped_cells, do_ease, shown, settled)
	)


func _free_targets() -> void:
	if _tex_rd != null:
		_tex_rd.texture_rd_rid = RID()
	if _uniform_set.is_valid():
		_rd.free_rid(_uniform_set)
		_uniform_set = RID()
	if _raw_a.is_valid():
		_rd.free_rid(_raw_a)
		_raw_a = RID()
	if _raw_d.is_valid():
		_rd.free_rid(_raw_d)
		_raw_d = RID()
	if _out_d.is_valid():
		_rd.free_rid(_out_d)
		_out_d = RID()
	if _state_buf.is_valid():
		_rd.free_rid(_state_buf)
		_state_buf = RID()


func _ensure_targets(w: int, h: int, init_a: PackedByteArray, init_d: PackedByteArray) -> bool:
	if w == _w and h == _h and _out_d.is_valid() and _uniform_set.is_valid():
		return true
	_free_targets()
	_w = w
	_h = h
	_cells = w * h

	var fmt_in := RDTextureFormat.new()
	fmt_in.texture_type = RenderingDevice.TEXTURE_TYPE_2D
	fmt_in.format = RenderingDevice.DATA_FORMAT_R16G16B16A16_SFLOAT
	fmt_in.width = w
	fmt_in.height = h
	fmt_in.usage_bits = RenderingDevice.TEXTURE_USAGE_STORAGE_BIT | RenderingDevice.TEXTURE_USAGE_CAN_UPDATE_BIT

	var fmt_out := RDTextureFormat.new()
	fmt_out.texture_type = RenderingDevice.TEXTURE_TYPE_2D
	fmt_out.format = RenderingDevice.DATA_FORMAT_R16G16B16A16_SFLOAT
	fmt_out.width = w
	fmt_out.height = h
	fmt_out.usage_bits = (
		RenderingDevice.TEXTURE_USAGE_STORAGE_BIT
		| RenderingDevice.TEXTURE_USAGE_SAMPLING_BIT
		| RenderingDevice.TEXTURE_USAGE_CAN_COPY_TO_BIT
		| RenderingDevice.TEXTURE_USAGE_CAN_COPY_FROM_BIT
	)

	var view := RDTextureView.new()
	var a_data: Array[PackedByteArray] = []
	a_data.append(init_a if not init_a.is_empty() else init_d)
	var d_data: Array[PackedByteArray] = []
	d_data.append(init_d)
	_raw_a = _rd.texture_create(fmt_in, view, a_data)
	_raw_d = _rd.texture_create(fmt_in, view, d_data)
	_out_d = _rd.texture_create(fmt_out, view)
	_state_buf = _rd.storage_buffer_create(_cells * 16)
	if not _raw_a.is_valid() or not _raw_d.is_valid() or not _out_d.is_valid() or not _state_buf.is_valid():
		_free_targets()
		return false

	var u0 := RDUniform.new()
	u0.uniform_type = RenderingDevice.UNIFORM_TYPE_IMAGE
	u0.binding = 0
	u0.add_id(_raw_a)
	var u1 := RDUniform.new()
	u1.uniform_type = RenderingDevice.UNIFORM_TYPE_IMAGE
	u1.binding = 1
	u1.add_id(_raw_d)
	var u2 := RDUniform.new()
	u2.uniform_type = RenderingDevice.UNIFORM_TYPE_IMAGE
	u2.binding = 2
	u2.add_id(_out_d)
	var u3 := RDUniform.new()
	u3.uniform_type = RenderingDevice.UNIFORM_TYPE_STORAGE_BUFFER
	u3.binding = 3
	u3.add_id(_state_buf)
	_uniform_set = _rd.uniform_set_create([u0, u1, u2, u3], _shader, 0)
	if not _uniform_set.is_valid():
		_free_targets()
		return false
	if _tex_rd != null:
		_tex_rd.texture_rd_rid = _out_d
	return true


func _dispatch_on_render_thread(raw_a_bytes: PackedByteArray, raw_d_bytes: PackedByteArray, w: int, h: int,
		active_cells: int, do_ease: bool, shown: float, settled: float) -> void:
	if not _active:
		return
	var recreated := (w != _w or h != _h or not _out_d.is_valid())
	if not _ensure_targets(w, h, raw_a_bytes, raw_d_bytes):
		_active = false
		_failed = true
		return
	if not recreated:
		if not raw_a_bytes.is_empty():
			_rd.texture_update(_raw_a, 0, raw_a_bytes)
		_rd.texture_update(_raw_d, 0, raw_d_bytes)
	var total := w * h
	var pc := PackedByteArray()
	pc.resize(32)
	pc.encode_u32(0, w)
	pc.encode_u32(4, total)
	pc.encode_u32(8, active_cells)
	pc.encode_u32(12, 1 if do_ease else 0)
	pc.encode_float(16, shown)
	pc.encode_float(20, settled)
	pc.encode_u32(24, 0)
	pc.encode_u32(28, 0)
	var groups := (total + 63) / 64
	var cl := _rd.compute_list_begin()
	_rd.compute_list_bind_compute_pipeline(cl, _pipeline)
	_rd.compute_list_bind_uniform_set(cl, _uniform_set, 0)
	_rd.compute_list_set_push_constant(cl, pc, pc.size())
	_rd.compute_list_dispatch(cl, groups, 1, 1)
	_rd.compute_list_end()


func dispose() -> void:
	if _rd == null:
		return
	RenderingServer.call_on_render_thread(_dispose_on_render_thread)
	_tex_rd = null
	_rd = null


func _dispose_on_render_thread() -> void:
	_active = false
	_free_targets()
	if _pipeline.is_valid():
		_rd.free_rid(_pipeline)
		_pipeline = RID()
	if _shader.is_valid():
		_rd.free_rid(_shader)
		_shader = RID()
