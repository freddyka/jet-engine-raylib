# Turbofan Lab

An interactive jet engine cutaway built in C++17 with raylib. The program generates the entire engine at startup. It needs no CAD export, model file or texture pack.

[Download the Windows build](https://github.com/freddyka/jet-engine-raylib/releases/latest) · [Try the web version](https://ibuiltstuff.com/projekte/flow)

![3D engine cutaway with a probe at the combustor exit reading 1550 K and 24.32 bar](preview.png)

## Try it

Press **Space** to start and drag to rotate. Choose **Total temperature** and click the combustor bar to pin its reading. At full speed, compare the compressor exit (25.33 bar, 776 K) with the combustor exit (24.32 bar, 1550 K). The burner adds heat while the gas loses a little total pressure.

| Control | Action |
| --- | --- |
| Space | Start or shut down |
| 1 / 2 / 3 | Airflow / total temperature / total pressure |
| Drag or arrow keys | Rotate |
| C / Home | Toggle the cutaway / reset the camera |
| F1 | Return to the full engine |
| F2 through F6 | Inspect the fan, compressor, combustor, turbine or nozzle |
| Tab / Backspace | Cycle through probes / unpin |
| Dust slider | Add particles to the airflow view |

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

## Building the shape in code

Open [engine.cpp](src/engine.cpp) and look for `assemble`. Each part starts with a few rings. The three numbers in a ring give its position along the shaft and its inner and outer radii. `revolve` connects the rings with triangles. The orange edges show where the cut goes through the outer casing.

`bladeRow` twists a blade from root to tip and repeats it around the shaft. To try a small change, find the first fan row and change the blade count from 22 to 16. Rebuild and press **F2** to inspect the fan.

## What the probes measure

[cycle.cpp](src/cycle.cpp) calculates one steady operating point for a simplified civil turbofan. Inlet conditions are 288.15 K and 1.01325 bar. The fan pressure ratio is 1.45 and the overall pressure ratio is 25. For each kilogram of air passing through the core, nine pass around it. The turbine supplies the work for both the compressor and the fan.

The model assumes constant specific heat, a heat capacity ratio of 1.4 and 90% efficiency for compression and expansion. The burner loses 4% of total pressure. The ideal nozzle accelerates the gas while keeping its total temperature and pressure constant.

[flow.cpp](src/flow.cpp) colours the gas path between the six stations. Its embedded GLSL shader draws the contours. [panel.cpp](src/panel.cpp) uses the same readings for the probes and bar chart. Startup, cooldown, rotor speeds and particle paths are illustrative. This is a teaching model with no CFD solver or wear prediction.

The equations follow NASA Glenn's notes on [compression](https://www.grc.nasa.gov/www/k-12/airplane/compth.html), [turbine work](https://www.grc.nasa.gov/www/k-12/airplane/powtrbth.html) and [nozzles](https://www.grc.nasa.gov/www/k-12/airplane/nozzleh.html).

## Licence

The project uses the [MIT licence](LICENSE). Graphics and input use [raylib 5.5](https://github.com/raysan5/raylib/tree/5.5) and its bundled [GLFW](https://www.glfw.org/). Their own licences apply.
