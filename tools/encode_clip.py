# Encodes a sequence of PNG or JPEG frames (0000.png, 0001.png, ...) to an H.264 MP4 with the
# ffmpeg that ships inside Blender (sprint 13: there is no ffmpeg on PATH).
#
#   blender --background --factory-startup --python tools/encode_clip.py -- <frames dir> <out.mp4> [fps] [quality]
#
# quality is Blender's constant-rate-factor name (HIGH by default; MEDIUM or LOW
# for long, busy clips that would otherwise run to tens of megabytes).
import os
import sys

import bpy

args = sys.argv[sys.argv.index("--") + 1:]
frames_dir, out_path = os.path.abspath(args[0]), os.path.abspath(args[1])
fps = int(args[2]) if len(args) > 2 else 24
quality = args[3] if len(args) > 3 else "HIGH"
files = sorted(f for f in os.listdir(frames_dir) if f.lower().endswith((".png", ".jpg")))
if not files:
    raise SystemExit("no frames in " + frames_dir)

scene = bpy.context.scene
img = bpy.data.images.load(os.path.join(frames_dir, files[0]))
w, h = img.size
w, h = w - w % 2, h - h % 2  # H.264 takes even sizes only
scene.render.resolution_x, scene.render.resolution_y = w, h
scene.render.resolution_percentage = 100
scene.render.fps = fps
scene.frame_start, scene.frame_end = 1, len(files)
seq = scene.sequence_editor_create()
strips = seq.strips if hasattr(seq, "strips") else seq.sequences
strip = strips.new_image("frames", os.path.join(frames_dir, files[0]), 1, 1)
for f in files[1:]:
    strip.elements.append(f)
strip.frame_final_duration = len(files)
r = scene.render
if hasattr(r.image_settings, "media_type"):  # Blender 5: video is a media type of its own
    r.image_settings.media_type = "VIDEO"
r.image_settings.file_format = "FFMPEG"
r.ffmpeg.format = "MPEG4"
r.ffmpeg.codec = "H264"
r.ffmpeg.constant_rate_factor = quality
r.ffmpeg.ffmpeg_preset = "GOOD"
r.filepath = out_path
r.use_file_extension = False
scene.view_settings.view_transform = "Standard"
bpy.ops.render.render(animation=True)
print("ENCODED %s (%d frames, %dx%d, %d fps)" % (out_path, len(files), w, h, fps))
