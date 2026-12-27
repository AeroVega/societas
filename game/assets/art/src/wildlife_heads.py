# The heads of the four-legged animals (wildlife.py, quadruped): a skull for each kind of beast, drawn as it is seen
# from the side and from above, its lids and eyes, and the end of its snout.
#   HEADS      the kinds. Along the head u runs from the poll (0) to the nose (1); heights and widths are in half
#              breadths of the skull (`skull` of the species), heights counted from the line between poll and nose
#   carve      lays a head's flesh on the solid
#   lids, eyeball, lashes, nose   shells of their own, so that their edges stay sharp whatever the skin is thinned to
import math
from types import SimpleNamespace

import numpy as np

import early_animals as ea
import wildlife_sculpt as ws
from wildlife_sculpt import st, unit, v3

# face    (u, top, underside at the lips, half width): brow, bridge and upper jaw
# jaw     (u, top, underside, half width): the lower jaw
# cheek   (x, u, v, half sizes across, along and up): the muscle over the angle of the jaw
# eye     (u, v), eye_r its radius in lengths of the head, look (how far it faces forward, and up)
# lid     how far it opens: (toward the nose, back, up, down) degrees, `keen` how pointed its corners are
# brow    how far the ridge over the eye stands out, bone the cheekbone under it
# mouth   (u of its corner, how far the corner turns up), nose the kind of its nose, at (u, v), wide and high
HEADS = {
    "deer": dict(
        face=((-0.02, 0.6, -0.5, 0.6), (0.09, 0.84, -0.55, 0.78), (0.22, 0.93, -0.55, 0.86), (0.35, 0.86, -0.52, 0.86), (0.48, 0.66, -0.5, 0.66), (0.64, 0.5, -0.5, 0.52), (0.8, 0.4, -0.52, 0.47), (0.905, 0.28, -0.5, 0.45)),
        jaw=((0.12, -0.25, -0.9, 0.46), (0.23, -0.35, -1.22, 0.48), (0.4, -0.45, -1.14, 0.42), (0.6, -0.5, -1.0, 0.35), (0.78, -0.52, -0.96, 0.33), (0.875, -0.52, -0.92, 0.29)),
        cheek=(0.44, 0.27, -0.52, 0.34, 0.60, 0.50), eye=(0.365, 0.36), eye_r=0.058, look=(0.26, 0.06), lid=(68, 60, 36, 34), keen=1.6, brow=0.9, bone=0.8, mouth=(0.66, 0.06), nose="deer", nose_at=(0.945, 0.03), nose_size=(0.41, 0.31), pupil=(1.0, 0.52)),
    "gazelle": dict(
        face=((-0.02, 0.6, -0.5, 0.62), (0.09, 0.86, -0.55, 0.8), (0.22, 0.97, -0.55, 0.88), (0.35, 0.92, -0.52, 0.9), (0.48, 0.74, -0.5, 0.68), (0.64, 0.58, -0.5, 0.51), (0.8, 0.44, -0.5, 0.43), (0.91, 0.28, -0.48, 0.39)),
        jaw=((0.12, -0.25, -0.86, 0.46), (0.23, -0.35, -1.14, 0.47), (0.4, -0.45, -1.06, 0.4), (0.6, -0.5, -0.92, 0.32), (0.78, -0.5, -0.88, 0.29), (0.875, -0.5, -0.84, 0.25)),
        cheek=(0.44, 0.27, -0.50, 0.34, 0.55, 0.46), eye=(0.37, 0.38), eye_r=0.07, look=(0.24, 0.08), lid=(68, 62, 42, 38), keen=1.65, brow=1.0, bone=0.7, mouth=(0.68, 0.06), nose="goat", nose_at=(0.95, 0.06), nose_size=(0.32, 0.28), pupil=(1.0, 0.52)),
    "goat": dict(
        face=((-0.02, 0.58, -0.5, 0.62), (0.09, 0.82, -0.55, 0.8), (0.22, 0.94, -0.55, 0.88), (0.35, 0.92, -0.52, 0.9), (0.48, 0.82, -0.5, 0.72), (0.64, 0.68, -0.5, 0.55), (0.8, 0.5, -0.5, 0.47), (0.9, 0.32, -0.48, 0.43)),
        jaw=((0.12, -0.25, -0.88, 0.46), (0.23, -0.35, -1.14, 0.47), (0.4, -0.45, -1.08, 0.42), (0.6, -0.5, -0.98, 0.35), (0.78, -0.5, -0.96, 0.34), (0.875, -0.5, -0.92, 0.31)),
        cheek=(0.44, 0.27, -0.50, 0.34, 0.52, 0.46), eye=(0.355, 0.42), eye_r=0.052, look=(0.22, 0.10), lid=(66, 58, 34, 32), keen=1.6, brow=1.2, bone=0.8, mouth=(0.68, 0.05), nose="goat", nose_at=(0.945, 0.06), nose_size=(0.36, 0.3), pupil=(1.05, 0.34)),
    "ox": dict(
        face=((-0.02, 0.62, -0.55, 0.72), (0.08, 0.86, -0.58, 0.88), (0.22, 0.9, -0.58, 0.96), (0.36, 0.82, -0.56, 0.94), (0.5, 0.68, -0.56, 0.78), (0.66, 0.56, -0.56, 0.7), (0.8, 0.48, -0.58, 0.71), (0.885, 0.36, -0.56, 0.7)),
        jaw=((0.12, -0.25, -0.9, 0.52), (0.24, -0.4, -1.2, 0.55), (0.42, -0.5, -1.16, 0.52), (0.62, -0.56, -1.1, 0.5), (0.76, -0.58, -1.12, 0.52), (0.845, -0.58, -1.08, 0.47)),
        cheek=(0.50, 0.28, -0.48, 0.34, 0.52, 0.48), eye=(0.36, 0.34), eye_r=0.046, look=(0.20, 0.06), lid=(66, 58, 34, 32), keen=1.6, brow=1.3, bone=0.8, mouth=(0.64, 0.05), nose="ox", nose_at=(0.955, -0.02), nose_size=(0.62, 0.42), pupil=(1.05, 0.50)),
    "horse": dict(
        face=((-0.02, 0.58, -0.5, 0.58), (0.09, 0.78, -0.55, 0.76), (0.22, 0.86, -0.55, 0.86), (0.35, 0.8, -0.52, 0.86), (0.48, 0.68, -0.5, 0.7), (0.64, 0.55, -0.5, 0.57), (0.78, 0.46, -0.52, 0.53), (0.9, 0.36, -0.52, 0.55)),
        jaw=((0.1, -0.25, -0.9, 0.44), (0.21, -0.35, -1.32, 0.47), (0.36, -0.45, -1.28, 0.44), (0.52, -0.5, -1.02, 0.39), (0.7, -0.52, -0.92, 0.36), (0.8, -0.54, -1.0, 0.39), (0.875, -0.55, -0.98, 0.35)),
        cheek=(0.42, 0.25, -0.60, 0.36, 0.72, 0.62), eye=(0.355, 0.40), eye_r=0.046, look=(0.22, 0.06), lid=(68, 60, 36, 32), keen=1.65, brow=1.2, bone=1.1, mouth=(0.74, 0.02), nose="horse", nose_at=(0.915, 0.02), nose_size=(0.155, 0.23), pupil=(1.05, 0.52)),
    "camel": dict(
        face=((-0.02, 0.60, -0.45, 0.62), (0.09, 0.84, -0.50, 0.82), (0.22, 0.92, -0.50, 0.90), (0.34, 0.84, -0.48, 0.90), (0.46, 0.56, -0.46, 0.66), (0.60, 0.44, -0.46, 0.50), (0.76, 0.42, -0.50, 0.50), (0.885, 0.32, -0.52, 0.48)),
        jaw=((0.12, -0.20, -0.80, 0.44), (0.23, -0.32, -1.04, 0.46), (0.40, -0.42, -0.92, 0.40), (0.60, -0.50, -0.80, 0.34), (0.76, -0.52, -0.94, 0.38), (0.86, -0.54, -1.00, 0.34)),
        cheek=(0.44, 0.27, -0.44, 0.34, 0.52, 0.42), eye=(0.345, 0.40), eye_r=0.05, look=(0.24, 0.06), lid=(66, 58, 28, 32), keen=1.6, brow=1.7, bone=0.7, mouth=(0.60, 0.08), nose="camel", nose_at=(0.90, 0.10), nose_size=(0.10, 0.26), pupil=(1.05, 0.52), lashes=1.0, split=1.0),
    "giraffe": dict(
        face=((-0.02, 0.60, -0.50, 0.62), (0.09, 0.86, -0.55, 0.84), (0.22, 0.98, -0.55, 0.92), (0.35, 0.96, -0.52, 0.92), (0.48, 0.72, -0.50, 0.70), (0.64, 0.50, -0.50, 0.54), (0.80, 0.36, -0.52, 0.50), (0.91, 0.24, -0.54, 0.46)),
        jaw=((0.12, -0.25, -0.90, 0.46), (0.22, -0.35, -1.14, 0.48), (0.40, -0.45, -0.98, 0.42), (0.60, -0.52, -0.84, 0.34), (0.78, -0.54, -0.86, 0.32), (0.865, -0.56, -0.86, 0.28)),
        cheek=(0.44, 0.27, -0.48, 0.34, 0.56, 0.44), eye=(0.365, 0.38), eye_r=0.053, look=(0.24, 0.06), lid=(68, 60, 32, 34), keen=1.6, brow=1.4, bone=0.7, mouth=(0.68, 0.05), nose="camel", nose_at=(0.935, 0.02), nose_size=(0.09, 0.22), pupil=(1.0, 0.56), lashes=0.9),
    "dog": dict(
        face=((-0.02, 0.52, -0.42, 0.56), (0.09, 0.78, -0.46, 0.78), (0.22, 0.88, -0.46, 0.9), (0.34, 0.82, -0.44, 0.88), (0.44, 0.6, -0.44, 0.68), (0.56, 0.47, -0.44, 0.53), (0.74, 0.41, -0.45, 0.47), (0.9, 0.33, -0.44, 0.41)),
        jaw=((0.14, -0.2, -0.74, 0.44), (0.26, -0.3, -0.94, 0.46), (0.44, -0.38, -0.88, 0.42), (0.62, -0.42, -0.8, 0.36), (0.78, -0.43, -0.76, 0.31), (0.885, -0.43, -0.72, 0.26)),
        cheek=(0.52, 0.27, -0.16, 0.34, 0.52, 0.42), eye=(0.395, 0.34), eye_r=0.046, look=(0.95, 0.20), lid=(64, 54, 25, 24), keen=1.5, tilt=10, brow=0.6, bone=1.2, mouth=(0.5, 0.1), nose="dog", nose_at=(0.955, 0.12), nose_size=(0.25, 0.22), pupil=(0.72, 0.72), pads=1.0, whiskers=0.7),
    "fox": dict(
        face=((-0.02, 0.5, -0.42, 0.58), (0.09, 0.74, -0.46, 0.82), (0.22, 0.82, -0.46, 0.96), (0.34, 0.76, -0.44, 0.9), (0.45, 0.5, -0.42, 0.62), (0.58, 0.35, -0.39, 0.42), (0.76, 0.26, -0.37, 0.33), (0.91, 0.19, -0.35, 0.28)),
        jaw=((0.14, -0.2, -0.68, 0.44), (0.26, -0.3, -0.8, 0.44), (0.44, -0.36, -0.72, 0.36), (0.62, -0.38, -0.64, 0.27), (0.78, -0.37, -0.59, 0.22), (0.885, -0.36, -0.55, 0.18)),
        cheek=(0.58, 0.26, -0.14, 0.36, 0.52, 0.42), eye=(0.40, 0.28), eye_r=0.052, look=(0.90, 0.22), lid=(66, 56, 25, 23), keen=1.45, tilt=11, brow=0.5, bone=1.0, mouth=(0.46, 0.12), nose="dog", nose_at=(0.962, 0.05), nose_size=(0.18, 0.155), pupil=(0.42, 0.8), pads=0.7, whiskers=1.0),
    "cat": dict(
        face=((0.0, 0.5, -0.42, 0.64), (0.1, 0.76, -0.46, 0.88), (0.24, 0.88, -0.46, 1.0), (0.4, 0.84, -0.46, 0.96), (0.54, 0.64, -0.46, 0.72), (0.66, 0.52, -0.47, 0.56), (0.78, 0.45, -0.48, 0.52), (0.885, 0.36, -0.46, 0.47)),
        jaw=((0.14, -0.15, -0.72, 0.56), (0.28, -0.3, -0.9, 0.58), (0.46, -0.4, -0.94, 0.52), (0.64, -0.46, -0.94, 0.46), (0.78, -0.47, -0.94, 0.42), (0.865, -0.47, -0.9, 0.36)),
        cheek=(0.62, 0.28, -0.1, 0.36, 0.52, 0.46), eye=(0.515, 0.32), eye_r=0.064, look=(1.35, 0.12), lid=(66, 58, 27, 24), keen=1.4, tilt=22, brow=0.7, bone=1.1, mouth=(0.62, 0.1), nose="cat", nose_at=(0.955, 0.08), nose_size=(0.27, 0.21), pupil=(0.62, 0.62), pads=1.1, whiskers=1.7),
    "bear": dict(
        face=((-0.02, 0.5, -0.45, 0.62), (0.09, 0.74, -0.5, 0.84), (0.24, 0.88, -0.5, 0.94), (0.38, 0.8, -0.48, 0.88), (0.49, 0.56, -0.46, 0.66), (0.62, 0.48, -0.46, 0.55), (0.78, 0.44, -0.47, 0.51), (0.89, 0.37, -0.45, 0.46)),
        jaw=((0.14, -0.2, -0.76, 0.5), (0.27, -0.32, -0.96, 0.5), (0.45, -0.42, -0.92, 0.46), (0.62, -0.45, -0.86, 0.41), (0.77, -0.45, -0.82, 0.37), (0.855, -0.45, -0.78, 0.32)),
        cheek=(0.58, 0.28, -0.12, 0.38, 0.55, 0.48), eye=(0.43, 0.32), eye_r=0.038, look=(0.95, 0.14), lid=(62, 54, 34, 32), keen=1.6, tilt=10, brow=1.2, bone=1.0, mouth=(0.50, 0.08), nose="dog", nose_at=(0.95, 0.14), nose_size=(0.29, 0.24), pupil=(0.74, 0.74), pads=0.8),
    "marmot": dict(
        face=((-0.02, 0.48, -0.42, 0.62), (0.1, 0.7, -0.46, 0.84), (0.26, 0.8, -0.46, 0.92), (0.42, 0.76, -0.46, 0.84), (0.58, 0.66, -0.46, 0.68), (0.74, 0.56, -0.47, 0.57), (0.88, 0.38, -0.46, 0.48)),
        jaw=((0.12, -0.15, -0.7, 0.48), (0.28, -0.3, -0.84, 0.5), (0.48, -0.4, -0.84, 0.45), (0.66, -0.45, -0.82, 0.4), (0.82, -0.47, -0.78, 0.33)),
        cheek=(0.62, 0.34, -0.12, 0.42, 0.75, 0.50), eye=(0.42, 0.36), eye_r=0.054, look=(0.35, 0.14), lid=(62, 58, 44, 40), keen=1.85, brow=0.7, bone=0.6, mouth=(0.68, 0.06), nose="hare", nose_at=(0.955, 0.08), nose_size=(0.23, 0.18), pupil=(0.9, 0.9), pads=1.7, whiskers=0.9, shut=0.08),
    "hare": dict(
        face=((-0.02, 0.46, -0.42, 0.56), (0.1, 0.7, -0.46, 0.74), (0.26, 0.88, -0.46, 0.82), (0.42, 0.92, -0.46, 0.78), (0.58, 0.84, -0.47, 0.66), (0.74, 0.69, -0.48, 0.55), (0.88, 0.46, -0.48, 0.45)),
        jaw=((0.12, -0.15, -0.72, 0.46), (0.28, -0.3, -0.9, 0.48), (0.48, -0.42, -0.88, 0.43), (0.66, -0.47, -0.86, 0.38), (0.83, -0.49, -0.8, 0.31)),
        cheek=(0.50, 0.32, -0.16, 0.34, 0.68, 0.46), eye=(0.44, 0.44), eye_r=0.074, look=(0.18, 0.10), lid=(64, 60, 46, 42), keen=1.8, brow=0.8, bone=0.5, mouth=(0.74, 0.05), nose="hare", nose_at=(0.955, 0.08), nose_size=(0.22, 0.17), pupil=(0.9, 0.9), pads=1.4, whiskers=1.5, shut=0.08),
    "monkey": dict(
        face=((0.02, 0.62, -0.45, 0.64), (0.18, 0.90, -0.50, 0.88), (0.36, 0.98, -0.50, 0.94), (0.52, 0.86, -0.48, 0.86), (0.64, 0.50, -0.48, 0.62), (0.76, 0.18, -0.50, 0.44), (0.86, 0.02, -0.50, 0.37)),
        jaw=((0.22, -0.20, -0.74, 0.50), (0.40, -0.36, -0.86, 0.50), (0.58, -0.46, -0.84, 0.42), (0.74, -0.52, -0.82, 0.34), (0.825, -0.54, -0.80, 0.29)),
        cheek=(0.52, 0.46, -0.20, 0.36, 0.50, 0.42), eye=(0.675, 0.26), eye_x=0.385, eye_r=0.062, look=(3.4, 0.05), lid=(60, 56, 30, 26), keen=1.7, tilt=4, brow=0.8, bone=0.9, mouth=(0.70, 0.05), nose="monkey", nose_at=(0.925, -0.16), nose_size=(0.24, 0.15), pupil=(0.7, 0.7)),
    "boar": dict(
        face=((-0.02, 0.66, -0.5, 0.66), (0.08, 0.86, -0.54, 0.84), (0.22, 0.86, -0.54, 0.88), (0.36, 0.74, -0.52, 0.8), (0.52, 0.58, -0.5, 0.65), (0.68, 0.46, -0.48, 0.54), (0.82, 0.38, -0.46, 0.49), (0.9, 0.37, -0.44, 0.46)),
        jaw=((0.1, -0.2, -0.98, 0.52), (0.22, -0.34, -1.22, 0.56), (0.4, -0.42, -1.1, 0.5), (0.6, -0.46, -0.94, 0.42), (0.76, -0.46, -0.86, 0.37), (0.87, -0.45, -0.8, 0.31)),
        cheek=(0.52, 0.24, -0.46, 0.38, 0.66, 0.52), eye=(0.37, 0.36), eye_r=0.036, look=(0.40, 0.10), lid=(62, 54, 32, 30), keen=1.55, brow=1.5, bone=0.9, mouth=(0.52, 0.14), nose="disc", nose_at=(1.0, -0.02), nose_size=(0.5, 0.47), pupil=(0.70, 0.70)),
    "pig": dict(
        face=((-0.02, 0.62, -0.5, 0.7), (0.08, 0.86, -0.54, 0.88), (0.22, 0.88, -0.54, 0.92), (0.36, 0.72, -0.5, 0.84), (0.48, 0.48, -0.48, 0.71), (0.62, 0.37, -0.46, 0.6), (0.76, 0.36, -0.45, 0.54), (0.85, 0.39, -0.42, 0.51)),
        jaw=((0.1, -0.2, -0.92, 0.58), (0.24, -0.34, -1.12, 0.62), (0.42, -0.42, -1.06, 0.56), (0.6, -0.44, -0.94, 0.46), (0.74, -0.44, -0.86, 0.4), (0.85, -0.43, -0.8, 0.33)),
        cheek=(0.58, 0.28, -0.46, 0.42, 0.60, 0.50), eye=(0.38, 0.34), eye_r=0.036, look=(0.45, 0.10), lid=(62, 54, 30, 30), keen=1.55, brow=1.2, bone=0.8, mouth=(0.50, 0.16), nose="disc", nose_at=(0.965, 0.0), nose_size=(0.52, 0.47), pupil=(0.70, 0.70)),
    "hippo": dict(
        face=((-0.02, 0.60, -0.55, 0.74), (0.08, 0.76, -0.60, 0.86), (0.22, 0.76, -0.60, 0.88), (0.36, 0.60, -0.52, 0.80), (0.50, 0.44, -0.44, 0.72), (0.64, 0.46, -0.46, 0.86), (0.78, 0.54, -0.52, 1.06), (0.86, 0.46, -0.52, 1.02)),
        jaw=((0.08, -0.20, -1.02, 0.66), (0.22, -0.36, -1.16, 0.70), (0.40, -0.48, -1.04, 0.66), (0.58, -0.54, -1.00, 0.72), (0.72, -0.60, -1.04, 0.84), (0.81, -0.60, -0.98, 0.80)),
        cheek=(0.58, 0.24, -0.48, 0.42, 0.62, 0.52), eye=(0.31, 0.7), eye_x=0.5, eye_r=0.032, look=(0.32, 0.12), lid=(62, 58, 38, 34), keen=1.7, brow=1.2, bone=0.6, mouth=(0.36, 0.20), nose="hippo", nose_at=(0.86, 0.62), nose_size=(0.13, 0.10), pupil=(0.9, 0.5), pads=0.0, shut=0.1),
    "elephant": dict(
        face=((-0.05, 0.62, -0.70, 0.78), (0.10, 0.95, -0.72, 0.96), (0.28, 0.98, -0.70, 0.98), (0.46, 0.74, -0.62, 0.84), (0.64, 0.42, -0.56, 0.66), (0.82, 0.18, -0.50, 0.54), (0.92, 0.06, -0.46, 0.50)),
        jaw=((0.10, -0.40, -0.98, 0.52), (0.30, -0.55, -1.12, 0.52), (0.50, -0.62, -1.06, 0.40), (0.66, -0.66, -1.00, 0.28), (0.74, -0.68, -0.96, 0.20)),
        cheek=(0.56, 0.30, -0.36, 0.40, 0.42, 0.46), eye=(0.50, 0.12), eye_r=0.045, look=(0.30, 0.0), lid=(62, 54, 32, 30), keen=1.6, brow=1.0, bone=0.9, mouth=(0.60, 0.05), nose="trunk", nose_at=(0.94, -0.10), nose_size=(0.4, 0.4), pupil=(0.60, 0.60), lashes=0.7),
}

# The noses that are a shell of their own, and how deep each is set, in half breadths of itself.
SHELLS = {"dog": 0.10, "cat": 0.16, "deer": -0.02, "ox": 0.0, "goat": 0.14, "hare": 0.12, "monkey": 0.22, "disc": -0.32}


def measure(kind, sk, hl, poll, hw, over, eye=1.0):
    """Where the parts of a head are, for its flesh, its paint and its shells alike."""
    h = dict(HEADS[kind])
    at = lambda x, u, vv: v3(x, *(poll + hw * u * hl + over * vv)[1:])
    face, jaw = np.array(h["face"], float), np.array(h["jaw"], float)

    def side_of(u, v):
        """How far out the face's skin is at a height."""
        top, bot, w = (np.interp(u, face[:, 0], face[:, i]) for i in (1, 2, 3))
        a = np.clip(abs(v - (top + bot) / 2) / ((top - bot) / 2), 0, 0.98)
        return w * (1 - a ** 2.5) ** 0.4
    u, v = h["eye"]
    er = h["eye_r"] * hl * eye
    x = h["eye_x"] * sk if "eye_x" in h else side_of(u, v) * sk - er * 0.60
    look = unit(v3(1, 0, 0) + hw * h["look"][0] + over * h["look"][1])
    lips = lambda uu: float(np.interp(uu, face[:, 0], face[:, 2])) - 0.02
    corner = h["mouth"][0]
    line = [(uu, lips(uu) + h["mouth"][1] * st(corner + 0.14, corner, np.float64(uu))) for uu in np.linspace(1.02, corner, 9)]
    wide_at = lambda uu: float(np.interp(uu, face[:, 0], face[:, 3]))
    nose = at(0, h["nose_at"][0], h["nose_at"][1] * sk)
    return SimpleNamespace(**{k: h.get(k) for k in ("cheek", "nose", "nose_size", "pupil", "lid", "keen", "brow", "bone")}, face=face, jaw=jaw, at=at, sk=sk, hl=hl, hw=hw, over=over, eye=at(x, u, v * sk), eye_u=u, eye_v=v, er=er, look=look,
                           line=line, corner=corner, wide_at=wide_at, side_of=side_of, tip=nose, nose_u=h["nose_at"][0], nose_v=h["nose_at"][1], mz=wide_at(0.88) * sk, mh=0.5 * sk * float(np.interp(0.88, face[:, 0], face[:, 1] - face[:, 2])),
                           tilt=h.get("tilt", 6), lashes=h.get("lashes", 0.0), pads=h.get("pads", 0.0), split=h.get("split", 0.0), whiskers=h.get("whiskers", 0.0), shut=h.get("shut", 0.0), on_top="eye_x" in h and h["eye_r"] < 0.05)


def carve(S, m, fine, down):
    """Lays the head on the solid: skull and upper jaw, lower jaw, cheeks, brow and cheekbone, and the mouth."""
    P = lambda x, u, v: m.at(x * m.sk, u, v * m.sk)
    sk, hl = m.sk, m.hl
    turn = (-down, 0, 0)
    mass = lambda rows, k, n, power: S.tube([(*P(0, u, (t + b) / 2), w * sk, (t - b) / 2 * sk, (t - b) / 2 * sk) for u, t, b, w in rows], k, n, power=power)
    mass(m.face, 0.018, 44, 2.5)
    chin = m.jaw[-1][0]
    mass([(u, t + 0.36, b, max(w, m.wide_at(u) * (0.90 - 0.14 * st(chin - 0.16, chin, np.float64(u))))) for u, t, b, w in m.jaw], 0.10 * sk, 34, 2.4)
    x, u, v, a, along, c = m.cheek
    S.both(P(x, u, v), (a * sk, along * sk, c * sk), 0.16 * sk, turn)
    ux, vx, er, eye = m.eye_u, m.eye_v, m.er, m.eye
    x0 = eye[0] / sk
    e = er / sk
    # The cheekbone, from under the eye back to the root of the ear, and on along the face.
    b = m.bone
    S.tube([(*P(x0 * 0.98, ux - 0.62 * sk / hl, vx - 0.62), 0.09 * b * sk, 0.09 * b * sk, 0.09 * b * sk), (*P(x0 + 0.02, ux - 0.10 * sk / hl, vx - 1.75 * e - 0.05), 0.12 * b * sk, 0.10 * b * sk, 0.10 * b * sk), (*P(m.side_of(ux + 0.12, vx - 0.42) * 0.86, ux + 0.13, vx - 0.46), 0.08 * b * sk, 0.09 * b * sk, 0.09 * b * sk)], 0.14 * sk, 16)
    # The hollow of the temple behind the eye, and the one before it.
    if not m.on_top:
        S.both(P(m.side_of(ux - 0.13, vx) + 0.12, ux - 0.62 * sk / hl, vx + 0.02), (0.16 * sk, 0.26 * sk, 0.22 * sk), 0.16 * sk, turn, cut=True)
    S.both(P(m.side_of(ux + 0.12, vx - 0.12) + 0.085, ux + 1.9 * er / hl + 0.055, vx - 0.10), (0.11 * sk, 0.32 * sk, 0.14 * sk), 0.12 * sk, turn, cut=True)
    # The eye's own mound and its socket; the lids lie over them.
    S.both(eye - m.look * er * 0.30, (er * 1.42, er * 1.50, er * 1.42), er * 0.55, turn)
    if m.on_top:          # eyes that stand up over the skull, each on a knob of its own
        S.both(eye - m.look * er * 0.9 - m.over * er * 1.3, (er * 2.0, er * 2.9, er * 2.1), er * 1.3, turn)
    r = m.brow
    if not m.on_top:
        ahead = eye + m.hw * er * 1.75 + m.over * er * 0.95 - v3(er * 0.55, 0, 0)          # (its front end lies on the face, however fast that narrows)
        ahead[0] = min(ahead[0], m.side_of(ux + 1.75 * er / hl, vx + 0.95 * e) * sk - er * 0.30)
        S.tube([(*ahead, er * 0.36 * r, er * 0.34 * r, er * 0.34 * r), (*(eye + m.over * er * 1.40 - v3(er * 0.10, 0, 0)), er * 0.46 * r, er * 0.38 * r, er * 0.38 * r), (*(eye - m.hw * er * 1.75 + m.over * er * 0.85 - v3(er * 0.30, 0, 0)), er * 0.34 * r, er * 0.32 * r, er * 0.32 * r)], er * 0.75, 16)
    S.both(eye + m.look * er * 1.02, (er * 0.98, er * 1.02, er * 0.98), er * 0.12, cut=True)
    # The pads that carry the whiskers, with the cleft between them.
    if m.pads:
        g = m.pads
        w = m.wide_at(0.86)
        S.both(P(w * 0.52, 0.875, -0.20), (w * (0.44 + 0.07 * g) * sk, (0.24 + 0.05 * g) * sk, (0.20 + 0.03 * g) * sk), 0.08 * sk, turn)
    # The slit of the mouth, deepest in front.
    S.tube([(*P(0, uu, vv), (m.wide_at(min(uu, 0.95)) * 0.5 + 0.55) * sk, fine * 0.85, fine * 0.85) for uu, vv in m.line], fine * 0.8, 24, cut=True)
    # (the lips meet a little way in)
    S.tube([(*P(0, uu, vv), m.wide_at(uu) * f * sk, 0.17 * sk, 0.17 * sk) for uu, vv, f in ((m.corner - 0.10, m.line[-1][1], 0.90), (m.corner + 0.06, m.line[-1][1] - 0.02, 0.92), ((m.corner + 0.86) / 2, m.line[4][1], 0.88 + m.shut), (0.86, m.line[2][1], 0.82 + m.shut))], fine * 0.4, 14, power=2.6)
    if m.pads or m.split:
        S.tube([(0, *P(0, 0.93, -0.06)[1:], fine * 0.9, 0.07 * sk, 0.07 * sk), (0, *P(0, 1.02, -0.30)[1:], fine * 0.9, 0.09 * sk, 0.09 * sk)], fine * 1.6, 8, cut=True)
    # Openings straight into the skin, where there is no pad to bear them.
    un, vn = m.nose_u, m.nose_v
    wn, hn = m.nose_size
    if m.nose == "horse":
        c = P(m.side_of(un, vn) * 0.90, un, vn)
        S.both(c - v3(0.05 * sk, 0, 0), (0.20 * sk, 0.30 * sk, 0.26 * sk), 0.07 * sk, turn)
        S.both(c + v3(0.10 * sk, 0, 0) + m.hw * 0.08 * sk, (0.13 * sk, wn * sk, hn * sk), fine, (-down - 24, 0, -34), cut=True)
        S.both(c + v3(0.02 * sk, 0, 0) - m.hw * 0.10 * sk + m.over * 0.17 * sk, (0.10 * sk, 0.13 * sk, 0.07 * sk), fine, turn, cut=True)
    elif m.nose == "camel":
        c = P(m.side_of(un, vn) * (0.88 if m.split else 0.76), un, vn)
        S.both(c - v3(0.03 * sk, 0, 0) + m.over * 0.03 * sk, (0.15 * sk, 0.27 * sk, 0.17 * sk), 0.06 * sk, turn)
        S.tube([(*(c + v3(0.06 * sk, 0, 0) + m.hw * hn * 0.70 * sk - m.over * 0.10 * sk), 0.15 * sk, wn * 0.44 * sk, wn * 0.44 * sk), (*(c + v3(0.10 * sk, 0, 0)), 0.15 * sk, wn * 0.62 * sk, wn * 0.62 * sk), (*(c + v3(0.08 * sk, 0, 0) - m.hw * hn * 0.85 * sk + m.over * 0.07 * sk), 0.13 * sk, wn * 0.30 * sk, wn * 0.30 * sk)], fine * 0.8, 12, cut=True)
    elif m.nose == "hippo":
        S.both(P(0.46, un, vn - 0.12), (0.24 * sk, 0.30 * sk, 0.22 * sk), 0.10 * sk, turn)
        S.tube([(*P(0.36, un + 0.035, vn + 0.10), 0.055 * sk, 0.085 * sk, 0.085 * sk), (*P(0.48, un - 0.005, vn + 0.13), 0.070 * sk, 0.085 * sk, 0.085 * sk), (*P(0.60, un + 0.010, vn + 0.08), 0.050 * sk, 0.070 * sk, 0.070 * sk)], fine, 10, cut=True)
    if m.nose == "camel" and m.split:
        S.ball(tuple(P(0, 0.90, -0.92)), (0.30 * sk, 0.24 * sk, 0.20 * sk), 0.10 * sk, turn)          # a loose lower lip


def seat(S, m):
    """Sets the nose on the end of the snout as it came out, so that it is neither buried in it nor stands off it."""
    if m.nose in SHELLS:
        start = m.at(0, 0.80, m.nose_v * m.sk)
        m.tip = start + m.hw * (S.edge(start, m.hw, 0.4 * m.hl) - SHELLS[m.nose] * m.nose_size[0] * m.sk)
        m.nose_u = 0.80 + float((m.tip - start) @ m.hw) / m.hl


# --- Eyes ----------------------------------------------------------------------------------------------------

def eye_frame(m, side=1):
    """The way an eye looks, the way along the head across it, and up."""
    look = m.look * v3(side, 1, 1)
    up = unit(m.over * math.cos(math.radians(m.tilt)) + m.hw * -math.sin(math.radians(m.tilt)) * -1.0)
    ahead = unit(np.cross(up, look)) if side < 0 else unit(np.cross(look, up))
    if ahead @ m.hw < 0:
        ahead = -ahead
    ahead = unit(ahead - look * (ahead @ look))
    up = np.cross(ahead, look)
    if up @ m.over < 0:
        up = -up
    return look, ahead, up


def eyeball(m, H, iris, lod, side=1):
    """Pupil, iris with a dark edge, and the white that shows only in the corners. Gives points, faces, colours, normals."""
    look, ahead, up = eye_frame(m, side)
    c, r = m.eye * v3(side, 1, 1) * H, m.er * H
    seg = (18, 8)[lod]
    pw, ph = m.pupil
    iris = np.array(iris)
    black, edge, white = np.array((0.003, 0.003, 0.004)), iris * 0.16, np.array((0.30, 0.235, 0.19))
    # (degrees off the middle, colour, how far the ring is still shaped like the pupil)
    cuts = ((0, black, 1), (0.92, black, 1), (1.0, iris * 1.10, 1), (37, iris * 0.62, 0), (43, edge, 0), (48, edge, 0), (54, white, 0), (105, white * 0.6, 0)) if lod == 0 else ((0, black, 1), (1.0, black, 1), (42, iris * 0.6, 0), (48, edge, 0), (100, edge, 0))
    v, col = [], []
    for deg, tone, own in cuts:
        for k in range(seg):
            t = k / seg * math.tau
            if own:
                a = 36.0 * deg
                x, y = math.radians(a * pw) * math.cos(t), math.radians(a * ph) * math.sin(t)
                off = math.hypot(x, y)
                d = (ahead * x + up * y) / max(off, 1e-9)
            else:
                off, d = math.radians(deg), ahead * math.cos(t) + up * math.sin(t)
            v.append(look * math.cos(off) + d * math.sin(off))
            shade = 1.0 if tone is black else 0.50 + 0.62 * (0.5 - 0.5 * math.sin(t)) + (0.10 if k % 2 else -0.06)          # lit from above through the cornea: brightest below
            col.append(tone * shade)
    f = []
    for i in range(len(cuts) - 1):
        for k in range(seg):
            j = (k + 1) % seg
            f += [(i * seg + k, (i + 1) * seg + k, (i + 1) * seg + j), (i * seg + k, (i + 1) * seg + j, i * seg + j)]
    n = np.array(v)
    return c + n * r, outward(n, np.array(f)), np.array(col), n


def outward(v, f):
    t = v[f]
    if np.einsum('ij,ij->i', t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() < 0:
        return f[:, ::-1]
    return f


def opening(m, t):
    """How far the lids stand open, in degrees off the middle, in the direction t (0 toward the nose, a quarter up)."""
    front, back, top, low = m.lid
    c, s = np.cos(t), np.sin(t)
    a, b = np.where(c > 0, front, back), np.where(s > 0, top, low)
    return ((np.abs(c) / a) ** m.keen + (np.abs(s) / b) ** m.keen) ** (-1 / m.keen)


def lids(m, H, lod, side=1):
    """Both lids in one ring about the eye: a dark wet edge, the roll of the lid, the crease over it, and out under
    the skin. Gives points, faces, how far each point is from the edge (0 to 1), and how much it is the upper lid."""
    look, ahead, up = eye_frame(m, side)
    seg = (22, 10)[lod]
    t = np.arange(seg) / seg * math.tau
    gap = opening(m, t)
    high = np.clip(np.sin(t), 0, 1)
    rings = ((0, 0.985, 0.0), (0, 1.10, 0.10), (7, 1.19, 0.35), (17, 1.235, 0.6), (27, 1.20, 0.8), (36, 1.20, 0.95), (52, 0.86, 1.0)) if lod == 0 else ((0, 1.02, 0.0), (12, 1.22, 0.5), (55, 1.05, 1.0))
    c, r = m.eye * v3(side, 1, 1) * H, m.er * H
    v, far, lid = [], [], []
    for add, size, way in rings:
        off = np.radians(np.minimum(gap + add * (1 + 0.15 * high), 118))
        size = size + (0.05 * high * (0.2 < way < 0.9))          # the upper lid is the thicker
        d = look * np.cos(off)[:, None] + (ahead * np.cos(t)[:, None] + up * np.sin(t)[:, None]) * np.sin(off)[:, None]
        v.append(c + d * (r * np.broadcast_to(size, t.shape))[:, None])
        far.append(np.full(seg, way))
        lid.append(high)
    f = []
    for i in range(len(rings) - 1):
        for k in range(seg):
            j = (k + 1) % seg
            f += [(i * seg + k, (i + 1) * seg + k, (i + 1) * seg + j), (i * seg + k, (i + 1) * seg + j, i * seg + j)]
    v = np.concatenate(v)
    return v, outward(v - c, np.array(f)), np.concatenate(far), np.concatenate(lid)


def lashes(m, H, side=1):
    """A fringe on the upper lid, curving out and down over the eye."""
    look, ahead, up = eye_frame(m, side)
    c, r = m.eye * v3(side, 1, 1) * H, m.er * H
    v, f = [], []
    for i, t in enumerate(np.radians(np.linspace(28, 158, 11))):
        off = math.radians(float(opening(m, np.array([t]))[0]) + 2)
        d = look * math.cos(off) + (ahead * math.cos(t) + up * math.sin(t)) * math.sin(off)
        root = c + d * r * 1.12
        way = unit(look * 1.0 + ahead * math.cos(t) * 0.75 + up * 0.05)
        across = unit(np.cross(way, up))
        long = r * m.lashes * (0.75 + 0.25 * math.sin(t))
        w = r * 0.075
        v += [root - across * w, root + across * w, root + way * long * 0.6 - up * long * 0.10, root + way * long + up * long * 0.05]
        f += [(4 * i, 4 * i + 1, 4 * i + 2), (4 * i + 2, 4 * i + 1, 4 * i + 3)]
    return np.array(v), np.array(f)


def whiskers(m, H, side=1):
    """Stiff hairs from the pads at the end of the snout, swept back and drooping."""
    out = v3(side, 0, 0)
    v, f = [], []
    n = 7
    for i in range(n):
        row, back = i % 3, i / (n - 1)
        u, h = 0.93 - 0.11 * back, -0.12 - 0.13 * row
        root = m.at(side * m.side_of(min(u, 0.89), h) * 0.97 * m.sk, u, h * m.sk)
        way = unit(out * 1.0 - m.hw * (0.15 + 0.55 * back) + m.over * (0.12 - 0.16 * row))
        long = m.whiskers * m.sk * (0.75 + 0.35 * back)
        across = unit(np.cross(way, m.hw)) * 0.011 * m.sk
        mid = root + way * long * 0.5
        v += [root - across, root + across, mid - across * 0.7, mid + across * 0.7, root + way * long - m.over * long * 0.05]
        f += [(5 * i, 5 * i + 1, 5 * i + 3), (5 * i, 5 * i + 3, 5 * i + 2), (5 * i + 2, 5 * i + 3, 5 * i + 4)]
    return np.array(v) * H, np.array(f)


# --- Noses ----------------------------------------------------------------------------------------------------

def nose(m, thinned):
    """The bare end of a snout as a solid of its own, drawn about its tip (x across, y ahead, z up) in half
    breadths of the skull. Gives (points, faces, how dark: 1 down in the nostrils) at each level of detail."""
    w, h = m.nose_size
    kind = m.nose
    if kind not in SHELLS:
        return None
    step = w * 0.050
    S = ws.Flesh((0, -1.3 * w, -1.5 * max(w, h)), (1.35 * w, 1.1 * w, 1.4 * max(w, h)), step)
    k = 1.6 * step
    holes = []

    def hole(c, r, turn=(0, 0, 0)):
        S.both(c, r, k * 0.7, turn, cut=True)
        holes.append((np.array(c), np.array(r)))
    if kind == "dog":
        S.ball((0, -0.20 * w, 0.02 * h), (0.80 * w, 0.72 * w, 0.86 * h), k)
        S.both((0.52 * w, -0.14 * w, -0.06 * h), (0.46 * w, 0.62 * w, 0.62 * h), 0.12 * w)
        S.ball((0, 0.02 * w, -0.62 * h), (0.34 * w, 0.44 * w, 0.52 * h), 0.12 * w)
        hole((0.44 * w, 0.44 * w, -0.06 * h), (0.185 * w, 0.42 * w, 0.24 * h), (0, 0, -16))
        hole((0.80 * w, 0.16 * w, -0.26 * h), (0.30 * w, 0.30 * w, 0.10 * h), (0, 22, -40))
        S.tube([(0, 0.56 * w, 0.55 * h, 0.035 * w, 0.06 * w, 0.06 * w), (0, 0.56 * w, -0.40 * h, 0.05 * w, 0.10 * w, 0.10 * w), (0, 0.44 * w, -1.15 * h, 0.05 * w, 0.10 * w, 0.10 * w)], k * 0.7, 12, cut=True)
    elif kind == "cat":
        S.tube([(0, -0.20 * w, 0.42 * h, 0.90 * w, 0.46 * w, 0.46 * w), (0, 0.00 * w, 0.05 * h, 0.80 * w, 0.42 * w, 0.42 * w), (0, 0.06 * w, -0.45 * h, 0.40 * w, 0.32 * w, 0.32 * w), (0, 0.02 * w, -0.95 * h, 0.12 * w, 0.24 * w, 0.24 * w)], k, 16, power=2.4)
        hole((0.56 * w, 0.32 * w, -0.16 * h), (0.20 * w, 0.36 * w, 0.15 * h), (0, 34, -24))
        hole((0.86 * w, 0.10 * w, 0.00 * h), (0.20 * w, 0.30 * w, 0.09 * h), (0, 20, -40))
        S.tube([(0, 0.44 * w, 0.10 * h, 0.035 * w, 0.05 * w, 0.05 * w), (0, 0.34 * w, -1.1 * h, 0.05 * w, 0.09 * w, 0.09 * w)], k * 0.7, 10, cut=True)
    elif kind in ("deer", "ox"):
        full = 1.0 if kind == "ox" else 0.0
        S.ball((0, -0.26 * w, 0), ((0.88 + 0.06 * full) * w, 0.52 * w, 0.96 * h), k)
        S.both((0.56 * w, -0.24 * w, 0.18 * h), (0.42 * w, 0.44 * w, 0.62 * h), 0.14 * w)
        hole((0.70 * w, 0.18 * w, 0.20 * h), ((0.21 - 0.03 * full) * w, 0.32 * w, 0.20 * h), (0, 26, -34))
        hole((0.97 * w, -0.06 * w, 0.36 * h), (0.15 * w, 0.28 * w, 0.09 * h), (0, 30, -40))
        S.tube([(0, 0.26 * w, 0.20 * h, 0.018 * w, 0.03 * w, 0.03 * w), (0, 0.24 * w, -1.1 * h, 0.030 * w, 0.06 * w, 0.06 * w)], k * 0.7, 10, cut=True)
    elif kind == "goat":
        S.both((0.40 * w, -0.30 * w, 0.12 * h), (0.58 * w, 0.44 * w, 0.66 * h), 0.12 * w, (0, 24, 0))
        S.ball((0, -0.24 * w, -0.16 * h), (0.52 * w, 0.44 * w, 0.76 * h), 0.22 * w)
        S.tube([(0.36 * w, 0.24 * w, -0.24 * h, 0.13 * w, 0.24 * w, 0.24 * w), (0.66 * w, 0.14 * w, 0.10 * h, 0.12 * w, 0.24 * w, 0.24 * w), (0.94 * w, -0.10 * w, 0.44 * h, 0.09 * w, 0.22 * w, 0.22 * w)], k * 0.7, 12, cut=True)
        holes += [(np.array((x * w, y * w, z * h)), np.array((0.16 * w, 0.3 * w, 0.2 * h))) for x, y, z in ((0.40, 0.18, -0.20), (0.66, 0.08, 0.10), (0.92, -0.12, 0.42))]
        S.tube([(0, 0.24 * w, 0.10 * h, 0.03 * w, 0.05 * w, 0.05 * w), (0, 0.22 * w, -1.1 * h, 0.05 * w, 0.09 * w, 0.09 * w)], k * 0.7, 10, cut=True)
    elif kind == "hare":
        S.both((0.36 * w, -0.16 * w, 0.10 * h), (0.52 * w, 0.52 * w, 0.52 * h), 0.12 * w, (0, 16, 0))
        S.ball((0, -0.06 * w, -0.48 * h), (0.22 * w, 0.36 * w, 0.60 * h), 0.12 * w)
        hole((0.50 * w, 0.26 * w, -0.06 * h), (0.24 * w, 0.30 * w, 0.12 * h), (0, 36, -28))
        S.tube([(0, 0.40 * w, 0.20 * h, 0.04 * w, 0.07 * w, 0.07 * w), (0, 0.32 * w, -1.1 * h, 0.06 * w, 0.10 * w, 0.10 * w)], k * 0.7, 10, cut=True)
    elif kind == "monkey":
        S.ball((0, -0.30 * w, 0.25 * h), (0.42 * w, 0.52 * w, 0.90 * h), 0.12 * w)
        S.both((0.52 * w, -0.28 * w, -0.10 * h), (0.40 * w, 0.50 * w, 0.72 * h), 0.14 * w)
        hole((0.44 * w, 0.20 * w, -0.32 * h), (0.20 * w, 0.34 * w, 0.26 * h), (24, 24, -10))
    elif kind == "disc":
        S.tube([(0, -0.55 * w, 0, 0.90 * w, 0.92 * h, 0.92 * h), (0, -0.05 * w, 0, 0.97 * w, 1.0 * h, 0.96 * h)], k, 8, power=2.3)
        S.ball((0, 0.62 * w, 0), (1.5 * w, 0.55 * w, 1.5 * h), k, cut=True)                       # cut off flat in front
        S.ball((0, 0.15 * w, 0.02 * h), (0.80 * w, 0.115 * w, 0.78 * h), k * 1.4, cut=True)          # and a little hollow, inside its rim
        hole((0.36 * w, 0.02 * w, 0.02 * h), (0.190 * w, 0.42 * w, 0.31 * h), (0, 12, 0))
        S.tube([(0, 0.05 * w, 0.95 * h, 0.03 * w, 0.05 * w, 0.05 * w), (0, 0.05 * w, 0.50 * h, 0.02 * w, 0.04 * w, 0.04 * w)], k * 0.7, 8, cut=True)
    S.work()
    whole = S.mesh("Nose")
    out = []
    for tris in ({"disc": 760, "ox": 460}.get(kind, 420), 110):
        p, f = thinned(tris, whole)
        a = np.abs(p) * v3(1, 0, 0) + p * v3(0, 1, 1)
        dark = np.zeros(len(p))
        for c, r in holes:
            dark = np.maximum(dark, st(1.18, 0.86, np.linalg.norm((a - c) / r, axis=1)))
        out.append((p, f, dark))
    return out
