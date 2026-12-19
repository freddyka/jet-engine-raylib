#include "cycle.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double efficiency = 0.90;
constexpr double bypassRatio = 9.0;
constexpr double ignition = 0.34;

Reading compress(Reading air, double ratio) {
    double rise = (std::pow(ratio, 2.0 / 7.0) - 1) / efficiency;
    return {air.kelvin * (1 + rise), air.bar * ratio};
}
}

Profile designPoint() {
    Reading inlet{288.15, 1.01325};
    Reading fan = compress(inlet, 1.45);
    Reading compressor = compress(fan, 25.0 / 1.45);
    Reading combustor{1550, compressor.bar * 0.96};

    // One kg through the core drives the compressor and nine kg of bypass air.
    // Constant specific heat cancels from the shaft work balance.
    double drop = (compressor.kelvin - inlet.kelvin) +
                  bypassRatio * (fan.kelvin - inlet.kelvin);
    double ratio = std::pow(1 - drop / (efficiency * combustor.kelvin), 3.5);
    Reading turbine{combustor.kelvin - drop, combustor.bar * ratio};

    // The ideal nozzle preserves total temperature and total pressure.
    return {inlet, fan, compressor, combustor, turbine, turbine};
}

void Engine::advance(double seconds) {
    spool = std::clamp(spool + seconds * (running ? 0.34 : -0.53), 0.0, 1.0);
    double target = running ? std::max(0.0, (spool - ignition) / (1 - ignition)) : 0;
    double change = seconds * (running ? 0.51 : 0.23);
    heat += std::clamp(target - heat, -change, change);

    streamTime += seconds * speed();
    highAngle += seconds * 1.93 * spool;
    lowAngle += seconds * 1.4 * std::clamp((spool - 0.23) * 1.3, 0.0, 1.0);
}

double Engine::speed() const {
    return spool * spool * (3 - 2 * spool);
}

const char* Engine::stage() const {
    if (!running) return (spool > 0 || heat > 0) ? "Cooling down" : "Ready";
    if (spool < ignition) return "Cranking";
    return (spool < 1 || heat < 1) ? "Ignition" : "Running";
}

Profile Engine::readings() const {
    static const Profile full = designPoint();
    Profile result{};
    for (int i = 0; i < StationCount; ++i) {
        // Before ignition, air downstream is only heated by compression.
        double cold = full[std::min(i, int(Compressor))].kelvin;
        result[i].kelvin = full[Inlet].kelvin + (cold - full[Inlet].kelvin) * speed()
                           + (full[i].kelvin - cold) * heat;
        result[i].bar = full[Inlet].bar + (full[i].bar - full[Inlet].bar) * speed();
    }
    return result;
}
