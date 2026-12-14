import sys, shlex, ezdxf
from ezdxf import bbox
doc = ezdxf.readfile(sys.argv[1])
msp = doc.modelspace()
supported = {"LINE", "LWPOLYLINE", "CIRCLE", "ARC", "ELLIPSE", "POLYLINE"}
expected = []
faces = {}
for e in msp:
    t = e.dxftype()
    if t in supported:
        expected.append((e.dxf.layer, bbox.extents([e], fast=False), t))
    elif t == "3DFACE":
        faces.setdefault(e.dxf.layer.upper(), []).append(e)
for layer, group in faces.items():
    expected.append((group[0].dxf.layer, bbox.extents(group), "3DFACE"))

objects = []
cur = None
for line in open(sys.argv[2]):
    tok = shlex.split(line)
    if not tok: continue
    k = tok[0]
    if k == "entity": cur = {"name": tok[1], "pts": [], "visible": True}
    elif k == "position": cur["pos"] = list(map(float, tok[1:4]))
    elif k == "color": cur["color"] = list(map(float, tok[1:4]))
    elif k == "visible": cur["visible"] = tok[1] == "1"
    elif k == "polyline":
        n = int(tok[2]); v = list(map(float, tok[3:]))
        cur["pts"] = [v[i*3:i*3+3] for i in range(n)]; cur["kind"] = "polyline"; cur["closed"] = tok[1] == "1"
    elif k == "mesh": cur["kind"] = "mesh"; cur["tris"] = int(tok[2])
    elif k == "v": cur["pts"].append(list(map(float, tok[1:4])))
    elif k == "end": objects.append(cur)

print(f"ezdxf supported entities/groups: {len(expected)}   minicad objects: {len(objects)}")
worst = 0.0
for (layer, box, t), obj in zip(expected, objects):
    p = obj["pos"]
    pts = [[a + b for a, b in zip(q, p)] for q in obj["pts"]]
    lo = [min(q[i] for q in pts) for i in range(3)]
    hi = [max(q[i] for q in pts) for i in range(3)]
    size = max(box.size.x, box.size.y, box.size.z)
    err = max(max(abs(lo[i] - box.extmin[i]), abs(hi[i] - box.extmax[i])) for i in range(3))
    worst = max(worst, err / size)
    extra = f" tris={obj['tris']}" if obj.get("kind") == "mesh" else f" pts={len(pts)} closed={obj['closed']}"
    print(f"{t:10s} {layer:11s} -> {obj['name']:11s} visible={obj['visible']!s:5s} color={[round(c,3) for c in obj['color']]} bbox err={err:.5f} (size {size:.2f}){extra}")
print(f"worst bbox error relative to size: {worst:.5f}")
sys.exit(0 if len(expected) == len(objects) and worst < 0.002 else 1)
