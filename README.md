# MiniCad

A small 3D CAD app in C++20. Draw boxes, spheres, cylinders, cones, tori and polylines on a snapping grid, move them with a gizmo, edit their parameters, wrap them in image textures, undo/redo everything. Reads and writes AutoCAD DXF, exports OBJ and STL.

<p>
  <a href="../../releases/latest/download/MiniCad-macos.zip"><img src="docs/images/download-mac.svg" alt="Download for Mac" height="56"></a>
  <a href="../../releases/latest/download/MiniCad-linux-x64.tar.gz"><img src="docs/images/download-linux.svg" alt="Download for Linux" height="56"></a>
  <a href="../../releases/latest/download/MiniCad-windows-x64.zip"><img src="docs/images/download-windows.svg" alt="Download for Windows" height="56"></a>
</p>

Each download contains `minicad` and the `minicad_solar` demo. The Mac build is unsigned: the first time, right-click each app and choose Open, or run `xattr -dr com.apple.quarantine MiniCad`.

![Demo](docs/images/demo.gif)

| | |
| --- | --- |
| ![Drawing a box](docs/images/draw-box.png) | ![Move gizmo](docs/images/move-gizmo.png) |
| ![Polyline](docs/images/polyline.png) | ![DXF import](docs/images/dxf-import.png) |

## Build

CMake 3.25+ and a C++20 compiler. Dependencies (GLFW, Dear ImGui, GoogleTest) are fetched by CMake.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build
./build/src/app/minicad
```

On Linux you need `xorg-dev` and `libgl1-mesa-dev`.

```
minicad [file.minicad | file.dxf]
minicad --convert in.dxf out.stl      # .minicad, .dxf, .obj, .stl
minicad --textures DIR                # folder the Texture list reads .jpg and .png files from
```

The Texture list defaults to a `textures` folder beside the executable, then to the planet textures the solar demo downloads. Textures are projected spherically around each object's origin and saved with the scene by file name.

## Controls

- Left click: use the current tool
- Right drag: orbit, Shift + right drag: pan, scroll: zoom
- Q L B S C O T: select, polyline, box, sphere, cylinder, cone, torus
- Ctrl+Z / Ctrl+Shift+Z: undo / redo
- F: frame selection, 7 / 1 / 3 / 0: top / front / right / iso

## DXF

Import handles LINE, LWPOLYLINE, POLYLINE (2D, 3D, polyface, polygon mesh), 3DFACE, CIRCLE, ARC and ELLIPSE, with layers and colours. Other entities (text, blocks, splines, hatches) are skipped and reported. Export writes DXF R12.

DWG isn't supported directly; convert it with the free [ODA File Converter](https://www.opendesign.com/guestfiles/oda_file_converter).

## Solar system demo

![Solar system demo](docs/images/solar-system.gif)

`minicad_solar` builds with the app. It starts from nine spheres that MiniCad places, textures and spaces out, then moves each one along its real orbit to where it is today, computed from JPL orbital elements. Saturn's rings and Earth's night lights and clouds are rendered too.

```bash
./build/demos/solar_system/minicad_solar            # interactive
./build/demos/solar_system/minicad_solar --tour     # guided tour
```

Details, controls and texture credits are in [demos/solar_system](demos/solar_system/README.md).

## Layout

- `src/core`: geometry, scene, commands, tools and file I/O, no GPU code
- `src/app`: GLFW + OpenGL 3.3 + ImGui front end
- `demos/solar_system`: the solar system demo
- `tests`: GoogleTest
- `tools/dxf`: scripts that check DXF output against [ezdxf](https://github.com/mozman/ezdxf)
