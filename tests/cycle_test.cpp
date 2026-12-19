#include "cycle.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

void expect(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

void checkAmbient(const Profile& p) {
    for (auto air : p) {
        expect(std::abs(air.kelvin - 288.15) < 0.001, "Hot at rest");
        expect(std::abs(air.bar - 1.01325) < 0.001, "Pressurised at rest");
    }
}

int main() {
    auto p = designPoint();
    expect(std::abs(p[Fan].kelvin - 324.009) < 0.001, "Fan temperature");
    expect(std::abs(p[Compressor].kelvin - 776.120) < 0.001, "Compressor temperature");
    expect(std::abs(p[Compressor].bar - 25.33125) < 0.001, "Compressor pressure");
    expect(std::abs(p[Combustor].bar - 24.318) < 0.001, "Combustor pressure loss");
    expect(p[Combustor].kelvin == 1550, "Firing temperature");
    expect(std::abs(p[Turbine].kelvin - 739.299) < 0.001, "Turbine temperature");
    expect(std::abs(p[Turbine].bar - 1.15649) < 0.001, "Turbine pressure");
    expect(p[Turbine].bar == p[Nozzle].bar && p[Turbine].kelvin == p[Nozzle].kelvin,
           "Ideal nozzle must conserve total quantities");

    for (int fps : {30, 60, 144}) {
        Engine engine;
        checkAmbient(engine.readings());
        engine.running = true;
        for (int frame = 0; frame < 4 * fps; ++frame) {
            engine.advance(1.0 / fps);
            if (frame < fps - 1) expect(engine.heat == 0, "Ignition too early");
            auto air = engine.readings();
            expect(air[Compressor].bar >= air[Combustor].bar, "Unexpected pressure gain");
        }
        expect(engine.readings()[Combustor].kelvin == 1550, "Failed to reach full power");
        engine.running = false;
        for (int frame = 0; frame < 2 * fps; ++frame) engine.advance(1.0 / fps);
        expect(engine.spool == 0 && engine.heat > 0, "Expected residual heat");
        for (int frame = 0; frame < 3 * fps; ++frame) engine.advance(1.0 / fps);
        checkAmbient(engine.readings());
    }
}
