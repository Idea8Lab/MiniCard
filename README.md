# MiniCad

A parametric 3D drawing application written in modern C++20. You draw boxes, spheres, cylinders, cones, tori and polylines directly on a snapping work plane. You can then select, move and edit them, with full undo/redo. Scenes save to a text format and export to OBJ or binary STL.

The geometry, scene, tools and I/O live in a GPU-free core library with 83 unit tests. The desktop front end is a thin layer on GLFW, OpenGL 3.3 and Dear ImGui.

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

Command-line flags: `--screenshot out.bmp` renders a few frames, saves the window and exits. `--select NAME` selects an object on startup. `--record out.mp4` plays the scripted tour and records it (needs `ffmpeg` on `PATH`).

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
  io/        .minicad reader/writer, OBJ and binary STL export
src/app    (minicad executable)
  gl/        Hand-written OpenGL loader (X-macro function table resolved through glfwGetProcAddress)
  render/    RAII shader/buffer wrappers, Renderer (mesh cache keyed by entity revision), screenshots
  ui/        Application (window, input routing, actions), ImGui panels, scripted demo recorder
tests/     GoogleTest suites for math, intersection, meshes, scene, commands, camera, tools, I/O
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

The shape lines are `box w d h`, `sphere r segments rings`, `cylinder r h segments`, `cone r h segments`, `torus R r segments sides` and `polyline closed count x y z ...`. Floats are written with `max_digits10` precision, so files round-trip exactly.

## Continuous integration

GitHub Actions builds and tests on Ubuntu, macOS and Windows. A separate job runs the core tests under ASan and UBSan.
