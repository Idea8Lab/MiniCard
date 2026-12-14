import sys, math, ezdxf
from ezdxf import colors
from ezdxf.render import forms
doc = ezdxf.new("R2018", setup=True)
doc.layers.add("WALLS", color=1)
doc.layers.add("Hidden", color=3).off()
doc.layers.add("Frozen", color=4).freeze()
doc.layers.add("Mixed Case", true_color=ezdxf.rgb2int((10, 200, 120)))
msp = doc.modelspace()
msp.add_line((0, 0, 0), (10, 5, 2), dxfattribs={"layer": "WALLS"})
msp.add_lwpolyline([(0, 0, 0, 0, 0.5), (4, 0, 0, 0, 0), (4, 3, 0, 0, -1), (0, 3)], format="xyseb", close=True,
                   dxfattribs={"layer": "Mixed Case", "elevation": 1.5})
msp.add_lwpolyline([(1, 1), (3, 2), (5, 1)], dxfattribs={"layer": "WALLS", "extrusion": (0.6, 0.0, 0.8), "elevation": 2})
msp.add_circle((3, 4, 1), 2, dxfattribs={"extrusion": (0, 0, -1), "color": 5})
msp.add_circle((0, 0, 0), 1.5, dxfattribs={"extrusion": (1, 1, 1), "true_color": ezdxf.rgb2int((255, 0, 128))})
msp.add_arc((1, 1, 0), 3, 200, 40, dxfattribs={"layer": "Hidden"})
msp.add_ellipse((0, 0, 3), major_axis=(4, 2, 0), ratio=0.4, start_param=0.3, end_param=4.0)
msp.add_ellipse((10, 10, 0), major_axis=(0, 3, 0), ratio=0.5)
msp.add_polyline3d([(0, 0, 0), (1, 2, 3), (4, 5, 1), (7, 1, 0)], dxfattribs={"layer": "Frozen"})
msp.add_polyline2d([(0, 0), (5, 0), (5, 5)], format="xy", close=True, dxfattribs={"elevation": (0, 0, 4)})
msp.add_3dface([(0, 0, 0), (2, 0, 0), (2, 2, 1), (0, 2, 1)], dxfattribs={"layer": "Roof"})
msp.add_3dface([(2, 0, 0), (4, 0, 0), (2, 2, 1)], dxfattribs={"layer": "Roof"})
pf = msp.add_polyface(dxfattribs={"layer": "Cube"})
cube = forms.cube().scale(2, 3, 4).translate(5, 5, 0)
pf.append_faces([[cube.vertices[i] for i in face] for face in cube.faces])
pf.optimize()
grid = msp.add_polymesh((4, 5), dxfattribs={"layer": "Terrain"})
for m in range(4):
    for n in range(5):
        grid.set_mesh_vertex((m, n), (m * 2.0, n * 1.5, math.sin(m) * math.cos(n)))
msp.add_text("hello", dxfattribs={"insert": (0, 0)})
msp.add_mtext("note")
block = doc.blocks.new("DOOR")
block.add_line((0, 0), (1, 0))
msp.add_blockref("DOOR", (3, 3))
mesh = msp.add_mesh()
with mesh.edit_data() as data:
    data.vertices = [(0, 0, 0), (1, 0, 0), (0, 1, 0)]
    data.faces = [(0, 1, 2)]
msp.add_spline([(0, 0), (1, 2), (3, 1), (4, 4)])
doc.saveas(sys.argv[1])
