#include "engine.h"
#include "flow.h"

#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <initializer_list>
#include <cmath>
#include <cstring>
#include <vector>

namespace {
constexpr float tau = 2 * PI;
constexpr Color aluminium{162, 180, 199, 255};
constexpr Color steel{71, 95, 120, 255};
constexpr Color graphite{21, 39, 55, 255};
constexpr Color pearl{234, 240, 242, 255};
constexpr Color blue{25, 104, 174, 255};
constexpr Color copper{185, 134, 76, 255};
constexpr Color orange{244, 96, 38, 255};

// die schnittebene bleibt fest, auch wenn die schaufeln rotieren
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
uniform float ignition;
uniform bool inspectTurbine;
out vec4 color;

vec3 lamp(vec3 n, vec3 light, vec3 power, vec3 base) {
    vec3 l = normalize(light);
    float diffuse = max(dot(n,l),0.0);
    float highlight = pow(max(dot(n,normalize(l+eye)),0.0),48.0);
    return power * diffuse * (base + vec3(0.7,0.9,1.1) * highlight);
}

void main() {
    if (cut == 1 && position.z > 0) discard;
    vec3 base = paint;
    if (inspectTurbine && position.x < 1.94 && paint.r > 0.7) base = vec3(1,.40,.04);
    if (cut == 2) {
        color = vec4(base,1);
        return;
    }
    vec3 n = normalize(normal);
    if (dot(n,eye) < 0) n = -n;
    base = pow(base,vec3(2.2));
    vec3 fill = mix(vec3(.39,.49,.63),vec3(1,.98,.91),n.y*.5+.5);
    vec3 rgb = .46 * base * fill;
    rgb += lamp(n,vec3(-5,6,3),vec3(.62,.58,.51),base);
    rgb += lamp(n,vec3(3,4,-3),vec3(.35,.50,.66),base);
    rgb += lamp(n,vec3(5,1,5),vec3(.2),base);
    rgb += lamp(n,vec3(-3,-2,-4),vec3(.11,.11,.12),base);
    if (position.x > .8 && position.x < 1.68 && length(position.yz) < .75)
        rgb += ignition * vec3(.38,.08,.008);
    color = vec4(pow(rgb,vec3(1.0/2.2)),1);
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

    void cutFace(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color paint) {
        Vector3 n{0,0,1};
        if (a.y != d.y) {
            vertex(a,n,paint); vertex(b,n,paint); vertex(d,n,paint);
        }
        if (b.y != c.y) {
            vertex(b,n,paint); vertex(c,n,paint); vertex(d,n,paint);
        }
    }

    Mesh upload() const {
        Mesh mesh{};
        if (positions.empty()) return mesh;
        mesh.vertexCount = int(positions.size() / 3);
        mesh.triangleCount = mesh.vertexCount / 3;
        // unloadmesh gibt die drei arrays später frei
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

// position auf der welle und die beiden radien an dieser stelle
struct Ring { float x, inner, outer; };

// zwei kreise auf der welle verbinden
void revolve(Geometry& mesh, float x1, float r1, float x2, float r2, Color color) {
    if ((r1 == 0 && r2 == 0) || (x1 == x2 && r1 == r2)) return;
    for (int i = 0; i < 96; ++i) {
        float a = tau * i / 96, b = tau * (i+1) / 96;
        Vector3 u = Vector3Normalize(polar(r1-r2, x2-x1, a));
        Vector3 v = Vector3Normalize(polar(r1-r2, x2-x1, b));
        Vector3 p = polar(x1,r1,a), q = polar(x1,r1,b);
        Vector3 s = polar(x2,r2,a), t = polar(x2,r2,b);
        if (r1 > 0) {
            mesh.vertex(p,u,color); mesh.vertex(q,v,color); mesh.vertex(s,u,color);
        }
        if (r2 > 0) {
            mesh.vertex(s,u,color); mesh.vertex(q,v,color); mesh.vertex(t,v,color);
        }
    }
}

struct Assembly {
    Geometry fixed, edges, slow, fast;
    float depth = .001f;

    // die schnittflächen zeigen die wandstärke des gehäuses
    void shell(Color c, std::initializer_list<Ring> profile) {
        // ein kleiner versatz trennt überlappende schnittkanten
        depth += .0002f;
        Ring a = *profile.begin();
        revolve(fixed, a.x, a.inner, a.x, a.outer, c);
        Color face = ColorIsEqual(c,pearl) ? orange : c;
        if (ColorIsEqual(c,aluminium)) face = {101,120,143,255};
        for (auto it = profile.begin()+1; it != profile.end(); ++it) {
            Ring b = *it;
            revolve(fixed, a.x,a.outer,b.x,b.outer,c);
            revolve(fixed, b.x,b.inner,a.x,a.inner,c);
            for (float sign : {-1.f,1.f}) {
                edges.cutFace({a.x,sign*a.inner,depth}, {b.x,sign*b.inner,depth},
                              {b.x,sign*b.outer,depth}, {a.x,sign*a.outer,depth}, face);
            }
            a = b;
        }
        revolve(fixed, a.x, a.outer, a.x, a.inner, c);
    }

    void band(float x, float width, float inner, float outer, Color color) {
        shell(color, {{x,inner,outer}, {x+width,inner,outer}});
    }
};

// eine verdrehte schaufel in schichten aufbauen und um die welle wiederholen
void bladeRow(Geometry& row, float x, float root, float tip, int count,
              float chord, float twist, Color paint) {
    constexpr int edges = 14, steps = 10;
    Vector3 points[steps+1][edges], normals[steps+1][edges];
    for (int j = 0; j <= steps; ++j) {
        float t = float(j) / steps;
        float radius = root + (tip-root)*t;
        for (int k = 0; k < edges; ++k) {
            float theta = tau*k/edges;
            float u = .5f * std::cos(theta);
            float camber = .12f*(1-4*u*u) + .059f*std::sin(theta);
            float angle = .43f*t*(t-.85f) + chord/radius * (twist*(.56f+.52f*t)*u + camber);
            float axial = x + chord * (u*(.8f+.2f*t) + .18f*t*t);
            points[j][k] = polar(axial, radius, angle);
        }
    }

    // aus den nachbarpunkten ergibt sich eine glatte oberfläche
    for (int j = 0; j <= steps; ++j) {
        for (int k = 0; k < edges; ++k) {
            auto along = points[std::min(j+1,steps)][k] - points[std::max(j-1,0)][k];
            auto across = points[j][(k+1)%edges] - points[j][(k+edges-1)%edges];
            normals[j][k] = Vector3Normalize(Vector3CrossProduct(along,across));
        }
    }
    for (int i = 0; i < count; ++i) {
        Matrix rotation = MatrixRotateX(tau*i/count);
        auto corner = [&](int j, int k) {
            auto p = Vector3Transform(points[j][k], rotation);
            auto n = Vector3Transform(normals[j][k], rotation);
            row.vertex(p,n,paint);
        };
        for (int j = 0; j < steps; ++j) {
            for (int k = 0; k < edges; ++k) {
                int next = (k+1)%edges;
                corner(j,k); corner(j+1,k); corner(j+1,next);
                corner(j,k); corner(j+1,next); corner(j,next);
            }
        }

        // ober- und unterseite entlang der profilwölbung schließen
        for (int j : {0,steps}) {
            Vector3 n = Vector3Transform({0,j==0?-1.f:1.f,0},rotation);
            auto cap = [&](int k) {
                row.vertex(Vector3Transform(points[j][k%edges],rotation),n,paint);
            };
            for (int k = 0; k < edges/2; ++k) {
                if (k > 0) { cap(k); cap(k+1); cap(edges-k); }
                if (k+1 < edges/2) { cap(k+1); cap(edges-k-1); cap(edges-k); }
            }
        }
    }
}

Assembly assemble(int station) {
    Assembly part;
    switch (station) {
    case Inlet:
        // die beiden wellen sieht man nur in der gesamtansicht
        part.band(-2.81f,5.91f,0,.121f,blue);
        part.band(-1.55f,3.8f,.158f,.207f,copper);
        break;
    case Fan:
        part.shell(aluminium, {{-3.61f,1.66f,1.66f}, {-3.56f,1.61f,1.75f},
                               {-3.44f,1.595f,1.80f}, {-3.27f,1.595f,1.82f}});
        part.shell(pearl, {{-3.27f,1.595f,1.82f}, {-2.65f,1.596f,1.85f},
                           {-1.71f,1.596f,1.804f}, {-1.49f,1.576f,1.795f},
                           {-.26f,1.433f,1.611f}, {.44f,1.352f,1.424f}});
        part.band(-3.22f,.038f,1.818f,1.83f,graphite);
        part.band(-3.12f,.085f,1.819f,1.842f,orange);
        part.band(-2.29f,.047f,1.818f,1.852f,steel);
        part.band(-3.28f,.97f,1.579f,1.6f,graphite);
        part.band(-3.06f,.023f,1.562f,1.585f,steel);
        part.band(-1.57f,.087f,1.779f,1.812f,blue);
        part.band(-1.4f,.022f,1.743f,1.792f,steel);
        part.band(.27f,.12f,1.394f,1.475f,steel);
        part.shell(graphite, {{-3.48f,0,0}, {-3.42f,0,.155f}, {-3.27f,0,.271f},
                              {-3.06f,0,.350f}, {-2.81f,0,.404f}});
        part.shell(graphite, {{-2.81f,.137f,.404f}, {-1.60f,.137f,.415f}});
        part.band(-3.13f,.052f,.282f,.349f,orange);
        part.band(-2.98f,.034f,.331f,.385f,aluminium);
        bladeRow(part.slow, -2.68f,.383f,1.574f,22,.50f,-1.23f,aluminium);
        bladeRow(part.fixed,-1.96f,.414f,1.602f,22,.31f,.89f,steel);
        break;
    case Compressor:
        part.shell(blue, {{-1.68f,.88f,.905f}, {-1.55f,.884f,.985f},
                          {-1.37f,.885f,1.012f}, {-1.31f,.886f,1.012f}});
        part.shell(aluminium, {{-1.31f,.901f,1.01f}, {.707f,.73f,.81f}});
        part.shell(steel, {{-1.60f,.226f,.42f}, {.70f,.226f,.497f}});
        for (int i = 0; i < 7; ++i) {
            // der luftkanal wird von stufe zu stufe enger
            float x = -1.31f + i*.286f, r = .876f - i*.024f;
            part.band(x,.152f,.40f,.532f,blue);
            part.band(x+.157f,.064f,.415f,.502f,aluminium);
            part.band(x,.04f,r+.085f,r+.157f,aluminium);
            bladeRow(part.fast, x+.07f,.515f,r,30,.138f,-1.04f,aluminium);
            bladeRow(part.fixed,x+.215f,.53f,r+.015f,30,.075f,.90f,steel);
        }
        break;
    case Combustor:
        part.shell(steel, {{.707f,.723f,.818f}, {1.04f,.807f,.902f}, {1.69f,.758f,.815f}});
        part.shell(graphite, {{.70f,.226f,.484f}, {1.69f,.226f,.42f}});
        part.shell(copper, {{.768f,.61f,.61f}, {.87f,.61f,.724f}, {1.05f,.705f,.768f}, {1.64f,.659f,.703f}});
        part.shell(copper, {{.768f,.61f,.61f}, {.87f,.51f,.61f}, {.9f,.505f,.55f},
                            {1.07f,.475f,.536f}, {1.62f,.46f,.50f}});
        for (int i = 0; i < 5; ++i)
            part.band(.941f+i*.133f,.045f,.713f-i*.013f,.757f-i*.013f,orange);
        part.band(.704f,.058f,.723f,.854f,graphite);
        break;
    case Turbine:
        part.shell(steel, {{1.69f,.733f,.816f}, {3.10f,.986f,1.055f}});
        for (int i = 0; i < 5; ++i) {
            float x = 1.69f+i*.282f, r = .719f+i*.05f;
            part.band(x,.281f,i<2 ? .226f : .137f,.484f,steel);
            part.band(x+.02f,.034f,.445f,.505f,orange);
            part.band(x+.006f,.043f,r+.057f,r+.122f,aluminium);
            bladeRow(i<2 ? part.fast : part.slow, x+.122f,.468f,r,27,
                     .175f,.99f,i<2 ? copper : aluminium);
            bladeRow(part.fixed,x+.225f,.50f,r+.067f,24,.083f,-.8f,steel);
        }
        break;
    case Nozzle:
        part.shell(steel, {{3.10f,.975f,1.05f}, {3.23f,.944f,1.035f}, {3.793f,.807f,.855f}});
        part.band(3.14f,.056f,.939f,1.06f,graphite);
        part.band(3.256f,.07f,.946f,1.037f,aluminium);
        part.shell(graphite, {{3.10f,0,.483f}, {3.36f,0,.452f}, {3.65f,0,.35f}, {4.12f,0,0}});
        bladeRow(part.fixed,3.24f,.434f,.946f,6,.16f,.3f,aluminium);
        break;
    }
    return part;
}

void drawFlame(float heat) {
    Color color = ColorLerp({101,41,9,255}, {255,175,53,255},heat);
    for (float side : {1.f,-1.f}) {
        Vector3 start{.87f,side*.578f,.006f};
        Vector3 upper{1.06f,side*.676f,.006f};
        Vector3 lower{1.05f,side*.551f,.006f};
        Vector3 endTop{1.61f,side*.632f,.006f};
        Vector3 endBottom{1.61f,side*.527f,.006f};
        DrawTriangle3D(start,upper,lower,color);
        DrawTriangle3D(upper,endTop,lower,color);
        DrawTriangle3D(lower,endTop,endBottom,color);
    }
}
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
    unloadFlow();
}

void Turbofan::draw(const Engine& engine, const View& view, const Camera3D& camera) const {
    rlDisableBackfaceCulling();
    Vector3 eye = Vector3Normalize(camera.position - camera.target);
    SetShaderValue(metal.shader,GetShaderLocation(metal.shader,"eye"),&eye,SHADER_UNIFORM_VEC3);
    float heat = engine.running && view.mode == Mode::Airflow ? float(engine.heat) : 0;
    int highlight = view.part == Turbine;
    SetShaderValue(metal.shader,GetShaderLocation(metal.shader,"ignition"),&heat,SHADER_UNIFORM_FLOAT);
    SetShaderValue(metal.shader,GetShaderLocation(metal.shader,"inspectTurbine"),&highlight,SHADER_UNIFORM_INT);
    int cut = view.cut ? 1 : 0;
    int loc = GetShaderLocation(metal.shader,"cut");
    if (view.mode == Mode::Airflow || view.cut) {
        int first = view.part;
        int last = view.part == Inlet ? Nozzle : view.part;
        SetShaderValue(metal.shader,loc,&cut,SHADER_UNIFORM_INT);
        for (int i = first; i <= last; ++i) {
            const Part& part = parts[i];
            DrawMesh(part.fixed,metal,MatrixIdentity());
            if (part.slow.vertexCount) DrawMesh(part.slow,metal,MatrixRotateX(float(engine.lowAngle)));
            if (part.fast.vertexCount) DrawMesh(part.fast,metal,MatrixRotateX(float(engine.highAngle)));
        }
        if (view.cut) {
            int edge = 2;
            SetShaderValue(metal.shader,loc,&edge,SHADER_UNIFORM_INT);
            for (int i = first; i <= last; ++i)
                DrawMesh(parts[i].edges,metal,MatrixIdentity());
        }
    }
    if (view.cut && view.mode==Mode::Airflow && (view.part==Combustor || view.part==Inlet))
        drawFlame(heat);
    if (view.part == Inlet) drawFlow(engine, view);
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
