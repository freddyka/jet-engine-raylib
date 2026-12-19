#pragma once

#include "engine.h"
#include "geometry.h"
#include <optional>

struct Spot {
    Vector3 position;
    bool bypass;
    int part;
};

struct Measurement {
    double kelvin;           // gesamttemperatur
    double bar;              // gesamtdruck
    double velocity;         // m/s
    double massFlow;         // kg/s
    double mach;
    double dynamicPressure;  // pa
    double force;            // n auf 1 cm²
};

struct DustExposure {
    double airKgPerSecond;
    double volumeM3;
    double inletGrams;
    double coreGrams;
};

inline constexpr float cutDepth = 0.014f;
inline constexpr float stationX[] = {-3.61f, -1.68f, 0.70f, 1.69f, 3.10f, 4.12f};

Ring ductAt(float x, bool outer);
std::optional<Spot> locate(float x, float y, int part = Inlet);
std::optional<Spot> locateCore(Ray ray, int part = Inlet);
Spot marker(int station, bool cut = true);
Spot exitProbe(int station, bool cut = true);
Measurement measure(const Engine& engine, Spot spot);
DustExposure dustExposure(double concentration, double speed, double minutes);

void drawFlow(const Engine& engine, const View& view);
void unloadFlow();
