#include "engine.h"
#include "flow.h"
#include "geometry.h"
#include "shaders.h"

#include <raymath.h>
#include <rlgl.h>
#include <vector>

namespace {
constexpr Color aluminium{162, 180, 199, 255};
constexpr Color steel{71, 95, 120, 255};
constexpr Color graphite{21, 39, 55, 255};
constexpr Color pearl{234, 240, 242, 255};
constexpr Color blue{25, 104, 174, 255};
constexpr Color copper{185, 134, 76, 255};
constexpr Color orange{244, 96, 38, 255};

// die schnittflächen zeigen oben und unten die wandstärke des gehäuses
void addCutFace(Geometry& edges, Ring left, Ring right, float depth, Color color) {
    Vector3 normal{0, 0, 1};
    for (float side : {-1.f, 1.f}) {
        Vertex a{{left.x, side * left.inner, depth}, normal};
        Vertex b{{right.x, side * right.inner, depth}, normal};
        Vertex c{{right.x, side * right.outer, depth}, normal};
        Vertex d{{left.x, side * left.outer, depth}, normal};
        if (left.inner != left.outer) edges.triangle(a, b, d, color);
        if (right.inner != right.outer) edges.triangle(b, c, d, color);
    }
}

struct Assembly {
    Geometry fixed, edges, slow, fast;
    float depth = 0.001f;

    // aus dem längsschnitt entsteht ein hohler körper um die welle
    void shell(Color color, const std::vector<Ring>& profile) {
        if (profile.size() < 2) return;

        Color edgeColor = color;
        if (ColorIsEqual(color, pearl)) edgeColor = orange;
        if (ColorIsEqual(color, aluminium)) edgeColor = {101, 120, 143, 255};

        // ein kleiner versatz trennt überlappende schnittflächen
        depth += 0.0002f;
        Ring first = profile.front();
        revolve(fixed, first.x, first.inner, first.x, first.outer, color);
        for (size_t i = 1; i < profile.size(); ++i) {
            Ring left = profile[i - 1];
            Ring right = profile[i];
            revolve(fixed, left.x, left.outer, right.x, right.outer, color);
            revolve(fixed, right.x, right.inner, left.x, left.inner, color);
            addCutFace(edges, left, right, depth, edgeColor);
        }
        Ring last = profile.back();
        revolve(fixed, last.x, last.outer, last.x, last.inner, color);
    }

    // ein band hat an beiden seiten dieselben radien
    void band(float x, float width, float inner, float outer, Color color) {
        shell(color, {{x, inner, outer}, {x + width, inner, outer}});
    }

    EnginePart upload() const {
        return {fixed.upload(), edges.upload(), slow.upload(), fast.upload()};
    }
};

EnginePart buildShafts() {
    Assembly part;
    // die beiden wellen sieht man nur in der gesamtansicht
    part.band(-2.81f, 5.91f, 0, 0.121f, blue);
    part.band(-1.55f, 3.8f, 0.158f, 0.207f, copper);
    return part.upload();
}

EnginePart buildFan() {
    Assembly part;
    // einlauflippe, gehäuse und farbige ringe
    part.shell(aluminium, {{-3.61f, 1.66f, 1.66f}, {-3.56f, 1.61f, 1.75f},
                           {-3.44f, 1.595f, 1.80f}, {-3.27f, 1.595f, 1.82f}});
    part.shell(pearl, {{-3.27f, 1.595f, 1.82f}, {-2.65f, 1.596f, 1.85f},
                       {-1.71f, 1.596f, 1.804f}, {-1.49f, 1.576f, 1.795f},
                       {-0.26f, 1.433f, 1.611f}, {0.44f, 1.352f, 1.424f}});
    part.band(-3.22f, 0.038f, 1.818f, 1.83f, graphite);
    part.band(-3.12f, 0.085f, 1.819f, 1.842f, orange);
    part.band(-2.29f, 0.047f, 1.818f, 1.852f, steel);
    part.band(-3.28f, 0.97f, 1.579f, 1.6f, graphite);
    part.band(-3.06f, 0.023f, 1.562f, 1.585f, steel);
    part.band(-1.57f, 0.087f, 1.779f, 1.812f, blue);
    part.band(-1.4f, 0.022f, 1.743f, 1.792f, steel);
    part.band(0.27f, 0.12f, 1.394f, 1.475f, steel);

    // die nabe sitzt in der mitte des fans
    part.shell(graphite, {{-3.48f, 0, 0}, {-3.42f, 0, 0.155f}, {-3.27f, 0, 0.271f},
                          {-3.06f, 0, 0.350f}, {-2.81f, 0, 0.404f}});
    part.shell(graphite, {{-2.81f, 0.137f, 0.404f}, {-1.60f, 0.137f, 0.415f}});
    part.band(-3.13f, 0.052f, 0.282f, 0.349f, orange);
    part.band(-2.98f, 0.034f, 0.331f, 0.385f, aluminium);

    // vorne dreht sich der rotor, dahinter stehen die leitschaufeln fest
    constexpr int fanBlades = 22;
    bladeRow(part.slow, -2.68f, 0.383f, 1.574f, fanBlades, 0.50f, -1.23f, aluminium);
    bladeRow(part.fixed, -1.96f, 0.414f, 1.602f, 22, 0.31f, 0.89f, steel);
    return part.upload();
}

EnginePart buildCompressor() {
    Assembly part;
    part.shell(blue, {{-1.68f, 0.88f, 0.905f}, {-1.55f, 0.884f, 0.985f},
                      {-1.37f, 0.885f, 1.012f}, {-1.31f, 0.886f, 1.012f}});
    part.shell(aluminium, {{-1.31f, 0.901f, 1.01f}, {0.707f, 0.73f, 0.81f}});
    part.shell(steel, {{-1.60f, 0.226f, 0.42f}, {0.70f, 0.226f, 0.497f}});
    for (int stage = 0; stage < 7; ++stage) {
        // der luftkanal wird von stufe zu stufe enger
        float x = -1.31f + stage * 0.286f;
        float radius = 0.876f - stage * 0.024f;
        part.band(x, 0.152f, 0.40f, 0.532f, blue);
        part.band(x + 0.157f, 0.064f, 0.415f, 0.502f, aluminium);
        part.band(x, 0.04f, radius + 0.085f, radius + 0.157f, aluminium);
        bladeRow(part.fast, x + 0.07f, 0.515f, radius, 30, 0.138f, -1.04f, aluminium);
        bladeRow(part.fixed, x + 0.215f, 0.53f, radius + 0.015f, 30, 0.075f, 0.90f, steel);
    }
    return part.upload();
}

EnginePart buildCombustor() {
    Assembly part;
    part.shell(steel, {{0.707f, 0.723f, 0.818f}, {1.04f, 0.807f, 0.902f}, {1.69f, 0.758f, 0.815f}});
    part.shell(graphite, {{0.70f, 0.226f, 0.484f}, {1.69f, 0.226f, 0.42f}});
    part.shell(copper, {{0.768f, 0.61f, 0.61f}, {0.87f, 0.61f, 0.724f},
                        {1.05f, 0.705f, 0.768f}, {1.64f, 0.659f, 0.703f}});
    part.shell(copper, {{0.768f, 0.61f, 0.61f}, {0.87f, 0.51f, 0.61f}, {0.9f, 0.505f, 0.55f},
                        {1.07f, 0.475f, 0.536f}, {1.62f, 0.46f, 0.50f}});
    for (int i = 0; i < 5; ++i) {
        float x = 0.941f + i * 0.133f;
        float taper = i * 0.013f;
        part.band(x, 0.045f, 0.713f - taper, 0.757f - taper, orange);
    }
    part.band(0.704f, 0.058f, 0.723f, 0.854f, graphite);
    return part.upload();
}

EnginePart buildTurbine() {
    Assembly part;
    part.shell(steel, {{1.69f, 0.733f, 0.816f}, {3.10f, 0.986f, 1.055f}});
    for (int stage = 0; stage < 5; ++stage) {
        float x = 1.69f + stage * 0.282f;
        float radius = 0.719f + stage * 0.05f;

        // die ersten zwei stufen treiben den verdichter an, die übrigen den fan
        bool highPressure = stage < 2;
        float shaftRadius = highPressure ? 0.226f : 0.137f;
        Geometry& rotor = highPressure ? part.fast : part.slow;
        Color material = highPressure ? copper : aluminium;

        part.band(x, 0.281f, shaftRadius, 0.484f, steel);
        part.band(x + 0.02f, 0.034f, 0.445f, 0.505f, orange);
        part.band(x + 0.006f, 0.043f, radius + 0.057f, radius + 0.122f, aluminium);
        bladeRow(rotor, x + 0.122f, 0.468f, radius, 27, 0.175f, 0.99f, material);
        bladeRow(part.fixed, x + 0.225f, 0.50f, radius + 0.067f, 24, 0.083f, -0.8f, steel);
    }
    return part.upload();
}

EnginePart buildNozzle() {
    Assembly part;
    part.shell(steel, {{3.10f, 0.975f, 1.05f}, {3.23f, 0.944f, 1.035f}, {3.793f, 0.807f, 0.855f}});
    part.band(3.14f, 0.056f, 0.939f, 1.06f, graphite);
    part.band(3.256f, 0.07f, 0.946f, 1.037f, aluminium);
    part.shell(graphite, {{3.10f, 0, 0.483f}, {3.36f, 0, 0.452f}, {3.65f, 0, 0.35f}, {4.12f, 0, 0}});
    bladeRow(part.fixed, 3.24f, 0.434f, 0.946f, 6, 0.16f, 0.3f, aluminium);
    return part.upload();
}

void drawFlame(float heat) {
    Color color = ColorLerp({101, 41, 9, 255}, {255, 175, 53, 255}, heat);
    for (float side : {1.f, -1.f}) {
        Vector3 start{0.87f, side * 0.578f, 0.006f};
        Vector3 upper{1.06f, side * 0.676f, 0.006f};
        Vector3 lower{1.05f, side * 0.551f, 0.006f};
        Vector3 endTop{1.61f, side * 0.632f, 0.006f};
        Vector3 endBottom{1.61f, side * 0.527f, 0.006f};
        DrawTriangle3D(start, upper, lower, color);
        DrawTriangle3D(upper, endTop, lower, color);
        DrawTriangle3D(lower, endTop, endBottom, color);
    }
}
}

Turbofan::Turbofan() {
    metal = LoadMaterialDefault();
    metal.shader = LoadShaderFromMemory(shaders::metalVertex, shaders::metalFragment);

    // von vorne nach hinten, einmal beim programmstart
    parts[Inlet] = buildShafts();
    parts[Fan] = buildFan();
    parts[Compressor] = buildCompressor();
    parts[Combustor] = buildCombustor();
    parts[Turbine] = buildTurbine();
    parts[Nozzle] = buildNozzle();
}

Turbofan::~Turbofan() {
    for (const EnginePart& part : parts) {
        for (Mesh mesh : {part.fixed, part.edges, part.slow, part.fast}) {
            if (mesh.vertexCount) UnloadMesh(mesh);
        }
    }
    UnloadMaterial(metal);
    unloadFlow();
}

void Turbofan::draw(const Engine& engine, const View& view, const Camera3D& camera) const {
    rlDisableBackfaceCulling();
    bool showAir = view.mode == Mode::Airflow;
    bool fullEngine = view.part == Inlet;
    float heat = engine.running && showAir ? float(engine.heat) : 0;

    // ohne schnitt zeigt die farbansicht nur den luftkanal
    if (showAir || view.cut) {
        Vector3 eye = Vector3Normalize(camera.position - camera.target);
        int highlight = view.part == Turbine;
        int cut = view.cut ? 1 : 0;
        Shader shader = metal.shader;
        int cutLocation = GetShaderLocation(shader, "cut");
        SetShaderValue(shader, GetShaderLocation(shader, "eye"), &eye, SHADER_UNIFORM_VEC3);
        SetShaderValue(shader, GetShaderLocation(shader, "ignition"), &heat, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader, GetShaderLocation(shader, "inspectTurbine"), &highlight, SHADER_UNIFORM_INT);
        SetShaderValue(shader, cutLocation, &cut, SHADER_UNIFORM_INT);

        // alle schaufeln auf derselben welle drehen sich zusammen
        Matrix slowRotation = MatrixRotateX(float(engine.lowAngle));
        Matrix fastRotation = MatrixRotateX(float(engine.highAngle));
        int last = fullEngine ? Nozzle : view.part;
        for (int i = view.part; i <= last; ++i) {
            const EnginePart& part = parts[i];
            DrawMesh(part.fixed, metal, MatrixIdentity());
            if (part.slow.vertexCount) DrawMesh(part.slow, metal, slowRotation);
            if (part.fast.vertexCount) DrawMesh(part.fast, metal, fastRotation);
        }

        if (view.cut) {
            int edgesOnly = 2;
            SetShaderValue(shader, cutLocation, &edgesOnly, SHADER_UNIFORM_INT);
            for (int i = view.part; i <= last; ++i) {
                DrawMesh(parts[i].edges, metal, MatrixIdentity());
            }
        }
    }

    if (view.cut && showAir && (fullEngine || view.part == Combustor)) {
        drawFlame(heat);
    }
    if (fullEngine) drawFlow(engine, view);
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
