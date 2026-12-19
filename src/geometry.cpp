#include "geometry.h"

#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr float fullTurn = 2 * PI;

// von vorne sieht man einen kreis in der y-z-ebene
Vector3 onCircle(float x, float radius, float angle) {
    return {x, radius * std::cos(angle), radius * std::sin(angle)};
}
}

// zwei ringe mit einem streifen aus dreiecken verbinden
void revolve(Geometry& mesh, float x1, float radius1, float x2, float radius2, Color color) {
    if (radius1 == 0 && radius2 == 0) return;
    if (x1 == x2 && radius1 == radius2) return;

    constexpr int segments = 96;
    for (int i = 0; i < segments; ++i) {
        float start = fullTurn * i / segments;
        float end = fullTurn * (i + 1) / segments;

        // bei einer schrägen wand kippt auch die normale zur seite
        Vector3 startNormal = Vector3Normalize(onCircle(radius1 - radius2, x2 - x1, start));
        Vector3 endNormal = Vector3Normalize(onCircle(radius1 - radius2, x2 - x1, end));
        Vertex a{onCircle(x1, radius1, start), startNormal};
        Vertex b{onCircle(x1, radius1, end), endNormal};
        Vertex c{onCircle(x2, radius2, start), startNormal};
        Vertex d{onCircle(x2, radius2, end), endNormal};

        // an einer spitze bleibt nur ein dreieck übrig
        if (radius1 > 0) mesh.triangle(a, b, c, color);
        if (radius2 > 0) mesh.triangle(c, b, d, color);
    }
}

namespace {
constexpr int sections = 10;
constexpr int outline = 14;
struct Blade {
    Vertex points[sections + 1][outline];
};

// höhe 0 liegt an der nabe, höhe 1 an der spitze
Vector3 bladePoint(float x, float radius, float height, float angle, float chord, float twist) {
    float width = 0.5f * std::cos(angle);
    float curve = 0.12f * (1 - 4 * width * width);
    float thickness = 0.059f * std::sin(angle);
    float tilt = twist * (0.56f + 0.52f * height);
    float sweep = 0.43f * height * (height - 0.85f);
    float rotation = sweep + chord / radius * (tilt * width + (curve + thickness));
    float position = x + chord * (width * (0.8f + 0.2f * height) + 0.18f * height * height);
    return onCircle(position, radius, rotation);
}

// zwei richtungen auf der fläche ergeben die senkrechte für die beleuchtung
void calculateNormals(Blade& blade) {
    auto& points = blade.points;
    for (int layer = 0; layer <= sections; ++layer) {
        int above = std::min(layer + 1, sections);
        int below = std::max(layer - 1, 0);
        for (int i = 0; i < outline; ++i) {
            int next = (i + 1) % outline;
            int previous = (i + outline - 1) % outline;
            Vector3 along = points[above][i].position - points[below][i].position;
            Vector3 across = points[layer][next].position - points[layer][previous].position;
            points[layer][i].normal = Vector3Normalize(Vector3CrossProduct(along, across));
        }
    }
}

Blade makeBlade(float x, float root, float tip, float chord, float twist) {
    Blade blade{};
    for (int layer = 0; layer <= sections; ++layer) {
        float height = float(layer) / sections;
        float radius = root + (tip - root) * height;
        for (int i = 0; i < outline; ++i) {
            float angle = fullTurn * i / outline;
            blade.points[layer][i].position = bladePoint(x, radius, height, angle, chord, twist);
        }
    }
    calculateNormals(blade);
    return blade;
}

// beim drehen kippt die normale mit der schaufel
Blade rotateBlade(const Blade& original, Matrix rotation) {
    Blade copy = original;
    for (auto& layer : copy.points) {
        for (Vertex& point : layer) {
            point.position = Vector3Transform(point.position, rotation);
            point.normal = Vector3Transform(point.normal, rotation);
        }
    }
    return copy;
}

// immer zwei benachbarte schichten verbinden
void addSides(Geometry& row, const Blade& blade, Color color) {
    for (int layer = 0; layer < sections; ++layer) {
        const auto& lower = blade.points[layer];
        const auto& upper = blade.points[layer + 1];
        for (int i = 0; i < outline; ++i) {
            int next = (i + 1) % outline;
            row.triangle(lower[i], upper[i], upper[next], color);
            row.triangle(lower[i], upper[next], lower[next], color);
        }
    }
}

// am fuß und an der spitze treffen sich vorder- und rückseite
void closeEnd(Geometry& row, const Blade& blade, int layer, Vector3 normal, Color color) {
    Vertex rim[outline];
    for (int i = 0; i < outline; ++i) {
        rim[i] = {blade.points[layer][i].position, normal};
    }
    for (int i = 0; i < outline / 2; ++i) {
        int opposite = (outline - i) % outline;
        if (i > 0) {
            row.triangle(rim[i], rim[i + 1], rim[opposite], color);
        }
        if (i + 1 < outline / 2) {
            row.triangle(rim[i + 1], rim[outline - i - 1], rim[opposite], color);
        }
    }
}
}

// eine schaufel bauen und gleichmäßig um die welle verteilen
void bladeRow(Geometry& row, float x, float root, float tip, int count,
              float chord, float twist, Color color) {
    Blade original = makeBlade(x, root, tip, chord, twist);
    for (int i = 0; i < count; ++i) {
        float angle = fullTurn * i / count;
        Matrix rotation = MatrixRotateX(angle);
        Blade blade = rotateBlade(original, rotation);
        addSides(row, blade, color);
        closeEnd(row, blade, 0, Vector3Transform({0, -1, 0}, rotation), color);
        closeEnd(row, blade, sections, Vector3Transform({0, 1, 0}, rotation), color);
    }
}

void Geometry::triangle(Vertex a, Vertex b, Vertex c, Color color) {
    for (Vertex point : {a, b, c}) {
        Vector3 position = point.position;
        Vector3 normal = point.normal;
        positions.insert(positions.end(), {position.x, position.y, position.z});
        normals.insert(normals.end(), {normal.x, normal.y, normal.z});
        colors.insert(colors.end(), {color.r, color.g, color.b, color.a});
    }
}

// raylib braucht eigene kopien, weil die vektoren nach dem aufbau wegfallen
Mesh Geometry::upload() const {
    Mesh mesh{};
    if (positions.empty()) return mesh;

    mesh.vertexCount = int(positions.size() / 3);
    mesh.triangleCount = mesh.vertexCount / 3;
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
