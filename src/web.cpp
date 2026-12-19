#include "camera.h"
#include "probe.h"

#include <emscripten/bind.h>
#include <memory>

namespace {
using emscripten::val;

Engine engine;
View view;
Camera3D camera;
std::unique_ptr<Turbofan> model;
std::optional<Spot> probeSpot;
double probeArea = 1;

bool init(int width, int height) {
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(width, height, "Turbofan Lab");
    if (!IsWindowReady()) return false;
    model = std::make_unique<Turbofan>();
    return true;
}

void resize(int width, int height) {
    if (width > 0 && height > 0) SetWindowSize(width, height);
}

void configure(int mode, int part, bool cut, int dust, float yaw, float pitch) {
    view.mode = Mode(std::clamp(mode, 0, int(Mode::Forces)));
    view.part = std::clamp(part, 0, int(Nozzle));
    view.cut = cut || view.mode == Mode::Forces;
    view.dust = std::clamp(dust, 0, 100);
    view.yaw = view.cut ? std::clamp(yaw, -1.18f, 1.18f) : yaw;
    view.pitch = std::clamp(pitch, -0.265f, 0.265f);
}

void setProbe(float x, float y, float z, bool bypass, int part, double areaCm2) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || part < Inlet || part > Nozzle) return;
    probeSpot = {{x, y, z}, bypass, part};
    probeArea = areaCm2;
}

// die webseite steuert die bildrate. das triebwerk läuft wie in der windows-app.
val frame(double seconds, bool running, bool reduced) {
    engine.running = running;
    if (reduced) engine.spool = engine.heat = running ? 1 : 0;
    else engine.advance(std::clamp(seconds, 0., 0.1));

    camera = cameraFor(view, 0, GetScreenHeight());
    BeginDrawing();
    ClearBackground({237, 240, 237, 255});
    BeginMode3D(camera);
    model->draw(engine, view, camera);
    EndMode3D();
    if (view.mode == Mode::Forces && probeSpot) {
        auto reading = measure(engine, *probeSpot);
        drawForces(camera, *probeSpot, loadForce(reading.dynamicPressure, probeArea), 0, GetScreenHeight());
    }
    EndDrawing();

    val state = val::object();
    state.set("speed", engine.speed());
    state.set("heat", engine.heat);
    state.set("stage", std::string(engine.stage()));
    return state;
}

val profile() {
    val result = val::array();
    int index = 0;
    for (Reading r : engine.readings()) {
        val station = val::object();
        station.set("kelvin", r.kelvin);
        station.set("bar", r.bar);
        result.set(index++, station);
    }
    return result;
}

val coordinates(Spot spot) {
    val point = val::object();
    point.set("x", spot.position.x);
    point.set("y", spot.position.y);
    point.set("z", spot.position.z);
    point.set("part", spot.part);
    point.set("bypass", spot.bypass);
    return point;
}

val probe(int station) {
    return coordinates(marker(std::clamp(station, 0, int(Nozzle))));
}

// die position bleibt in modellkoordinaten gespeichert, auch wenn die kamera dreht
val pick(float u, float v) {
    Vector2 mouse{u * GetScreenWidth(), v * GetScreenHeight()};
    auto spot = probeRay(GetScreenToWorldRay(mouse, camera), view);
    return spot ? coordinates(*spot) : val::null();
}

val project(float x, float y, float z) {
    Vector2 pixel = GetWorldToScreen({x, y, z}, camera);
    val screen = val::object();
    screen.set("x", 100 * pixel.x / GetScreenWidth());
    screen.set("y", 100 * pixel.y / GetScreenHeight());
    return screen;
}

val reading(float x, float y, float z, bool bypass, int part) {
    Measurement m = measure(engine, {{x, y, z}, bypass, part});
    val result = val::object();
    result.set("temperature", m.kelvin);
    result.set("pressure", m.bar);
    result.set("velocity", m.velocity);
    result.set("massFlow", m.massFlow);
    result.set("dynamicPressure", m.dynamicPressure);
    result.set("force", m.force);
    return result;
}

val dust(double concentration, double minutes) {
    auto test = dustExposure(concentration, engine.speed(), minutes);
    val result = val::object();
    result.set("airKgPerSecond", test.airKgPerSecond);
    result.set("volumeM3", test.volumeM3);
    result.set("inletGrams", test.inletGrams);
    result.set("coreGrams", test.coreGrams);
    return result;
}
}

EMSCRIPTEN_BINDINGS(turbofan) {
    emscripten::function("initLab", &init);
    emscripten::function("resizeLab", &resize);
    emscripten::function("configure", &configure);
    emscripten::function("setProbe", &setProbe);
    emscripten::function("loadForce", &loadForce);
    emscripten::function("frame", &frame);
    emscripten::function("profile", &profile);
    emscripten::function("probe", &probe);
    emscripten::function("pick", &pick);
    emscripten::function("project", &project);
    emscripten::function("reading", &reading);
    emscripten::function("dust", &dust);
}
