#include "flow.h"
#include "geometry.h"
#include "shaders.h"

#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
constexpr float stationX[] = {-3.61f, -1.68f, 0.70f, 1.69f, 3.10f, 4.12f};
constexpr unsigned int heatColors[] = {0x172b90ff, 0x0074d0ff, 0x00c5e1ff, 0x89ebd0ff,
                                        0xfff27dff, 0xff9c31ff, 0xea411aff, 0xaf041aff};
constexpr unsigned int pressureColors[] = {0x342065ff, 0x354cb4ff, 0x086dc1ff, 0x0a95baff,
                                            0x0eb99fff, 0x70cf74ff, 0xc9dd46ff, 0xffe556ff};

// die ringe legen für beide luftwege den platz zwischen den wänden fest
constexpr Ring core[] = {
    {-4.18f, 0.08f, 0.91f}, {-3.61f, 0.08f, 0.89f}, {-3.47f, 0.10f, 0.89f}, {-3.22f, 0.31f, 0.89f},
    {-2.81f, 0.42f, 0.89f}, {-1.68f, 0.44f, 0.89f}, {-1.42f, 0.47f, 0.86f}, {-1.26f, 0.55f, 0.86f},
    {0.69f, 0.55f, 0.714f}, {0.88f, 0.57f, 0.65f}, {1.04f, 0.55f, 0.70f}, {1.58f, 0.51f, 0.65f},
    {1.74f, 0.51f, 0.715f}, {2.4f, 0.51f, 0.835f}, {3.1f, 0.51f, 0.962f}, {3.63f, 0.37f, 0.84f},
    {3.793f, 0.27f, 0.805f}, {4.12f, 0.025f, 0.78f}, {4.47f, 0.025f, 0.77f}
};
constexpr Ring bypass[] = {
    {-4.18f, 0.91f, 1.65f}, {-3.61f, 0.89f, 1.57f}, {-1.79f, 0.89f, 1.57f},
    {-1.66f, 0.97f, 1.57f}, {-1.43f, 1.047f, 1.55f}, {-0.65f, 1.0f, 1.45f},
    {0.44f, 0.896f, 1.33f}, {0.67f, 0.891f, 1.31f}
};

Shader field{};

void point(Ring ring, float lane, float angle) {
    float radius = Lerp(ring.inner, ring.outer, lane);
    // der shader braucht die höhe und den winkel im kanal
    rlTexCoord2f(lane, angle);
    rlVertex3f(ring.x, radius * std::cos(angle), radius * std::sin(angle) + 0.014f);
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
            point(previous, first, angle);
            point(previous, 1 - first, angle);
            point(next, 1 - first, angle);
            point(next, first, angle);
        }
        previous = next;
    }
}

void drawDuct(bool outer, bool cut) {
    const Ring* path = outer ? bypass : core;
    int last = int(outer ? std::size(bypass) : std::size(core)) - 1;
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

    constexpr int halfCircle = 36;
    int sides = cut ? halfCircle : 2 * halfCircle;
    // erst die stirnflächen, dann die beiden kanalwände
    for (int i : {0, last}) {
        float first = i == 0 ? 0.f : 1.f;
        for (int j = 0; j < sides; ++j) {
            float start = PI + j * PI / halfCircle;
            float end = PI + (j + 1) * PI / halfCircle;
            point(path[i], first, start);
            point(path[i], first, end);
            point(path[i], 1 - first, end);
            point(path[i], 1 - first, start);
        }
    }
    for (int j = 0; j < sides; ++j) {
        float a = PI + j * PI / halfCircle;
        float b = PI + (j + 1) * PI / halfCircle;
        for (float lane : {0.f, 1.f}) {
            float start = lane == 0 ? b : a;
            float end = lane == 0 ? a : b;
            for (int i = 0; i < last; ++i) {
                point(path[i], lane, start);
                point(path[i], lane, end);
                point(path[i + 1], lane, end);
                point(path[i + 1], lane, start);
            }
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
}

// die bahnen sind an die form des gehäuses angepasst
Vector3 trailPoint(float x, float lane, float angle, bool throughCore) {
    float radius;
    if (throughCore) {
        float compression = Clamp((x + 1.6f) / 2.27f, 0, 1);
        radius = Lerp(0.48f + 0.385f * lane, 0.568f + 0.117f * lane, compression);
        radius += (0.19f * lane - 0.075f) * Clamp((x - 1.6f) / 1.52f, 0, 1);
    } else {
        radius = 1.047f + 0.478f * lane;
        radius += 0.047f * Clamp((x + 1.76f) / 0.55f, 0, 1);
        radius -= 0.198f * Clamp((x + 1.22f) / 1.8f, 0, 1);
        radius += 0.237f * Clamp((x - 0.82f) / 2.3f, 0, 1);
    }
    radius *= 1 + 0.37f * Clamp((-x - 3.52f) / 1.9f, 0, 1);
    radius += 0.08f * Clamp((x - 3.85f) / 2, 0, 1);
    return {x, radius * std::sin(angle), radius * std::cos(angle)};
}

void drawTrails(const Engine& engine, const View& view) {
    if (engine.speed() < 0.001) return;
    constexpr int airParticles = 120;
    int count = airParticles + view.dust * 128 / 100;
    for (int i = 0; i < count; ++i) {
        bool dust = i >= airParticles;
        bool throughCore = i % 10 == 0;  // jede zehnte spur geht durch den kern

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
        float x = -5.65f + 11.4f * float(progress);

        Color color{36, 185, 255, 255};
        float length = throughCore ? 0.17f : 0.31f;
        if (throughCore && x > 0.87f && engine.heat > 0.1) color = {255, 118, 35, 255};
        if (dust) {
            color = {153, 96, 22, 255};
            length = 0.049f;
        }
        Vector3 start = trailPoint(x, lane, angle, throughCore);
        Vector3 end = trailPoint(x + length, lane, angle, throughCore);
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

Vector3 probePosition(int station, bool cut) {
    float x = stationX[station];
    int i = 1;
    while (core[i].x < x) ++i;

    // im schnitt sitzt der messpunkt in der mitte des luftkanals
    Ring left = core[i - 1];
    Ring right = core[i];
    float fraction = (x - left.x) / (right.x - left.x);
    float radius = Lerp(left.outer, right.outer, fraction);
    if (cut) {
        float inner = Lerp(left.inner, right.inner, fraction);
        radius = (radius + inner) * 0.5f;
    }
    if (station % 2 == 1) radius = -radius;
    return {x, radius, 0.03f};
}

void drawFlow(const Engine& engine, const View& view) {
    if (view.mode == Mode::Airflow) {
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
    drawDuct(false, cut);
    if (cut) drawDuct(true, cut);
    EndShaderMode();
}

void unloadFlow() {
    if (field.id) UnloadShader(field);
    field = {};
}
