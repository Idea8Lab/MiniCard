import sys

import ezdxf
from ezdxf.render import MeshVertexMerger


def main(path):
    doc = ezdxf.readfile(path)
    auditor = doc.audit()
    print(f"version {doc.dxfversion}, audit errors {len(auditor.errors)}, fixes {len(auditor.fixes)}")
    for error in auditor.errors:
        print("  error:", error)

    for layer in doc.layers:
        print(f"LAYER {layer.dxf.name:12s} color {layer.dxf.color:4d} {'off' if layer.is_off() else 'on'}")

    for entity in doc.modelspace():
        if entity.dxftype() == "POLYLINE" and entity.is_poly_face_mesh:
            mesh = MeshVertexMerger.from_polyface(entity)
            report = mesh.diagnose()
            print(f"POLYFACE {entity.dxf.layer:12s} vertices {len(mesh.vertices)} faces {len(mesh.faces)} "
                  f"closed {report.is_closed_surface} volume {report.volume():.4f}")
        elif entity.dxftype() == "POLYLINE":
            print(f"POLYLINE {entity.dxf.layer:12s} points {len(list(entity.points()))} closed {entity.is_closed}")
        else:
            print(f"{entity.dxftype():8s} {entity.dxf.layer}")
    return 1 if auditor.errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
