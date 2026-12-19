#include "cycle.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double efficiency = 0.90;
constexpr double ignitionSpeed = 0.34;
// für luft mit kappa = 1,4 ergibt (kappa - 1) / kappa den wert 2/7
constexpr double temperatureExponent = 2.0 / 7.0;

Reading compress(Reading air, double pressureRatio) {
    // bei gleichem druckanstieg erwärmt sich die luft durch verluste stärker
    const double idealRise = std::pow(pressureRatio, temperatureExponent) - 1;
    const double actualRise = idealRise / efficiency;
    return {air.kelvin * (1 + actualRise), air.bar * pressureRatio};
}
}

// temperatur und druck an den sechs messstellen bei voller leistung
Profile designPoint() {
    constexpr double fanRatio = 1.45;
    constexpr double totalRatio = 25.0;
    const Reading inlet{288.15, 1.01325};
    const Reading fan = compress(inlet, fanRatio);
    // der fan hat schon einen teil des drucks aufgebaut
    const Reading compressor = compress(fan, totalRatio / fanRatio);
    const Reading combustor{1550, compressor.bar * 0.96}; // 4 % druckverlust

    // die turbine treibt fan und verdichter an
    // auf 1 kg kernluft kommen 9 kg im nebenstrom
    constexpr double bypassRatio = 9.0;
    const double coreRise = compressor.kelvin - inlet.kelvin;
    const double bypassRise = fan.kelvin - inlet.kelvin;
    const double turbineDrop = coreRise + bypassRatio * bypassRise;
    const double idealDropFraction = turbineDrop / (efficiency * combustor.kelvin);
    const double pressureRatio = std::pow(1 - idealDropFraction, 1 / temperatureExponent);
    const Reading turbine{combustor.kelvin - turbineDrop, combustor.bar * pressureRatio};

    // in der idealen düse bleiben die totalwerte gleich
    const Reading nozzle = turbine;
    return {inlet, fan, compressor, combustor, turbine, nozzle};
}

void Engine::advance(double seconds) {
    // 0 bedeutet stillstand, 1 volle drehzahl
    const double acceleration = running ? 0.34 : -0.53;
    spool = std::clamp(spool + seconds * acceleration, 0.0, 1.0);

    // erst ab 34 % drehzahl zünden und nach dem abschalten langsam abkühlen
    double targetHeat = 0;
    if (running && spool > ignitionSpeed) {
        targetHeat = (spool - ignitionSpeed) / (1 - ignitionSpeed);
    }
    const double maxChange = seconds * (running ? 0.51 : 0.23);
    heat += std::clamp(targetHeat - heat, -maxChange, maxChange);

    // der fan läuft später an als der verdichter
    const double fanSpeed = std::clamp((spool - 0.23) * 1.3, 0.0, 1.0);
    streamTime += seconds * speed();
    highAngle += seconds * 1.93 * spool;
    lowAngle += seconds * 1.4 * fanSpeed;
}

// luftstrom und druck steigen am anfang und ende sanfter an
double Engine::speed() const {
    return spool * spool * (3 - 2 * spool);
}

const char* Engine::stage() const {
    if (!running) {
        if (spool > 0 || heat > 0) return "Cooling down";
        return "Ready";
    }
    if (spool < ignitionSpeed) return "Cranking";
    if (spool < 1 || heat < 1) return "Ignition";
    return "Running";
}

Profile Engine::readings() const {
    static const Profile fullPower = designPoint();
    const Reading inlet = fullPower[Inlet];
    const double airflow = speed();
    Profile result{};
    for (int i = 0; i < StationCount; ++i) {
        // vor der zündung erwärmt nur die verdichtung die luft
        const Reading station = fullPower[i];
        const double compressed = i <= Compressor ? station.kelvin : fullPower[Compressor].kelvin;
        const double compressionRise = (compressed - inlet.kelvin) * airflow;
        const double heatChange = (station.kelvin - compressed) * heat;
        result[i].kelvin = inlet.kelvin + compressionRise + heatChange;
        result[i].bar = inlet.bar + (station.bar - inlet.bar) * airflow;
    }
    return result;
}
