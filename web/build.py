"""Build the same turbofan for a browser using an activated Emscripten SDK."""

from pathlib import Path
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
raylib = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build/_deps/raylib-src"
build = root / "build-web"
output = build / "site"
output.mkdir(parents=True, exist_ok=True)


def run(tool, *args):
    command = shutil.which(tool)
    if not command:
        sys.exit(f"Activate Emscripten first. Missing {tool}")
    subprocess.run([command, *args], cwd=build, check=True)


# raylib braucht für die shader webgl 2
flags = ["-Os", "-DNDEBUG", "-DPLATFORM_WEB", "-DGRAPHICS_API_OPENGL_ES3",
         f"-ffile-prefix-map={raylib}=raylib", f"-ffile-prefix-map={root}=."]
modules = ["rcore", "rshapes", "rtextures", "rtext", "utils", "rmodels", "raudio"]
run("emcc", *flags, "-std=gnu99", "-D_GNU_SOURCE", "-fno-strict-aliasing", "-c",
    *(raylib / "src" / (name + ".c") for name in modules))
run("emar", "rcs", "libraylib.a", *(name + ".o" for name in modules))

sources = ["web", "engine", "geometry", "flow", "measure", "cycle"]
run("em++", *flags, "-std=c++17", "-I", raylib / "src",
    *(root / "src" / (name + ".cpp") for name in sources),
    "libraylib.a", "-lembind", "--no-entry", "-sUSE_GLFW=3", "-sMIN_WEBGL_VERSION=2",
    "-sMAX_WEBGL_VERSION=2", "-sALLOW_MEMORY_GROWTH=1", "-sMODULARIZE=1",
    "-sEXPORT_NAME=createTurbofan", "-sENVIRONMENT=web", "-sDYNAMIC_EXECUTION=0",
    "-o", output / "turbofan.js")

for name in ["index.html", "lab.js", "lab.css"]:
    shutil.copyfile(root / "web" / name, output / name)
licenses = [root / "LICENSE", raylib / "LICENSE", raylib / "src/external/glfw/LICENSE.md"]
(output / "LICENSE.txt").write_text("\n\n".join(f.read_text(encoding="utf-8") for f in licenses), encoding="utf-8")
