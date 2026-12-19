#include "geometry.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

void expect(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

Geometry makeRow(int blades) {
    Geometry row;
    bladeRow(row, 0, 0.4f, 1.6f, blades, 0.5f, -1.23f, WHITE);
    return row;
}

int main() {
    Geometry single = makeRow(1);
    expect(!single.positions.empty(), "Missing blade");

    for (int count : {4, 16, 22}) {
        Geometry row = makeRow(count);
        size_t stride = single.positions.size();
        expect(row.positions.size() == count * stride, "Wrong blade count");
        expect(row.normals.size() == row.positions.size(), "Missing normals");
        expect(row.colors.size() == row.positions.size() / 3 * 4, "Missing colours");

        // zwei gegenüberliegende schaufeln spiegeln sich an der welle
        size_t opposite = stride * (count / 2);
        for (size_t i = 0; i < opposite; i += 3) {
            const auto& p = row.positions;
            expect(std::abs(p[i] - p[i + opposite]) < 0.00001f, "Blade moved along shaft");
            expect(std::abs(p[i + 1] + p[i + 1 + opposite]) < 0.00001f, "Wrong y rotation");
            expect(std::abs(p[i + 2] + p[i + 2 + opposite]) < 0.00001f, "Wrong z rotation");
        }
    }

    // ein kegel braucht an der spitze nur halb so viele dreiecke wie ein rohr
    Geometry cone, tube;
    revolve(cone, 0, 0, 1, 1, WHITE);
    revolve(tube, 0, 1, 1, 1, WHITE);
    expect(!cone.positions.empty(), "Missing cone");
    expect(tube.positions.size() == 2 * cone.positions.size(), "Degenerate tip triangles");
}
