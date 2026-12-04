#!/usr/bin/env python3
"""Makes tests/world/two_boxes.glb: two boxes in one model, for the world
library's physics test (a model that doesn't fall is solid where its
meshes are, not all of the box round it). Python's standard library only.

  Left    a box a metre across, its bottom on the ground, 1.5 to the left
  Right   the same, 1.5 to the right: a 2 metre gap between them

Run it from Cabby's folder: python3 tools/make-two-boxes.py
"""
import json
import struct

# a box a metre across, from the ground up: its corners and triangles
corners = []
for y in (0.0, 1.0):
    for x, z in ((-0.5, -0.5), (0.5, -0.5), (0.5, 0.5), (-0.5, 0.5)):
        corners.append((x, y, z))
sides = [(0, 1, 2), (0, 2, 3), (4, 6, 5), (4, 7, 6)]
for k in range(4):
    a, b = k, (k + 1) % 4
    sides += [(a, b + 4, b), (a, a + 4, b + 4)]

data = bytearray()
for c in corners:
    data += struct.pack("<3f", *c)
places = len(data)
for t in sides:
    data += struct.pack("<3H", *t)
while len(data) % 4:
    data += b"\0"

gltf = {
    "asset": {"version": "2.0", "generator": "Cabby's tools/make-two-boxes.py"},
    "scene": 0,
    "scenes": [{"nodes": [0, 1]}],
    "nodes": [
        {"name": "Left", "mesh": 0, "translation": [-1.5, 0, 0]},
        {"name": "Right", "mesh": 0, "translation": [1.5, 0, 0]},
    ],
    "meshes": [{"name": "Box", "primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "material": 0}]}],
    "materials": [{"name": "Stone", "pbrMetallicRoughness": {"baseColorFactor": [0.6, 0.6, 0.65, 1]}}],
    "buffers": [{"byteLength": len(data)}],
    "bufferViews": [
        {"buffer": 0, "byteOffset": 0, "byteLength": places, "target": 34962},
        {"buffer": 0, "byteOffset": places, "byteLength": len(sides) * 6, "target": 34963},
    ],
    "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": len(corners), "type": "VEC3",
         "min": [-0.5, 0, -0.5], "max": [0.5, 1, 0.5]},
        {"bufferView": 1, "componentType": 5123, "count": len(sides) * 3, "type": "SCALAR"},
    ],
}
text = json.dumps(gltf, separators=(",", ":")).encode()
while len(text) % 4:
    text += b" "
glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(text) + 8 + len(data))
glb += struct.pack("<II", len(text), 0x4E4F534A) + text
glb += struct.pack("<II", len(data), 0x004E4942) + bytes(data)
with open("tests/world/two_boxes.glb", "wb") as f:
    f.write(glb)
