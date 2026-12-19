#include "engine.h"

#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {
constexpr float tau = 2 * PI;
constexpr Color aluminium{175, 197, 217, 255};
constexpr Color steel{82, 111, 143, 255};
constexpr Color graphite{30, 52, 74, 255};
constexpr Color pearl{225, 236, 247, 255};
constexpr Color blue{29, 100, 174, 255};
constexpr Color copper{205, 132, 72, 255};
constexpr Color orange{255, 104, 35, 255};

// Keep clipping in model space, so the cut stays put when a row spins.
const char* vertexShader = R"(
#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 position;
out vec3 normal;
out vec3 paint;
void main() {
    gl_Position = mvp * vec4(vertexPosition, 1);
    position = vec3(matModel * vec4(vertexPosition, 1));
    normal = mat3(matModel) * vertexNormal;
    paint = vertexColor.rgb;
})";

const char* fragmentShader = R"(
#version 330
in vec3 position;
in vec3 normal;
in vec3 paint;
uniform int cut;
uniform vec3 eye;
out vec4 color;
void main() {
    if (cut == 1 && position.z > 0) discard;
    vec3 n = normalize(normal);
    if (dot(n, eye) < 0) n = -n;
    vec3 light = normalize(vec3(-0.45,0.87,0.33));
    float diffuse = max(dot(n, light), 0);
    float reflection = pow(max(dot(n,normalize(light + eye)),0), 40);
    float rim = pow(1 - max(dot(n, eye), 0), 3);
    vec3 shaded = paint * (0.42 + diffuse * 0.62) + reflection * 0.34
                  + vec3(0.13,0.21,0.27) * rim;
    color = vec4(cut == 2 ? paint : shaded, 1);
})";

Vector3 polar(float x, float r, float angle) {
    return {x, r * std::cos(angle), r * std::sin(angle)};
}

struct Geometry {
    std::vector<float> positions, normals;
    std::vector<unsigned char> colors;

    void vertex(Vector3 p, Vector3 normal, Color c) {
        positions.insert(positions.end(), {p.x, p.y, p.z});
        normals.insert(normals.end(), {normal.x, normal.y, normal.z});
        colors.insert(colors.end(), {c.r, c.g, c.b, c.a});
    }

    void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color paint) {
        auto n = Vector3Normalize(Vector3CrossProduct(b - a, d - a));
        vertex(a,n,paint); vertex(b,n,paint); vertex(c,n,paint);
        vertex(a,n,paint); vertex(c,n,paint); vertex(d,n,paint);
    }

    Mesh upload() const {
        Mesh mesh{};
        if (positions.empty()) return mesh;
        mesh.vertexCount = int(positions.size() / 3);
        mesh.triangleCount = mesh.vertexCount / 3;
        // raylib takes ownership of all three arrays when we unload the mesh.
        unsigned int bytes = unsigned(positions.size() * sizeof(float));
        mesh.vertices = static_cast<float*>(MemAlloc(bytes));
        mesh.normals = static_cast<float*>(MemAlloc(bytes));
        mesh.colors = static_cast<unsigned char*>(MemAlloc(unsigned(colors.size())));
        std::memcpy(mesh.vertices, positions.data(), bytes);
        std::memcpy(mesh.normals, normals.data(), bytes);
        std::memcpy(mesh.colors, colors.data(), colors.size());
        UploadMesh(&mesh, false);
        return mesh;
    }
};

// A sleeve connects two circular sections. Slice edges use the same dimensions.
struct Ring { float x, inner, outer; };

struct Assembly {
    Geometry fixed, edges, slow, fast;

    void sleeve(Ring a, Ring b, Color c) {
        for (int i = 0; i < 96; ++i) {
            float u = tau * i / 96, v = tau * (i + 1) / 96;
            fixed.quad(polar(a.x,a.outer,u), polar(b.x,b.outer,u),
                       polar(b.x,b.outer,v), polar(a.x,a.outer,v), c);
            if (a.inner > 0 || b.inner > 0) {
                fixed.quad(polar(a.x,a.inner,u), polar(b.x,b.inner,u),
                           polar(b.x,b.inner,v), polar(a.x,a.inner,v), c);
            }
            for (Ring r : {a, b}) {
                fixed.quad(polar(r.x,r.outer,u), polar(r.x,r.inner,u),
                           polar(r.x,r.inner,v), polar(r.x,r.outer,v), c);
            }
        }
        for (float sign : {-1.f, 1.f}) {
            edges.quad({a.x,sign*a.inner,0}, {b.x,sign*b.inner,0},
                       {b.x,sign*b.outer,0}, {a.x,sign*a.outer,0}, c);
        }
    }

    void band(float x, float width, float inner, float outer, Color color) {
        sleeve({x,inner,outer}, {x+width,inner,outer}, color);
    }
};

// Twist the blade about the hub. Its tip sweeps farther back than its root.
void bladeRow(Geometry& row, float x, float root, float tip, int count,
              float chord, float twist, Color paint) {
    int steps = tip > 1 ? 12 : 4;
    for (int i = 0; i < count; ++i) {
        auto point = [&](int level, int edge) {
            float t = float(level) / steps;
            float radius = root + (tip - root) * t;
            float u = 0.5f * std::cos(tau * edge / 12);
            float camber = 0.12f * (1 - 4*u*u) + 0.06f * std::sin(tau * edge / 12);
            float angle = tau*i/count + 0.43f*t*(t-0.85f)
                        + chord/radius * (twist*(0.56f + 0.52f*t)*u + camber);
            float axial = x + chord * (u*(0.8f + 0.2f*t) + 0.18f*t*t);
            return polar(axial, radius, angle);
        };
        for (int j = 0; j < steps; ++j) {
            for (int k = 0; k < 12; ++k) {
                bool leadingEdge = tip > 1 && (k == 5 || k == 6);
                row.quad(point(j,k), point(j+1,k), point(j+1,k+1), point(j,k+1),
                         leadingEdge ? graphite : paint);
            }
        }
        for (int k = 0; k < 6; ++k) {
            row.quad(point(steps,k), point(steps,k+1),
                     point(steps,11-k), point(steps,12-k), paint);
        }
    }
}

Assembly assemble(int station) {
    Assembly part;
    switch (station) {
    case Inlet: // Two concentric shafts. Only shown in the full assembly.
        part.band(-2.81f, 5.91f, 0, 0.12f, blue);
        part.band(-1.55f, 3.8f, 0.15f, 0.21f, copper);
        break;
    case Fan:
        part.sleeve({-3.61f,1.61f,1.67f}, {-3.51f,1.59f,1.77f}, aluminium);
        part.sleeve({-3.51f,1.59f,1.77f}, {-3.27f,1.59f,1.82f}, aluminium);
        part.sleeve({-3.27f,1.59f,1.82f}, {-2.65f,1.59f,1.85f}, pearl);
        part.sleeve({-2.65f,1.59f,1.85f}, {-1.65f,1.59f,1.80f}, pearl);
        part.sleeve({-1.65f,1.59f,1.80f}, {-0.21f,1.42f,1.60f}, pearl);
        part.sleeve({-0.21f,1.42f,1.60f}, {0.44f,1.35f,1.42f}, pearl);
        part.band(-3.15f, 0.09f, 1.83f, 1.85f, orange);
        part.band(-2.31f, 0.04f, 1.83f, 1.85f, steel);
        part.band(-1.65f, 0.08f, 1.8f, 1.82f, blue);
        part.band(0.31f, 0.13f, 1.42f, 1.47f, steel);
        part.sleeve({-3.47f,0,0.04f}, {-3.32f,0,0.25f}, graphite);
        part.sleeve({-3.32f,0,0.25f}, {-2.81f,0,0.41f}, graphite);
        part.band(-3.13f, 0.06f, 0.29f, 0.34f, orange);
        part.band(-2.81f, 1.21f, 0.13f, 0.42f, graphite);
        bladeRow(part.slow, -2.68f, 0.41f, 1.574f, 22, 0.5f, -1.23f, aluminium);
        bladeRow(part.fixed, -1.96f, 0.42f, 1.59f, 22, 0.31f, 0.89f, steel);
        break;
    case Compressor:
        part.sleeve({-1.68f,0.88f,0.91f}, {-1.31f,0.90f,1.01f}, blue);
        part.sleeve({-1.31f,0.90f,1.01f}, {0.70f,0.73f,0.81f}, aluminium);
        part.sleeve({-1.60f,0.22f,0.42f}, {0.70f,0.22f,0.50f}, steel);
        for (int i = 0; i < 7; ++i) {
            float x = -1.31f + i*0.286f, r = 0.876f - i*0.024f;
            part.band(x, 0.15f, 0.42f, 0.53f, blue);
            part.band(x+0.16f, 0.08f, 0.43f, 0.52f, aluminium);
            part.band(x, 0.04f, r+0.12f, r+0.16f, steel);
            bladeRow(part.fast, x+0.07f, 0.52f, r, 30, 0.14f, -1.04f, aluminium);
            bladeRow(part.fixed, x+0.215f, 0.51f, r+0.01f, 30, 0.075f, 0.9f, steel);
        }
        break;
    case Combustor:
        part.sleeve({0.7f,0.72f,0.81f}, {1.04f,0.81f,0.90f}, steel);
        part.sleeve({1.04f,0.81f,0.9f}, {1.69f,0.76f,0.82f}, steel);
        part.sleeve({0.70f,0.22f,0.50f}, {1.69f,0.22f,0.46f}, graphite);
        part.sleeve({0.83f,0.64f,0.71f}, {1.05f,0.72f,0.77f}, copper);
        part.sleeve({1.05f,0.72f,0.77f}, {1.64f,0.66f,0.70f}, copper);
        part.sleeve({0.83f,0.5f,0.6f}, {1.64f,0.46f,0.51f}, copper);
        for (int i = 0; i < 5; ++i)
            part.band(0.94f+i*0.135f, 0.04f, 0.714f-i*0.01f, 0.765f-i*0.01f, orange);
        break;
    case Turbine:
        part.sleeve({1.69f,0.73f,0.82f}, {3.10f,0.98f,1.055f}, steel);
        for (int i = 0; i < 5; ++i) {
            float x = 1.69f + i*0.282f, r = 0.716f + i*0.05f;
            part.band(x, 0.281f, i<2 ? 0.22f : 0.13f, 0.49f, steel);
            part.band(x+0.02f, 0.034f, 0.49f, 0.51f, orange);
            part.band(x, 0.04f, r+0.10f, r+0.13f, aluminium);
            bladeRow(i<2 ? part.fast : part.slow, x+0.12f, 0.48f, r, 27,
                     0.17f, 0.99f, i<2 ? copper : aluminium);
            bladeRow(part.fixed, x+0.235f, 0.49f, r+0.05f, 24, 0.08f, -0.8f, steel);
        }
        break;
    case Nozzle:
        part.sleeve({3.1f,0.98f,1.055f}, {3.79f,0.81f,0.85f}, steel);
        part.band(3.14f, 0.06f, 1.04f, 1.07f, graphite);
        part.sleeve({3.1f,0,0.49f}, {3.6f,0,0.36f}, graphite);
        part.sleeve({3.6f,0,0.36f}, {4.12f,0,0.001f}, graphite);
        bladeRow(part.fixed, 3.24f, 0.48f, 0.93f, 6, 0.16f, 0.3f, aluminium);
        break;
    }
    return part;
}

constexpr std::array<float, StationCount> stationX{-3.61f, -1.68f, 0.70f, 1.69f, 3.10f, 4.12f};
constexpr Ring core[] = {
    {-4.18f,.08f,.91f}, {-3.61f,.08f,.89f}, {-3.47f,.10f,.89f}, {-3.22f,.31f,.89f},
    {-2.81f,.42f,.89f}, {-1.68f,.44f,.89f}, {-1.42f,.47f,.86f}, {-1.26f,.55f,.86f},
    {.70f,.55f,.71f}, {.88f,.57f,.65f}, {1.04f,.55f,.70f}, {1.58f,.51f,.65f},
    {1.74f,.51f,.715f}, {2.4f,.51f,.835f}, {3.1f,.51f,.962f}, {3.63f,.37f,.84f},
    {3.79f,.27f,.80f}, {4.12f,.025f,.78f}, {4.47f,.025f,.77f}
};
constexpr Ring bypass[] = {
    {-4.18f,.91f,1.65f}, {-3.61f,.89f,1.57f}, {-1.79f,.89f,1.57f},
    {-1.66f,.97f,1.57f}, {-1.43f,1.047f,1.55f}, {-.65f,1.0f,1.45f},
    {.44f,.896f,1.33f}, {.67f,.891f,1.31f}, {4.8f,1.16f,1.57f}
};

float radiusAt(float x, float lane, bool outer) {
    auto path = outer ? bypass : core;
    int count = outer ? int(std::size(bypass)) : int(std::size(core));
    int i = 1;
    while (i < count-1 && path[i].x < x) ++i;
    auto a = path[i-1], b = path[i];
    float t = std::clamp((x-a.x)/(b.x-a.x), 0.f, 1.f);
    return Lerp(Lerp(a.inner,a.outer,lane), Lerp(b.inner,b.outer,lane), t);
}

// Interpolation only describes the space between stations. There is no CFD grid.
double valueAt(const Profile& air, Mode mode, float x, bool outer) {
    double left = air[Inlet].kelvin;
    if (mode == Mode::Pressure) left = air[Inlet].bar;
    for (int i = Fan; i < StationCount; ++i) {
        double right = mode == Mode::Temperature ? air[i].kelvin : air[i].bar;
        float start = i == Fan ? -3.03f : stationX[i-1];
        float end = i == Fan ? -2.22f : stationX[i];
        if (x <= end) {
            double t = std::clamp((x-start)/(end-start), 0.f, 1.f);
            if (mode == Mode::Pressure) return left * std::pow(right/left, t);
            if (i != Compressor) t = t*t*(3 - 2*t);
            return left + t*(right-left);
        }
        if (outer) return right;
        left = right;
    }
    return left;
}

void drawField(const Profile& air, const View& view) {
    rlBegin(RL_QUADS);
    for (bool outer : {false,true}) {
        if (outer && !view.cut) break;
        float end = outer ? 0.67f : 4.47f;
        for (float x = -4.18f; x < end; x += 0.03f) {
            Color paint = fieldColor(view.mode, valueAt(air,view.mode,x,outer));
            if (view.cut) {
                for (float side : {1.f,-1.f}) {
                    rlColor4ub(paint.r,paint.g,paint.b,255);
                    rlVertex3f(x, side*radiusAt(x,0,outer), 0.018f);
                    rlVertex3f(x, side*radiusAt(x,1,outer), 0.018f);
                    rlVertex3f(x+.03f, side*radiusAt(x+.03f,1,outer), 0.018f);
                    rlVertex3f(x+.03f, side*radiusAt(x+.03f,0,outer), 0.018f);
                }
            } else {
                float a = radiusAt(x,1,false), b = radiusAt(x+.03f,1,false);
                for (int i = 0; i < 64; ++i) {
                    float u = tau*i/64, v = tau*(i+1)/64;
                    float light = .81f + .19f*std::cos(u-.81f);
                    rlColor4ub(paint.r*light, paint.g*light, paint.b*light, 255);
                    for (auto p : {polar(x,a,u), polar(x,a,v), polar(x+.03f,b,v), polar(x+.03f,b,u)})
                        rlVertex3f(p.x,p.y,p.z);
                }
            }
        }
    }
    rlEnd();
}

void drawFlame(float heat) {
    Color flame = ColorLerp({68,32,12,255}, {255,186,63,255},heat);
    for (float side : {1.f,-1.f}) {
        Vector3 start{.88f,side*.62f,.005f};
        Vector3 upper{1.08f,side*.69f,.005f};
        Vector3 lower{1.08f,side*.55f,.005f};
        Vector3 end{1.65f,side*.59f,.005f};
        DrawTriangle3D(start,upper,lower,flame);
        DrawTriangle3D(upper,end,lower,flame);
    }
}

void drawAir(const Engine& engine, const View& view) {
    if (engine.spool == 0) return;
    bool field = view.mode != Mode::Airflow;
    if (field && !view.cut) return;
    for (int i = 0; i < 200 + (field ? 0 : view.dust); ++i) {
        bool outer = i % 4 != 0;
        bool dust = i >= 200;
        float lane = 0.1f + 0.8f * std::fmod(i * .618034f, 1.f);
        float angle = view.cut ? ((i/4)%2 ? 0.f : PI) : i * 2.4f;
        float u = std::fmod(engine.streamTime * (outer ? .294 : .248) + i*.75487766, 1.);
        float x = -5.3f + u*10.6f;
        auto at = [&](float pos) {
            float radius = radiusAt(pos,lane,outer);
            if (pos < -3.61f) radius *= 1 + .14f * (-pos-3.61f);
            Vector3 p = polar(pos,radius,angle);
            if (view.cut) p.z += 0.04f;
            return p;
        };
        Color color{74,208,255,255};
        if (!outer && x > 0.88f && engine.heat > 0.1) color = orange;
        if (dust) color = {233,184,113,255};
        if (field) color = WHITE;
        float length = dust ? .05f : (outer ? .42f : .23f);
        float alpha = float(std::min(1.0,engine.speed()*4));
        if (field) alpha *= 0.52f;
        for (int j = 0; j < 5; ++j) {
            DrawLine3D(at(x + j*length/5),at(x + (j+1)*length/5),Fade(color,alpha*(j+1)/5));
        }
    }
}
} // namespace

Color fieldColor(Mode mode, double value) {
    constexpr unsigned int heat[] = {0x172b90ff,0x0074d0ff,0x00c5e1ff,0x89ebd0ff,
                                     0xfff27dff,0xff9c31ff,0xea411aff,0xaf041aff};
    constexpr unsigned int pressure[] = {0x342065ff,0x354cb4ff,0x086dc1ff,0x0a95baff,
                                         0x0eb99fff,0x70cf74ff,0xc9dd46ff,0xffe556ff};
    bool temp = mode == Mode::Temperature;
    auto palette = temp ? heat : pressure;
    double level = std::clamp(temp ? (value-200)/200 : value/4, 0., 7.);
    int i = std::min(int(level), 6);
    return ColorLerp(GetColor(palette[i]), GetColor(palette[i+1]), float(level-i));
}

Vector3 probePosition(int station, bool cut) {
    float x = stationX[station];
    float r = radiusAt(x, cut ? 0.5f : 1.0f, false);
    return {x, station%2 ? -r : r, 0.03f};
}

Turbofan::Turbofan() {
    metal = LoadMaterialDefault();
    metal.shader = LoadShaderFromMemory(vertexShader, fragmentShader);
    for (int i = 0; i < StationCount; ++i) {
        Assembly a = assemble(i);
        parts[i] = {a.fixed.upload(), a.edges.upload(), a.slow.upload(), a.fast.upload()};
    }
}

Turbofan::~Turbofan() {
    for (const Part& p : parts) {
        for (Mesh mesh : {p.fixed,p.edges,p.slow,p.fast}) {
            if (mesh.vertexCount) UnloadMesh(mesh);
        }
    }
    UnloadMaterial(metal);
}

void Turbofan::draw(const Engine& engine, const View& view, const Camera3D& camera) const {
    rlDisableBackfaceCulling();
    Vector3 eye = Vector3Normalize(camera.position - camera.target);
    SetShaderValue(metal.shader,GetShaderLocation(metal.shader,"eye"),&eye,SHADER_UNIFORM_VEC3);
    int cut = view.cut ? 1 : 0;
    int edge = 2;
    int loc = GetShaderLocation(metal.shader,"cut");
    if (view.mode == Mode::Airflow || view.cut) {
        for (int i = 0; i < StationCount; ++i) {
            if (view.part != Inlet && view.part != i) continue;
            const Part& part = parts[i];
            SetShaderValue(metal.shader,loc,&cut,SHADER_UNIFORM_INT);
            DrawMesh(part.fixed,metal,MatrixIdentity());
            if (part.slow.vertexCount) DrawMesh(part.slow,metal,MatrixRotateX(float(engine.lowAngle)));
            if (part.fast.vertexCount) DrawMesh(part.fast,metal,MatrixRotateX(float(engine.highAngle)));
            if (view.cut) {
                SetShaderValue(metal.shader,loc,&edge,SHADER_UNIFORM_INT);
                DrawMesh(part.edges,metal,MatrixIdentity());
            }
        }
    }
    if (view.mode != Mode::Airflow) drawField(engine.readings(),view);
    else if (view.cut && (view.part==Combustor || view.part==Inlet))
        drawFlame(engine.running ? float(engine.heat) : 0);
    if (view.part == Inlet) drawAir(engine,view);
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
