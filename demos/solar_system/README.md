# Solar system demo

`minicad_solar` draws the Sun and the eight planets with real surface textures, built on MiniCad's GL loader, shader wrapper, math library and orbit camera.

- Planet positions come from JPL's Keplerian elements (Standish, valid 1800–2050), solved with Kepler's equation for the simulated date. It starts at today's date.
- Spin axes and rotation follow the IAU WGCCRE rotation models, so Uranus lies on its side and Venus turns backwards.
- Earth has a night-lights layer and a cloud layer that casts shadows. Saturn's rings shadow the planet, and the planet shadows the rings.
- Distances and sizes are scaled by their square root so that the whole system fits on screen.

## Build and run

The demo builds with the app. CMake downloads the textures to `build/demos/solar_system/textures` at configure time and checks each file against its SHA-256 hash.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/demos/solar_system/minicad_solar
```

```
minicad_solar --tour                    # planets move from a row onto their orbits, then a guided tour
minicad_solar --record tour.mp4         # record that tour with ffmpeg (about 75 s)
minicad_solar --focus Saturn --date 2030-01-01 --speed 0.1
```

`record-demo.sh [build-dir] [out.mp4]` records the full video, which runs about 147 s. It opens on the finished solar system, which is also the cover image. Then MiniCad (`minicad --record cad.mp4 --demo solar`) places the nine bodies with the Sphere tool, picks each one's texture from the Texture list, and drags the giant planets out along X to their square-root-scaled distances. `minicad_solar` takes over with the spheres still in that row: each planet travels along its orbit to where it is today, then the starfield, Earth's night lights and clouds, and Saturn's rings are added before the tour.

Controls: drag to orbit, scroll to zoom, `0`–`8` or click a label to focus. `Space` pauses, `,` and `.` change the speed, `R` reverses time, `T` starts the tour and `H` hides the panel.

Pass `-DMINICAD_BUILD_SOLAR_DEMO=OFF` to skip the demo, or `-DMINICAD_SOLAR_DOWNLOAD_TEXTURES=OFF` to skip the download. Without the textures, each body is drawn in a flat colour.

## Credits

The planet, ring and star textures are by [Solar System Scope](https://www.solarsystemscope.com/textures/), licensed [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
