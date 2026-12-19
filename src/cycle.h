#pragma once

#include <array>

struct Reading {
    double kelvin;
    double bar;
};

enum Station { Inlet, Fan, Compressor, Combustor, Turbine, Nozzle, StationCount };
using Profile = std::array<Reading, StationCount>;

Profile designPoint();

// All factors are fractions. Speeds are slowed down for viewing.
struct Engine {
    bool running = false;
    double spool = 0;
    double heat = 0;
    double streamTime = 0;
    double lowAngle = 0;
    double highAngle = 0;

    void advance(double seconds);
    double speed() const;
    const char* stage() const;
    Profile readings() const;
};
