"""Fit a diaper to Grab3D's CC0 Baby Toddler mesh while preserving its skin weights."""

import json
import struct
import sys
from pathlib import Path


source, output = map(Path, sys.argv[1:3])
with source.open("rb") as glb:
    assert glb.read(12)[:8] == b"glTF\x02\0\0\0"
    size, kind = struct.unpack("<I4s", glb.read(8))
    assert kind == b"JSON"
    model = json.loads(glb.read(size))
    size, kind = struct.unpack("<I4s", glb.read(8))
    assert kind == b"BIN\0"
    data = bytearray(glb.read(size))

primitive = model["meshes"][0]["primitives"][0]
accessors = model["accessors"]
views = model["bufferViews"]


def offset(accessor):
    view = views[accessor["bufferView"]]
    return view.get("byteOffset", 0) + accessor.get("byteOffset", 0)


positions = accessors[primitive["attributes"]["POSITION"]]
stride = views[positions["bufferView"]].get("byteStride", 12)
start = offset(positions)
points = [struct.unpack_from("<3f", data, start + i * stride) for i in range(positions["count"])]
indices = accessors[primitive["indices"]]
assert indices["componentType"] == 5125
faces = struct.iter_unpack("<3I", data[offset(indices):offset(indices) + indices["count"] * 4])
parts = [[], [], []]
for face in faces:
    y = sum(points[i][1] for i in face) / 3
    section = 2 if .399 <= y < .421 else 1 if .277 <= y < .399 else 0
    parts[section].extend(face)

for name, color, roughness in (
    ("Diaper_Cotton", [.92, .94, .98, 1], .87),
    ("Diaper_Waistband", [.23, .68, .68, 1], .78),
):
    model["materials"].append({
        "name": name,
        "pbrMetallicRoughness": {"baseColorFactor": color, "metallicFactor": 0, "roughnessFactor": roughness},
    })

for i, (x, y, z) in enumerate(points):
    padding = max(0.0, min(1.0, (y - .258) / .04, (.428 - y) / .034))
    struct.pack_into("<3f", data, start + i * stride, x * (1 + .08 * padding), y, z * (1 + .18 * padding))

primitives = []
for material, values in enumerate(parts):
    assert values
    block = struct.pack(f"<{len(values)}I", *values)
    views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(block), "target": 34963})
    data.extend(block)
    accessors.append({"bufferView": len(views) - 1, "componentType": 5125,
                      "count": len(values), "type": "SCALAR", "min": [min(values)], "max": [max(values)]})
    primitives.append({**primitive, "material": material, "indices": len(accessors) - 1})

model["meshes"][0]["primitives"] = primitives
model["meshes"][0]["name"] = "BabyDiapered"
model["nodes"][24]["name"] = "BabyDiapered"
model.pop("animations", None)
model["buffers"][0]["byteLength"] = len(data)
document = json.dumps(model, separators=(",", ":")).encode()
document += b" " * (-len(document) % 4)
output.write_bytes(struct.pack("<4sIII4s", b"glTF", 2, 28 + len(document) + len(data), len(document), b"JSON")
                   + document + struct.pack("<I4s", len(data), b"BIN\0") + data)
