#pragma once

#include "cycle.h"
#include <raylib.h>
#include <array>

enum class Mode { Airflow, Temperature, Pressure };

struct View {
    Mode mode = Mode::Airflow;
    int part = Inlet; // einlass steht hier für die gesamtansicht
    bool cut = true;
    int dust = 0;
    float yaw = -0.42f;
    float pitch = 0.105f;
};

Color fieldColor(Mode mode, double value);
Vector3 probePosition(int station, bool cut);

class Turbofan {
public:
    Turbofan();
    ~Turbofan();
    Turbofan(const Turbofan&) = delete;
    Turbofan& operator=(const Turbofan&) = delete;

    void draw(const Engine& engine, const View& view, const Camera3D& camera) const;

private:
    struct Part {
        Mesh fixed{};
        Mesh edges{};
        Mesh slow{};
        Mesh fast{};
    };
    std::array<Part, StationCount> parts{};
    Material metal{};
};
