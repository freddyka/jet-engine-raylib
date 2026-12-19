#include "flow.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
constexpr float stationX[] = {-3.61f, -1.68f, .70f, 1.69f, 3.10f, 4.12f};
constexpr unsigned int heatColors[] = {0x172b90ff,0x0074d0ff,0x00c5e1ff,0x89ebd0ff,
                                        0xfff27dff,0xff9c31ff,0xea411aff,0xaf041aff};
constexpr unsigned int pressureColors[] = {0x342065ff,0x354cb4ff,0x086dc1ff,0x0a95baff,
                                            0x0eb99fff,0x70cf74ff,0xc9dd46ff,0xffe556ff};

// jeder ring beschreibt die beiden wände des luftkanals.
struct Ring { float x, inner, outer; };
constexpr Ring core[] = {
    {-4.18f,.08f,.91f}, {-3.61f,.08f,.89f}, {-3.47f,.10f,.89f}, {-3.22f,.31f,.89f},
    {-2.81f,.42f,.89f}, {-1.68f,.44f,.89f}, {-1.42f,.47f,.86f}, {-1.26f,.55f,.86f},
    {.69f,.55f,.714f}, {.88f,.57f,.65f}, {1.04f,.55f,.70f}, {1.58f,.51f,.65f},
    {1.74f,.51f,.715f}, {2.4f,.51f,.835f}, {3.1f,.51f,.962f}, {3.63f,.37f,.84f},
    {3.793f,.27f,.805f}, {4.12f,.025f,.78f}, {4.47f,.025f,.77f}
};
constexpr Ring bypass[] = {
    {-4.18f,.91f,1.65f}, {-3.61f,.89f,1.57f}, {-1.79f,.89f,1.57f},
    {-1.66f,.97f,1.57f}, {-1.43f,1.047f,1.55f}, {-.65f,1.0f,1.45f},
    {.44f,.896f,1.33f}, {.67f,.891f,1.31f}
};

Shader field{};
const char* vertexShader = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 mvp;
out vec3 flow;
void main() {
    flow = vec3(vertexPosition.x, vertexTexCoord);
    gl_Position = mvp * vec4(vertexPosition, 1);
})";

const char* fragmentShader = R"(
#version 330
in vec3 flow;
out vec4 color;
uniform vec3 palette[8];
uniform float station[6];
uniform bool bypass, heat, cut;
uniform float phase;
const float pi = 3.141593;

// zwischen den messstellen ist der verlauf nur angedeutet.
float sampleGas(float x, float u) {
    if (bypass || x < -1.7)
        return mix(station[0], station[1], smoothstep(-3.03, -2.22, x-u*.13));
    if (x < .70) {
        float t = clamp((x+1.48)/2.18, 0., 1.);
        t += (u*.28 + .034*sin(7.*2.*pi*t))*t*(1.-t);
        if (heat) return mix(station[1], station[2], t);
        return station[1] * pow(station[2]/station[1], t);
    }
    if (x < 1.69) {
        float t = (x-.70)/.99;
        if (heat) t = smoothstep(0., 1., t + t*(1.-t)*(.56-3.6*u*u));
        return mix(station[2], station[3], t);
    }
    float t = clamp((x-1.69)/1.41, 0., 1.);
    t += (.16 - u*.2 + .032*sin(5.*2.*pi*t))*t*(1.-t);
    if (heat) return mix(station[3], station[4], t);
    return station[3] * pow(station[4]/station[3], t);
}

void main() {
    float value = sampleGas(flow.x, flow.y-.5);
    float level = clamp(heat ? (value-200.)/200. : value/4., 0., 6.99999);
    int i = int(level);
    vec3 rgb = mix(palette[i], palette[i+1], fract(level));

    // eine isolinie pro 100 kelvin oder 2 bar.
    float width = max(.0001, fwidth(level));
    float distance = abs(fract(level*2.+.5)-.5);
    float line = 1.-smoothstep(.22, 1.25, distance/(2.*width));
    float major = 1.-smoothstep(.1, .45, abs(fract(level+.5)-.5));
    rgb = mix(rgb, vec3(.035,.075,.14), line*(.20+.29*major));

    float lane = flow.y*6.;
    float dash = fract(flow.x*1.72-phase*1.3+floor(lane)*.46);
    float w = clamp(.79*fwidth(lane), .04, .35);
    bool plane = abs(sin(flow.z)) < .001;
    if (cut && plane) {
        float trace = 1.-smoothstep(0., w, abs(fract(lane)-.5));
        rgb = mix(rgb, vec3(1), trace*(.15+.61*pow(dash,3.)));
    } else if (!cut) {
        float roll = 1.-smoothstep(.02,.08,abs(fract(flow.z*12./pi)-.5));
        rgb = mix(rgb, vec3(.99), roll*(.15+.35*pow(dash,4.)));
        rgb *= .86+.14*cos(flow.z-1.08);
    }
    color = vec4(rgb, cut ? (plane ? .76 : .38) : 1.);
})";

// die texturkoordinaten geben höhe und winkel im kanal an.
void point(Ring ring, float lane, float angle) {
    float radius = Lerp(ring.inner, ring.outer, lane);
    rlTexCoord2f(lane, angle);
    rlVertex3f(ring.x, radius*std::cos(angle), radius*std::sin(angle) + .014f);
}

void drawDuct(bool outer, bool cut) {
    const Ring* path = outer ? bypass : core;
    int last = int(outer ? std::size(bypass) : std::size(core)) - 1;
    int flag = outer;
    SetShaderValue(field, GetShaderLocation(field,"bypass"), &flag, SHADER_UNIFORM_INT);
    // rückseiten würden die transparenten flächen am einlass doppelt färben.
    rlEnableBackfaceCulling();
    rlBegin(RL_QUADS);
    if (cut) {
        // kurze abschnitte halten die spuren im enger werdenden kanal glatt.
        for (int i = 0; i < last; ++i) {
            Ring a = path[i], b = path[i+1], prev = a;
            int steps = int(std::ceil((b.x-a.x)*24));
            for (int j = 1; j <= steps; ++j) {
                float t = float(j)/steps;
                Ring next{Lerp(a.x,b.x,t), Lerp(a.inner,b.inner,t), Lerp(a.outer,b.outer,t)};
                for (float angle : {0.f, PI}) {
                    float first = angle == 0 ? 1.f : 0.f;
                    point(prev, first, angle);
                    point(prev, 1-first, angle);
                    point(next, 1-first, angle);
                    point(next, first, angle);
                }
                prev = next;
            }
        }
    }
    int sides = cut ? 36 : 72;
    // erst die stirnflächen, dann die beiden kanalwände.
    for (int i : {0, last}) {
        float first = i == 0 ? 0.f : 1.f;
        for (int j = 0; j < sides; ++j) {
            float a = PI + j*PI/36, b = PI + (j+1)*PI/36;
            point(path[i], first, a);
            point(path[i], first, b);
            point(path[i], 1-first, b);
            point(path[i], 1-first, a);
        }
    }
    for (int j = 0; j < sides; ++j) {
        float a = PI + j*PI/36, b = PI + (j+1)*PI/36;
        for (float lane : {0.f, 1.f}) {
            float start = lane == 0 ? b : a;
            float end = lane == 0 ? a : b;
            for (int i = 0; i < last; ++i) {
                point(path[i], lane, start);
                point(path[i], lane, end);
                point(path[i+1], lane, end);
                point(path[i+1], lane, start);
            }
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
}

void drawTrails(const Engine& engine, const View& view) {
    if (engine.speed() < .001) return;
    int count = 120 + view.dust*128/100;
    for (int i = 0; i < count; ++i) {
        bool dust = i >= 120;
        bool inner = i % 10 == 0;
        float lane = std::fmod(i*.618034f, 1.f);
        float turn = std::fmod(i*.414214f, 1.f);
        float angle = view.cut ? ((i/10)%2 ? 1 : -1)*(PI/2-.05f-.28f*turn) : 2*PI*turn;
        double progress = std::fmod(engine.streamTime*(inner ? .248 : .294) + i*.75487766, 1.);
        float x = -5.65f + 11.4f*float(progress);
        auto at = [&](float pos) {
            float radius;
            if (inner) {
                float t = Clamp((pos+1.6f)/2.27f, 0, 1);
                radius = Lerp(.48f+.385f*lane, .568f+.117f*lane, t);
                radius += (.19f*lane-.075f)*Clamp((pos-1.6f)/1.52f, 0, 1);
            } else {
                radius = 1.047f+.478f*lane+.047f*Clamp((pos+1.76f)/.55f, 0, 1)
                         -.198f*Clamp((pos+1.22f)/1.8f, 0, 1)+.237f*Clamp((pos-.82f)/2.3f, 0, 1);
            }
            radius *= 1+.37f*Clamp((-pos-3.52f)/1.9f, 0, 1);
            radius += .08f*Clamp((pos-3.85f)/2, 0, 1);
            return Vector3{pos, radius*std::sin(angle), radius*std::cos(angle)};
        };
        Color color{36,185,255,255};
        if (inner && x > .87f && engine.heat > .1) color = {255,118,35,255};
        if (dust) color = {153,96,22,255};
        float length = dust ? .049f : (inner ? .17f : .31f);
        DrawLine3D(at(x), at(x+length), Fade(color, float(engine.speed()*3)));
    }
}
}

Color fieldColor(Mode mode, double value) {
    bool heat = mode == Mode::Temperature;
    auto palette = heat ? heatColors : pressureColors;
    double level = std::clamp(heat ? (value-200)/200 : value/4, 0., 7.);
    int i = std::min(int(level), 6);
    return ColorLerp(GetColor(palette[i]), GetColor(palette[i+1]), float(level-i));
}

Vector3 probePosition(int station, bool cut) {
    float x = stationX[station];
    int i = 1;
    while (core[i].x < x) ++i;
    Ring a = core[i-1], b = core[i];
    float t = (x-a.x)/(b.x-a.x);
    float r = Lerp(a.outer, b.outer, t);
    if (cut) r = .5f*(r+Lerp(a.inner, b.inner, t));
    return {x, station%2 ? -r : r, .03f};
}

void drawFlow(const Engine& engine, const View& view) {
    if (view.mode == Mode::Airflow) {
        drawTrails(engine, view);
        return;
    }
    if (!field.id) field = LoadShaderFromMemory(vertexShader, fragmentShader);
    int heat = view.mode == Mode::Temperature;
    int cut = view.cut;
    float phase = float(engine.streamTime);
    Profile air = engine.readings();
    float values[StationCount];
    for (int i = 0; i < StationCount; ++i)
        values[i] = float(heat ? air[i].kelvin : air[i].bar);
    Vector3 palette[8];
    for (int i = 0; i < 8; ++i) {
        Color c = GetColor(heat ? heatColors[i] : pressureColors[i]);
        palette[i] = {c.r/255.f, c.g/255.f, c.b/255.f};
    }
    BeginShaderMode(field);
    SetShaderValue(field, GetShaderLocation(field,"phase"), &phase, SHADER_UNIFORM_FLOAT);
    SetShaderValue(field, GetShaderLocation(field,"heat"), &heat, SHADER_UNIFORM_INT);
    SetShaderValue(field, GetShaderLocation(field,"cut"), &cut, SHADER_UNIFORM_INT);
    SetShaderValueV(field, GetShaderLocation(field,"station"), values, SHADER_UNIFORM_FLOAT, StationCount);
    SetShaderValueV(field, GetShaderLocation(field,"palette"), palette, SHADER_UNIFORM_VEC3, 8);
    drawDuct(false, cut);
    if (cut) drawDuct(true, cut);
    EndShaderMode();
}

void unloadFlow() {
    if (field.id) UnloadShader(field);
    field = {};
}
