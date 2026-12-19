# Turbofan Lab

An interactive jet engine cutaway built in C++17 with raylib. The browser runs the same C++ model, compiled to WebAssembly. The program generates the entire engine at startup. It needs no CAD export, model file or texture pack.

[Download the Windows build](https://github.com/freddyka/jet-engine-raylib/releases/latest) · [Try the web version](https://ibuiltstuff.com/projekte/flow)

![3D engine cutaway with a probe at the combustor exit reading 1550 K and 24.32 bar](preview.png)

[Einstieg auf Deutsch · Vom ersten Tastendruck zur fertigen Animation](EINSTIEG.md)

## Try it

Press **Space** to start and drag to rotate. Choose **Total temperature** and click the combustor bar to pin its reading. At full speed, compare the compressor exit (25.33 bar, 776 K) with the combustor exit (24.32 bar, 1550 K). The burner adds heat while the gas loses a little total pressure.

| Control | Action |
| --- | --- |
| Space | Start or shut down |
| 1 / 2 / 3 / 4 | Airflow / total temperature / total pressure / forces |
| A in Forces | Cycle through test areas of 1, 5 and 10 cm² |
| Drag or arrow keys | Rotate |
| C / Home | Toggle the cutaway / reset the camera |
| F1 | Return to the full engine |
| F2 through F6 | Inspect the fan, compressor, combustor, turbine or nozzle |
| Tab / Backspace | Cycle through probes / unpin |
| Dust slider | Set inlet concentration and check the dust reaching the compressor |

Hover over a gas passage to read local values. Click to hold the point while you rotate the cutaway. A marker samples the middle of a component. A bar on the chart samples its outlet. Those readings can differ even at steady speed.

## Try the force experiment

Start the engine and choose **Forces**. In the full cutaway, select the compressor marker. At full speed, switching from **1 cm²** to **10 cm²** increases the estimated drag from **0.077 N** to **0.771 N**. The orange arrow shows the air pushing downstream. The blue arrow shows the force needed to hold the surface still. Both act on the same surface, so their sum is zero.

![Forces at the compressor with a 10 cm² test surface](docs/forces.png)

Try a different point. The arrows follow the engine axis as you rotate the model. Their lengths use a logarithmic scale and stop at the edge of the view. Compare the readings in newtons for the actual ratio.

## Build on Windows

Use CMake 3.24 or newer and Visual Studio with **Desktop development with C++**. Run these commands in PowerShell from the repository root. The first configure downloads the pinned raylib 5.5 archive. The app needs an OpenGL 3.3 driver and runs offline.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\TurbofanLab.exe
```

With MinGW-w64 and Ninja, use a separate build directory.

```powershell
cmake -S . -B build-gcc -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build-gcc
ctest --test-dir build-gcc --output-on-failure
.\build-gcc\TurbofanLab.exe
```

The optional graphics test runs the controls with scripted input in a hidden window. It saves PNGs in the current directory, so run it in a new folder. The following commands use the Visual Studio build.

```powershell
cmake --build build --config Release --target panel_test
New-Item -ItemType Directory build\captures
Push-Location build\captures
..\Release\panel_test.exe
Pop-Location
```

To reproduce the README image, run `.\build\Release\TurbofanLab.exe --snapshot build\preview.png` with an unused output filename.

## Run in a browser

Download the web ZIP from [Releases](https://github.com/freddyka/jet-engine-raylib/releases/latest), unpack it and serve that folder over HTTP. With Python installed, run `python -m http.server 8080 --bind 127.0.0.1` inside the folder. Open [localhost:8080](http://localhost:8080) in a browser with WebGL 2.

To build it yourself, configure CMake once as above to obtain raylib 5.5. Activate Emscripten (tested with 4.0.23) in your shell and run the following commands.

```sh
python web/build.py
python -m http.server 8080 --bind 127.0.0.1 --directory build-web/site
```

With a separate raylib checkout, pass its root directory as the first argument to `web/build.py`. The standalone page provides basic controls. The portfolio embeds the same files with its own accessible controls, labels and charts. [web.cpp](src/web.cpp) connects those controls to the shared C++ renderer, camera, probes and cycle.

## Building the shape in code

Start with `buildFan()` in [engine.cpp](src/engine.cpp). Each ring has a position along the shaft, an inner radius and an outer radius. `revolve()` in [geometry.cpp](src/geometry.cpp) connects pairs of rings with triangles. The orange edges show where the cut goes through the outer casing.

`bladeRow()` twists a blade from root to tip and repeats it around the shaft. Change `fanBlades` from 22 to 16 in `buildFan()`. Rebuild, press **F2**, close the cutaway with **C** and rotate to the front. The spacing changes. The pressure and temperature calculations are independent of blade count.

## What the probes measure

[cycle.cpp](src/cycle.cpp) calculates one steady operating point for a simplified civil turbofan. Inlet conditions are 288.15 K and 1.01325 bar. The fan pressure ratio is 1.45 and the overall pressure ratio is 25. For each kilogram of air passing through the core, nine pass around it. The turbine supplies the work for both the compressor and the fan.

The model assumes constant specific heat, a heat capacity ratio of 1.4 and 90% efficiency for compression and expansion. The burner loses 4% of total pressure. The ideal nozzle accelerates the gas while keeping its total temperature and pressure constant.

[flow.cpp](src/flow.cpp) colours the gas path between the six stations. The GLSL programs in [shaders.h](src/shaders.h) draw the contours and light the metal surfaces. [panel.cpp](src/panel.cpp) uses the same readings for the probes and bar chart. Startup, cooldown, rotor speeds and particle paths are illustrative. This is a teaching model with no CFD solver or wear prediction.

The equations follow NASA Glenn's notes on [compression](https://www.grc.nasa.gov/www/k-12/airplane/compth.html), [turbine work](https://www.grc.nasa.gov/www/k-12/airplane/powtrbth.html) and [nozzles](https://www.grc.nasa.gov/www/k-12/airplane/nozzleh.html).

## Reading the numbers

[measure.cpp](src/measure.cpp) estimates speed from annular area, total pressure, total temperature and [subsonic mass flow](https://www.grc.nasa.gov/www/k-12/airplane/mflchk508.html). One model unit represents 0.5 m. At full speed, 200 kg/s enters the inlet and 20 kg/s passes through the core. The [drag equation](https://www1.grc.nasa.gov/beginners-guide-to-aeronautics/drag-equation/) gives the force on a small test surface perpendicular to the flow. We assume a drag coefficient of one and multiply dynamic pressure in pascals by area in square metres. This estimate excludes engine thrust and blade loads.

The dust estimate assumes a constant inlet density of 1.225 kg/m³ and a uniform mixture. The display reports the mass carried through the duct. How much sand hits a blade and how fast it strikes also affect [erosion](https://ntrs.nasa.gov/citations/19830008015).

## Licence

The project uses the [MIT licence](LICENSE). Graphics and input use [raylib 5.5](https://github.com/raysan5/raylib/tree/5.5) and its bundled [GLFW](https://www.glfw.org/). Their own licences apply.
