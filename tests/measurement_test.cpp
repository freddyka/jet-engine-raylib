#include "flow.h"
#include "probe.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

void expect(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

void checkProbes() {
    for (int i = Inlet; i <= Nozzle; ++i) {
        Vector3 p = marker(i).position;
        auto hit = locate(p.x, p.y);
        expect(hit && hit->part == i && !hit->bypass, "Marker in wrong part");
        expect(p.z == cutDepth, "Marker not on cut plane");
        expect(locate(p.x, -p.y, i).has_value(), "Missing lower or upper channel");
        auto surface = locateCore({{p.x, 0.1f, 4}, {0, 0, -1}}, i);
        expect(surface && surface->part == i && surface->position.z > 0, "Missed front wall");
    }
    expect(!locate(0, 0), "Cannot measure inside shaft");
    expect(!locate(2, 0.64f, Compressor), "Outside selected part");
    expect(!locate(0, 1.15f, Compressor), "Bypass visible in isolated compressor");
    expect(!locate(-5, 0.65f), "In front of inlet");
    expect(!locate(5, 0.65f), "Behind nozzle");
    expect(!locateCore({{0, 1.1f, 3}, {0, 0, -1}}), "Ray outside core");
    auto face = locateCore({{-6, 0.63f, 0.09f}, {1, 0, 0}}, Combustor);
    expect(face && std::abs(face->position.x - 0.70f) < 0.0001f, "Missing end cap");

    View view{};
    Ray slanted{{-1, 0.62f, 1 + cutDepth}, {1, 0, -1}};
    auto hit = probeRay(slanted, view);
    expect(hit && std::abs(hit->position.x) < 0.0001f, "Incorrect cut plane intersection");
    view.cut = false;
    expect(!probeRay(slanted, view), "Metal casing hides the flow");
    view.mode = Mode::Temperature;
    expect(probeRay(slanted, view).has_value(), "Missing full core reading");
}

void checkReadings() {
    Engine engine;
    for (int i = Inlet; i <= Nozzle; ++i) {
        auto cold = measure(engine, marker(i));
        expect(cold.bar == 1.01325 && cold.kelvin == 288.15, "Not ambient at rest");
        expect(cold.velocity == 0 && cold.massFlow == 0 && cold.force == 0, "Moving at rest");
    }
    engine.running = true;
    for (int step = 0; step < 60; ++step) {
        engine.advance(0.1);
        const auto readings = engine.readings();
        for (int i = Inlet; i <= Nozzle; ++i) {
            auto end = measure(engine, exitProbe(i));
            expect(std::abs(end.kelvin - readings[i].kelvin) < 0.0001, "Exit temperature");
            expect(std::abs(end.bar - readings[i].bar) < 0.0001, "Exit pressure");
        }
    }

    auto split = locate(0, 1.15f);
    expect(split && split->bypass, "Missing bypass");
    auto outer = measure(engine, *split);
    auto inner = measure(engine, marker(Compressor));
    auto inlet = measure(engine, marker(Inlet));
    expect(outer.massFlow == 180 && inner.massFlow == 20, "Air split");
    expect(inlet.massFlow == inner.massFlow + outer.massFlow, "Mass balance");
    expect(outer.bar == engine.readings()[Fan].bar, "Bypass should keep fan pressure");
    expect(std::abs(inner.kelvin - 544.541) < 0.001, "Compressor temperature");
    expect(std::abs(inner.bar - 5.892) < 0.001, "Compressor pressure");
    expect(std::abs(inner.velocity - 20.237) < 0.001, "Compressor velocity");
    expect(std::abs(inner.dynamicPressure - 771.29) < 0.02, "Dynamic pressure in Pa");
    expect(std::abs(inner.force - 0.07713) < 0.00001, "Force on one square centimetre");
    expect(std::abs(loadForce(inner.dynamicPressure, 5) - 0.385645) < 0.00002, "Force on 5 cm2");
    expect(std::abs(loadForce(inner.dynamicPressure, 10) - inner.force * 10) < 1e-8, "Area scales force");
    engine.running = false;
    for (int step = 0; step < 60; ++step) engine.advance(0.1);
    auto stopped = measure(engine, marker(Compressor));
    expect(loadForce(stopped.dynamicPressure, 10) == 0, "Forces vanish after shutdown");
}

int main() {
    checkProbes();
    checkReadings();
    expect(loadForce(2000, 5) == 1, "Pa and cm2 to newtons");
    expect(loadForce(2000, -1) == 0, "Negative area");
    expect(loadForce(std::numeric_limits<double>::quiet_NaN(), 10) == 0, "Invalid pressure");
    expect(dustExposure(100, 0, 60).inletGrams == 0, "Dust at rest");
    expect(dustExposure(0, 1, 60).inletGrams == 0, "Dust in clean air");
    auto dust = dustExposure(50, 1, 1);
    expect(std::abs(dust.inletGrams - 489.796) < 0.001, "Dust mass");
    expect(std::abs(dust.coreGrams - 48.980) < 0.001, "Dust in core");
    expect(dustExposure(50, 0.5, 2).coreGrams == dust.coreGrams, "Exposure duration");
}
