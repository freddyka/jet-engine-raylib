#include "flow.h"
#include "shaders.h"

#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr int halfCircle = 36;
constexpr unsigned int heatColors[] = {0x172b90ff, 0x0074d0ff, 0x00c5e1ff, 0x89ebd0ff,
                                        0xfff27dff, 0xff9c31ff, 0xea411aff, 0xaf041aff};
constexpr unsigned int pressureColors[] = {0x342065ff, 0x354cb4ff, 0x086dc1ff, 0x0a95baff,
                                            0x0eb99fff, 0x70cf74ff, 0xc9dd46ff, 0xffe556ff};

// die ringe legen für beide luftwege den platz zwischen den wänden fest
const std::vector<Ring> core = {
    {-4.18f, 0.08f, 0.91f}, {-3.61f, 0.08f, 0.89f}, {-3.47f, 0.10f, 0.89f}, {-3.22f, 0.31f, 0.89f},
    {-2.81f, 0.42f, 0.89f}, {-1.68f, 0.44f, 0.89f}, {-1.42f, 0.47f, 0.86f}, {-1.26f, 0.55f, 0.86f},
    {0.69f, 0.55f, 0.714f}, {0.88f, 0.57f, 0.65f}, {1.04f, 0.55f, 0.70f}, {1.58f, 0.51f, 0.65f},
    {1.74f, 0.51f, 0.715f}, {2.4f, 0.51f, 0.835f}, {3.1f, 0.51f, 0.962f}, {3.63f, 0.37f, 0.84f},
    {3.793f, 0.27f, 0.805f}, {4.12f, 0.025f, 0.78f}, {4.47f, 0.025f, 0.77f}
};
const std::vector<Ring> bypass = {
    {-4.18f, 0.91f, 1.65f}, {-3.61f, 0.89f, 1.57f}, {-1.79f, 0.89f, 1.57f},
    {-1.66f, 0.97f, 1.57f}, {-1.43f, 1.047f, 1.55f}, {-0.65f, 1.0f, 1.45f},
    {0.44f, 0.896f, 1.33f}, {0.67f, 0.891f, 1.31f}
};

Shader field{};

// beim einzelnen bauteil schneiden wir den kanal an beiden messstellen ab
std::vector<Ring> clippedPath(int part, bool outer) {
    const auto& path = outer ? bypass : core;
    if (part == Inlet) return path;
    float start = stationX[part - 1];
    float end = stationX[part];
    std::vector<Ring> section;
    section.reserve(path.size());
    section.push_back(ductAt(start, outer));
    for (Ring ring : path) {
        if (ring.x > start && ring.x < end) section.push_back(ring);
    }
    section.push_back(ductAt(end, outer));
    return section;
}

int partAt(float x, int part) {
    if (part != Inlet) return part;
    if (x < -3.22f) return Inlet;
    for (int i = Fan; i < Nozzle; ++i) {
        if (x < stationX[i]) return i;
    }
    return Nozzle;
}

Spot probe(int station, float x, bool cut) {
    Ring ring = ductAt(x, false);
    float radius = cut ? (ring.inner + ring.outer) / 2 : ring.outer;
    if (station % 2 == 1) radius = -radius;
    return {{x, radius, cut ? cutDepth : 0.f}, false, station};
}

Vector3 surface(Ring ring, float lane, float angle) {
    float radius = Lerp(ring.inner, ring.outer, lane);
    return {ring.x, radius * std::cos(angle), radius * std::sin(angle)};
}

void point(Ring ring, float lane, float angle, bool cut) {
    Vector3 p = surface(ring, lane, angle);
    // der shader braucht die höhe und den winkel im kanal
    rlTexCoord2f(lane, angle);
    rlVertex3f(p.x, p.y, cut ? p.z + cutDepth : p.z);
}

// kurze abschnitte halten die spuren im enger werdenden kanal glatt
void drawSlice(Ring start, Ring end) {
    Ring previous = start;
    int steps = int(std::ceil((end.x - start.x) * 24));
    for (int i = 1; i <= steps; ++i) {
        float t = float(i) / steps;
        Ring next{Lerp(start.x, end.x, t), Lerp(start.inner, end.inner, t),
                  Lerp(start.outer, end.outer, t)};
        for (float angle : {0.f, PI}) {
            float first = angle == 0 ? 1.f : 0.f;
            point(previous, first, angle, true);
            point(previous, 1 - first, angle, true);
            point(next, 1 - first, angle, true);
            point(next, first, angle, true);
        }
        previous = next;
    }
}

void drawDuct(bool outer, const View& view) {
    const auto path = clippedPath(view.part, outer);
    int last = int(path.size()) - 1;
    bool cut = view.cut;
    int flag = outer;
    SetShaderValue(field, GetShaderLocation(field, "bypass"), &flag, SHADER_UNIFORM_INT);

    // rückseiten würden die transparenten flächen am einlass doppelt färben
    rlEnableBackfaceCulling();
    rlBegin(RL_QUADS);
    if (cut) {
        for (int i = 0; i < last; ++i) {
            drawSlice(path[i], path[i + 1]);
        }
    }

    int sides = cut ? halfCircle : 2 * halfCircle;
    // erst die stirnflächen, dann die beiden kanalwände
    for (int i : {0, last}) {
        float first = i == 0 ? 0.f : 1.f;
        for (int j = 0; j < sides; ++j) {
            float start = PI + j * PI / halfCircle;
            float end = PI + (j + 1) * PI / halfCircle;
            point(path[i], first, start, cut);
            point(path[i], first, end, cut);
            point(path[i], 1 - first, end, cut);
            point(path[i], 1 - first, start, cut);
        }
    }
    for (int j = 0; j < sides; ++j) {
        float a = PI + j * PI / halfCircle;
        float b = PI + (j + 1) * PI / halfCircle;
        for (float lane : {0.f, 1.f}) {
            float start = lane == 0 ? b : a;
            float end = lane == 0 ? a : b;
            for (int i = 0; i < last; ++i) {
                point(path[i], lane, start, cut);
                point(path[i], lane, end, cut);
                point(path[i + 1], lane, end, cut);
                point(path[i + 1], lane, start, cut);
            }
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
}

// die bahnen sind an die form des gehäuses angepasst
Vector3 trailPoint(float x, float lane, float angle, bool throughCore) {
    Ring ring = ductAt(x, !throughCore);
    float radius = Lerp(ring.inner, ring.outer, 0.12f + 0.76f * lane);
    radius *= 1 + 0.37f * Clamp((-x - 3.52f) / 1.9f, 0, 1);
    radius += 0.08f * Clamp((x - 3.85f) / 2, 0, 1);
    return {x, radius * std::sin(angle), radius * std::cos(angle)};
}

void drawTrails(const Engine& engine, const View& view) {
    if (engine.speed() < 0.001) return;
    constexpr int airParticles = 120;
    bool single = view.part != Inlet;
    float left = single ? stationX[view.part - 1] : -5.65f;
    float right = single ? stationX[view.part] : 5.75f;
    int count = airParticles + view.dust * 128 / 100;
    for (int i = 0; i < count; ++i) {
        bool dust = i >= airParticles;
        bool throughCore = view.part > Fan || i % 10 == 0;

        // feste versätze verhindern, dass die punkte von bild zu bild springen
        float lane = std::fmod(i * 0.618034f, 1.f);
        float turn = std::fmod(i * 0.414214f, 1.f);
        float angle = 2 * PI * turn;
        if (view.cut) {
            int side = (i / 10) % 2 ? 1 : -1;
            angle = side * (PI / 2 - 0.05f - 0.28f * turn);
        }
        double speed = throughCore ? 0.248 : 0.294;
        double progress = std::fmod(engine.streamTime * speed + i * 0.75487766, 1.);
        float x = Lerp(left, right, float(progress));

        Color color{36, 185, 255, 255};
        float length = throughCore ? 0.17f : 0.31f;
        if (single) length = 0.09f;
        if (throughCore && x > 0.87f && engine.heat > 0.1) color = {255, 118, 35, 255};
        if (dust) {
            color = {153, 96, 22, 255};
            length = 0.049f;
        }
        Vector3 start = trailPoint(x, lane, angle, throughCore);
        Vector3 end = trailPoint(std::min(right, x + length), lane, angle, throughCore);
        DrawLine3D(start, end, Fade(color, float(engine.speed() * 3)));
    }
}
}

// der wert liegt zwischen zwei farben der skala
Color fieldColor(Mode mode, double value) {
    bool heat = mode == Mode::Temperature;
    const auto* palette = heat ? heatColors : pressureColors;
    double level = heat ? (value - 200) / 200 : value / 4;
    level = std::clamp(level, 0.0, 7.0);
    int index = std::min(int(level), 6);
    Color lower = GetColor(palette[index]);
    Color upper = GetColor(palette[index + 1]);
    return ColorLerp(lower, upper, float(level - index));
}

// auch die messung und die partikel nutzen die gezeichneten kanalgrenzen
Ring ductAt(float x, bool outer) {
    const auto& path = outer ? bypass : core;
    if (x <= path.front().x) return path.front();
    for (size_t i = 1; i < path.size(); ++i) {
        Ring a = path[i - 1];
        Ring b = path[i];
        if (x > b.x) continue;
        float t = (x - a.x) / (b.x - a.x);
        return {x, Lerp(a.inner, b.inner, t), Lerp(a.outer, b.outer, t)};
    }
    return path.back();
}

Spot marker(int station, bool cut) {
    constexpr float centers[] = {-3.54f, -2.62f, -0.43f, 1.28f, 2.38f, 3.54f};
    return probe(station, centers[station], cut);
}

Spot exitProbe(int station, bool cut) {
    return probe(station, stationX[station], cut);
}

std::optional<Spot> locate(float x, float y, int part) {
    if (part < Inlet || part > Nozzle) return std::nullopt;
    if (part != Inlet && (x < stationX[part - 1] || x > stationX[part])) return std::nullopt;
    float radius = std::abs(y);
    for (bool outer : {false, true}) {
        if (outer && part > Fan) continue;
        Ring ring = ductAt(x, outer);
        if (ring.x == x && radius >= ring.inner && radius <= ring.outer) {
            return Spot{{x, y, cutDepth}, outer, partAt(x, part)};
        }
    }
    return std::nullopt;
}

// im geschlossenen kern zählt der erste treffer auf einer der gezeichneten flächen
std::optional<Spot> locateCore(Ray ray, int part) {
    if (part < Inlet || part > Nozzle) return std::nullopt;
    const auto path = clippedPath(part, false);
    RayCollision nearest{};
    for (int j = 0; j < 2 * halfCircle; ++j) {
        float a = PI + j * PI / halfCircle;
        float b = PI + (j + 1) * PI / halfCircle;
        auto check = [&](Ring start, float first, Ring end, float last) {
            auto hit = GetRayCollisionQuad(ray, surface(start, first, a), surface(start, first, b),
                                          surface(end, last, b), surface(end, last, a));
            if (hit.hit && (!nearest.hit || hit.distance < nearest.distance)) nearest = hit;
        };
        check(path.front(), 0, path.front(), 1);
        check(path.back(), 0, path.back(), 1);
        for (size_t i = 1; i < path.size(); ++i) {
            check(path[i - 1], 0, path[i], 0);
            check(path[i - 1], 1, path[i], 1);
        }
    }
    if (!nearest.hit) return std::nullopt;
    return Spot{nearest.point, false, partAt(nearest.point.x, part)};
}

// der helle rand trennt die pfeile von den dunklen schaufeln
static void drawArrow(Vector2 start, Vector2 axis, float length, float size, Color color) {
    Vector2 normal{-axis.y, axis.x};
    Vector2 tip = start + axis * length;
    Vector2 base = tip - axis * (14 * size);
    for (float pad : {2.f * size, 0.f}) {
        Color paint = pad > 0 ? WHITE : color;
        Vector2 side = normal * (9 * size + 2 * pad);
        DrawLineEx(start, base + axis * size, 7 * size + 2 * pad, paint);
        DrawTriangle(tip + axis * (2 * pad), base - axis * pad - side, base - axis * pad + side, paint);
    }
}

void drawForces(const Camera3D& camera, Spot spot, double force, int top, int bottom) {
    if (force < 0.0005) return;
    Vector2 point = GetWorldToScreen(spot.position, camera);
    // die luft strömt im modell entlang der x-achse
    Vector2 end = GetWorldToScreen(spot.position + Vector3{1, 0, 0}, camera);
    Vector2 axis = Vector2Normalize(end - point);
    float width = GetScreenWidth();
    float size = std::clamp(width / 950.f, 0.72f, 1.5f);
    // beide spitzen bleiben im bild, auch bei schräger ansicht
    float spaceX = std::min(point.x, width - point.x);
    float spaceY = std::min(point.y - top, bottom - point.y);
    float room = std::min(width * 0.21f, spaceX - 5 * size);
    if (std::abs(axis.y) > 0.01f)
        room = std::min(room, (spaceY - 12 * size) / std::abs(axis.y));
    if (room <= 0) return;
    // kleine kräfte vergrößern und große bei wenig platz stauchen
    float scale = std::log1p(float(force) * 10);
    float minimum = std::min(23 * size, room * 0.6f);
    float length = minimum + (room - minimum) * scale / (scale + 4);
    size = std::min(size, length / 23);
    drawArrow(point, axis, length, size, dragColor);
    drawArrow(point, axis * -1.f, length, size, holdingColor);
}

void drawFlow(const Engine& engine, const View& view) {
    if (view.mode == Mode::Airflow || view.mode == Mode::Forces) {
        drawTrails(engine, view);
        return;
    }
    if (!field.id) field = LoadShaderFromMemory(shaders::gasVertex, shaders::gasFragment);

    int heat = view.mode == Mode::Temperature;
    int cut = view.cut;
    float phase = float(engine.streamTime);
    Profile air = engine.readings();
    float values[StationCount];
    for (int i = 0; i < StationCount; ++i) {
        values[i] = float(heat ? air[i].kelvin : air[i].bar);
    }

    Vector3 palette[8];
    for (int i = 0; i < 8; ++i) {
        Color color = GetColor(heat ? heatColors[i] : pressureColors[i]);
        palette[i] = {color.r / 255.f, color.g / 255.f, color.b / 255.f};
    }

    BeginShaderMode(field);
    SetShaderValue(field, GetShaderLocation(field, "phase"), &phase, SHADER_UNIFORM_FLOAT);
    SetShaderValue(field, GetShaderLocation(field, "heat"), &heat, SHADER_UNIFORM_INT);
    SetShaderValue(field, GetShaderLocation(field, "cut"), &cut, SHADER_UNIFORM_INT);
    SetShaderValueV(field, GetShaderLocation(field, "station"), values, SHADER_UNIFORM_FLOAT, StationCount);
    SetShaderValueV(field, GetShaderLocation(field, "palette"), palette, SHADER_UNIFORM_VEC3, 8);
    drawDuct(false, view);
    if (cut && view.part <= Fan) drawDuct(true, view);
    EndShaderMode();
}

void unloadFlow() {
    if (field.id) UnloadShader(field);
    field = {};
}
