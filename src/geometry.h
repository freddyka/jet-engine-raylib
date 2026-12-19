#pragma once

#include <raylib.h>
#include <vector>

// x liegt auf der welle, die beiden radien bestimmen die wandstärke
struct Ring {
    float x;
    float inner;
    float outer;
};

struct Vertex {
    Vector3 position;
    Vector3 normal;  // richtung der oberfläche für das licht
};

// raylib erwartet für jeden eckpunkt drei koordinaten, eine normale und eine farbe
struct Geometry {
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<unsigned char> colors;

    void triangle(Vertex a, Vertex b, Vertex c, Color color);
    Mesh upload() const;
};

void revolve(Geometry& mesh, float x1, float radius1, float x2, float radius2, Color color);
void bladeRow(Geometry& row, float x, float root, float tip, int count,
              float chord, float twist, Color color);
