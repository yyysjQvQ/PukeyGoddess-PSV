"""Generate conservative visibility sets for the two stops of SM_Board01.
Run after regenerating src/board_mesh.inc. Rotating frames use the full mesh.
"""
from pathlib import Path
import re
import numpy as np
from table_visibility import mask, checksum


def generate(mesh, dest):
    code = mesh.read_text(encoding="utf-8")
    def section(name):
        return code.split("constexpr " + name + "[]={")[1].split("};")[0]
    v = np.array(re.findall(r"-?[0-9.]+(?=f)", section("Vtx vertices")), "<f4").reshape(-1, 5)
    ids = np.array(re.findall(r"\d+", section("u16 elements")), "<u2").reshape(-1, 3)
    parts = [(int(i), int(n)) for i, n in re.findall(r"{(\d+),(\d+),{", section("Part parts"))]
    assert len(parts) == 6 and ids.max() < len(v)
    assert sum(n for i, n in parts) == ids.size and all(i % 3 == n % 3 == 0 for i, n in parts)
    pivot = np.array(re.findall(r"-?[0-9.]+(?=f)", code.split("Vec pivot{")[1].split("}")[0]), "<f4")
    yaw = float(code.split("float yaw=")[1].split("f")[0])
    eye = np.array([0, 40, 170]) - pivot
    visible = np.zeros(len(ids), np.uint8)
    for stop in range(2):
        angle = np.deg2rad(yaw + 180 * stop)
        c, s = np.cos(angle), np.sin(angle)
        model = v[:, :3] @ np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])
        # Keep all intersections and grazes. Expand every candidate by
        # about half a screen pixel at the original 70 degree camera.
        keep = mask(model[ids], eye, margin=.0007, depth=.000012)
        visible[keep] |= 1 << stop
        print("board stop", stop, "triangles", int(keep.sum()), "/", len(ids))
    out = ["// Generated from src/board_mesh.inc by tools/board_visibility.py.",
           "#pragma once", "namespace boardView {",
           "constexpr u32 vertexHash=0x%08xu,indexHash=0x%08xu;" % (checksum(v.tobytes()), checksum(ids.tobytes())),
           "constexpr float yaw=%.9ff;" % yaw,
           "constexpr Vec pivot{%.9ff,%.9ff,%.9ff};" % tuple(pivot),
           "constexpr u8 visible[]={"]
    for i in range(0, len(visible), 48):
        out.append(" " + ",".join(map(str, visible[i:i+48])) + ",")
    out += ["};", "}", ""]
    dest.write_text("\n".join(out), encoding="utf-8")


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    generate(root/"src/board_mesh.inc", root/"src/board_visibility.inc")
