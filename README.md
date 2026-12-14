# MiniCad

A parametric 3D drawing application written in modern C++20. You draw boxes, spheres, cylinders, cones, tori and polylines directly on a snapping work plane. You can then select, move and edit them, with full undo/redo. Scenes save to a text format, open and save AutoCAD DXF drawings, and export to OBJ or binary STL.

The geometry, scene, tools and I/O live in a GPU-free core library with 106 unit tests. The desktop front end is a thin layer on GLFW, OpenGL 3.3 and Dear ImGui.

![MiniCad feature tour](docs/images/demo.gif)

*The GIF above was recorded by the app itself: `minicad --record demo.mp4` plays a scripted tour through the real input pipeline.*

![Main window](docs/images/hero.png)

## Features

- **Drawing tools**: Box, Sphere, Cylinder, Cone, Torus and Polyline. Each is a click-move-click workflow (base first, then height), with a live translucent preview and grid snapping. Drag gestures work too.
- **Parametric objects**: every object keeps its defining parameters (size, radius, segments and so on). Edit them in the Properties panel and the mesh regenerates.
- **Selection and move gizmo**: ray picking against triangles and polylines, Shift-click multi-select, and an axis-constrained translate gizmo that snaps to the grid.
- **Undo/redo for everything**: creation, deletion, gizmo moves, property edits and visibility toggles all go through one command stack, which also tracks unsaved changes.
- **Measurements**: world-space triangle count, surface area, volume (divergence theorem), watertightness check and bounding size.
- **Camera**: orbit, pan and zoom, perspective and orthographic projection, standard views, and frame selection.
- **AutoCAD interchange**: DXF import (R12 through 2018+) and DXF R12 export, covering lines, polylines with arc bulges, circles, arcs, ellipses, 3D faces, polyface and polygon meshes, layers and colours. See [AutoCAD DXF and DWG](#autocad-dxf-and-dwg).
- **Files**: a human-readable `.minicad` scene format whose parser reports line numbers on error, plus Wavefront OBJ and binary STL export.

| Drawing a box (height step) | Moving along an axis |
| --- | --- |
| ![Drawing a box](docs/images/draw-box.png) | ![Move gizmo](docs/images/move-gizmo.png) |
| **Closed polyline with editable points** | **Top view** |
| ![Polyline](docs/images/polyline.png) | ![Top view](docs/images/top-view.png) |

## Building

You need CMake 3.25+ and a C++20 compiler (Clang 16+, GCC 12+ or MSVC 2022). GLFW, Dear ImGui and GoogleTest are fetched automatically.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/src/app/minicad                  # opens the sample scene
./build/src/app/minicad my-scene.minicad
```

On Linux, install the X11 and GL headers first (`sudo apt install xorg-dev libgl1-mesa-dev`).

| CMake option | Default | Purpose |
| --- | --- | --- |
| `MINICAD_BUILD_APP` | `ON` | Build the desktop app (off = core library and tests only) |
| `MINICAD_BUILD_TESTS` | `ON` | Build the GoogleTest suite |
| `MINICAD_WARNINGS_AS_ERRORS` | `OFF` | `-Werror` / `/WX` |
| `MINICAD_SANITIZE` | `OFF` | AddressSanitizer + UndefinedBehaviorSanitizer |

Command-line flags: `minicad drawing.dxf` opens a DXF directly. `--convert IN OUT` converts between `.minicad`, `.dxf`, `.obj` and `.stl` without opening a window. `--screenshot out.bmp` renders a few frames, saves the window and exits. `--select NAME` selects an object on startup. `--record out.mp4` plays the scripted tour and records it (needs `ffmpeg` on `PATH`).

## Controls

| Input | Action |
| --- | --- |
| Left click | Use the active tool |
| Right drag, middle drag, or Alt + left drag | Orbit |
| Shift + orbit drag | Pan |
| Scroll | Zoom |
| Right click or Enter | Finish polyline |
| Esc | Cancel the current tool step, then deselect |
| Q L B S C O T | Select, Polyline, Box, Sphere, Cylinder, Cone, Torus |
| Delete / Backspace | Delete selection |
| Ctrl+Z, Ctrl+Shift+Z | Undo, redo |
| Ctrl+D, Ctrl+A | Duplicate, select all |
| F | Frame selection (or the whole scene) |
| 7 / 1 / 3 / 0 | Top / Front / Right / Isometric |
| P, G, W | Toggle orthographic, grid snapping, wireframe |

On macOS, use Cmd instead of Ctrl.

## Architecture

```
src/core   (minicad_core: pure C++20, no GPU or windowing dependencies)
  math/      Vec, Mat4 (Gauss-Jordan inverse with partial pivoting), Quat, Ray/Plane/Aabb, intersections
  geometry/  Mesh (area, volume, closed-manifold check), primitive generators
  scene/     Shape (std::variant of parametric shapes), Entity, Scene (ray picking), Selection
  edit/      Command pattern (add/remove/replace/composite), CommandStack, WorkPlane snapping
  view/      OrbitCamera (Z-up, perspective/ortho, screen rays and projection)
  tools/     Tool interface, SelectTool (picking + gizmo), PrimitiveTool, PolylineTool
  io/        .minicad reader/writer, DXF reader/writer, AutoCAD Color Index palette, OBJ and binary STL export
src/app    (minicad executable)
  gl/        Hand-written OpenGL loader (X-macro function table resolved through glfwGetProcAddress)
  render/    RAII shader/buffer wrappers, Renderer (mesh cache keyed by entity revision), screenshots
  ui/        Application (window, input routing, actions), ImGui panels, scripted demo recorder
tests/     GoogleTest suites for math, intersection, meshes, scene, commands, camera, tools, I/O, DXF
tools/dxf  ezdxf scripts that check MiniCad's DXF output and import against an independent parser
```

The tools never touch the GPU. They receive pointer events in viewport pixels, turn them into rays through the camera, and change the scene only through commands. That keeps every interaction testable. `ToolTest` drives the real Box, Polyline and gizmo tools by projecting world points to pixels:

```
mouse click in viewport
  → Application::handleViewportInput()        (ImGui IO → viewport-local pixel)
      → Tool::pointerDown(ctx, event)
          → OrbitCamera::rayThrough(pixel)     (inverse view-projection unproject)
          → WorkPlane::pointUnder(ray)         (ray/plane hit, grid snap)
          IF the shape is complete:
              → CommandStack::execute(AddEntityCommand)
                  → Scene::insert(entity)      (mesh built from the parametric Shape)
  → Tool::buildOverlay(ctx, overlay)           (preview entity + guide lines)
  → Renderer::render(scene, overlay, camera)
      → re-upload only meshes whose Entity::revision() changed
```

Property edits in the panel are applied live. When the widget is released, the edit is recorded as one `ReplaceEntityCommand` holding the before and after states, so a drag on a slider undoes in a single step.

## Scene file format

```
minicad 1

entity "Base Plate"
  color 0.56 0.6 0.66
  visible 1
  position 0 0 0
  rotation 0 0 0
  scale 1 1 1
  box 6 4 0.25
end

entity "Outline"
  ...
  polyline 1 4  0 0 0  11.4 0 0  11.4 6.4 0  0 6.4 0
end
```

The shape lines are `box w d h`, `sphere r segments rings`, `cylinder r h segments`, `cone r h segments`, `torus R r segments sides` and `polyline closed count x y z ...`. Imported meshes are written as `mesh vertexCount triangleCount` followed by `v x y z` and `f a b c` lines. Floats are written with `max_digits10` precision, so files round-trip exactly.

## AutoCAD DXF and DWG

AutoCAD's own format, DWG, is closed and needs either the paid ODA SDK or a GPL library. MiniCad uses DXF instead. DXF is AutoCAD's documented exchange format, and every CAD package reads and writes it.

| | |
| --- | --- |
| **Open or import** | `File → Open...` (replaces the scene), `File → Import AutoCAD DXF...` (adds to the scene as one undoable step), or `minicad drawing.dxf` |
| **Export** | `File → Export → AutoCAD DXF (R12)...` or `minicad --convert scene.minicad out.dxf` |
| **DWG** | Convert DWG ↔ DXF with the free [ODA File Converter](https://www.opendesign.com/guestfiles/oda_file_converter), then open the DXF in MiniCad |

![A DXF drawing generated by ezdxf, opened in MiniCad](docs/images/dxf-import.png)

**Import** reads ASCII DXF of any version.

- **Entities**: LINE, LWPOLYLINE (bulge arcs included), 2D and 3D POLYLINE, polyface and polygon-mesh POLYLINE, 3DFACE (merged into one mesh per layer and colour), CIRCLE, ARC and ELLIPSE.
- **Placement**: planar entities are placed with their extrusion direction, using AutoCAD's arbitrary-axis algorithm (OCS to WCS).
- **Colours**: ACI colours, true colours (group 420) and BYLAYER resolve against the layer table.
- **Visibility**: entities on off or frozen layers come in hidden.
- **Skipped**: anything else (TEXT, INSERT/blocks, SPLINE, HATCH, 3DSOLID, MESH and so on) is counted and listed in the status bar, for example `Imported 13 objects from 14 DXF entities; skipped 1 INSERT, 1 MESH, 1 MTEXT, 1 SPLINE, 1 TEXT`.
- **Bad input**: malformed files fail with the DXF line number, and binary DXF is rejected with a clear message.

**Export** writes DXF R12 (AC1009), the version every CAD program accepts.

- **Solids**: each solid becomes a POLYFACE mesh. Meshes over R12's 32,767-vertex limit fall back to 3DFACEs.
- **Polylines**: each polyline becomes a 3D POLYLINE.
- **Layers**: each object gets its own layer, named after the object. Hidden objects go on layers that are turned off.
- **Colours**: colours map to the nearest AutoCAD Color Index entry.

**Limits**

- Curves come in as 64-segment polylines and solids as triangle meshes, so imported objects are no longer parametric. You can still move, rotate and scale them.
- R12 layer names are uppercase ASCII, so `Base Plate` comes back as `BASE_PLATE`.
- DXF R12 has no true colour, so exported colours snap to the 255-entry ACI palette.

**Validation**: the unit tests cover hand-written DXF fixtures and export→import round trips. `tools/dxf` also checks MiniCad against [ezdxf](https://ezdxf.mozman.github.io/), an independent DXF library, in both directions.

- **Export**: ezdxf's auditor reports no errors on MiniCad's R12 output, and its mesh diagnostics find every exported solid closed with the expected volume.
- **Import**: `examples/mixed-entities.dxf` is an AutoCAD 2018 (AC1032) drawing generated by ezdxf. Every supported entity imports within 0.1% of ezdxf's own bounding box. The only difference comes from turning curves into segments.

```
python3 -m venv .venv && .venv/bin/pip install ezdxf
minicad --convert scene.minicad out.dxf && .venv/bin/python tools/dxf/check_export.py out.dxf
minicad --convert examples/mixed-entities.dxf mixed.minicad && .venv/bin/python tools/dxf/compare_import.py examples/mixed-entities.dxf mixed.minicad
```

It has not been tested inside AutoCAD itself.

## Continuous integration

GitHub Actions builds and tests on Ubuntu, macOS and Windows. A separate job runs the core tests under ASan and UBSan.
