#include "flow.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double fullFlow = 200; // kg/s bei voller drehzahl
constexpr double coreShare = 0.1;

double smooth(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

// dieselbe interpolation wie im shader, hier für einen einzelnen punkt
Reading sampleGas(const Profile& air, float x, double height, bool bypass) {
    if (bypass || x < -1.7f) {
        double t = smooth((x + 3.03 - height * 0.13) / 0.81);
        return {air[Inlet].kelvin + t * (air[Fan].kelvin - air[Inlet].kelvin),
                air[Inlet].bar + t * (air[Fan].bar - air[Inlet].bar)};
    }

    if (x < stationX[Compressor]) {
        double t = std::clamp((x + 1.48) / 2.18, 0.0, 1.0);
        t += (height * 0.28 + 0.034 * std::sin(14 * PI * t)) * t * (1 - t);
        return {air[Fan].kelvin + t * (air[Compressor].kelvin - air[Fan].kelvin),
                air[Fan].bar * std::pow(air[Compressor].bar / air[Fan].bar, t)};
    }

    if (x < stationX[Combustor]) {
        double t = (x - stationX[Compressor]) / 0.99;
        double flame = smooth(t + t * (1 - t) * (0.56 - 3.6 * height * height));
        return {air[Compressor].kelvin + flame * (air[Combustor].kelvin - air[Compressor].kelvin),
                air[Compressor].bar + t * (air[Combustor].bar - air[Compressor].bar)};
    }

    if (x >= stationX[Turbine]) return air[Nozzle];
    double t = (x - stationX[Combustor]) / 1.41;
    t += (0.16 - height * 0.2 + 0.032 * std::sin(10 * PI * t)) * t * (1 - t);
    return {air[Combustor].kelvin + t * (air[Turbine].kelvin - air[Combustor].kelvin),
            air[Combustor].bar * std::pow(air[Turbine].bar / air[Combustor].bar, t)};
}

// bis mach 1 steigt der massenstrom. halbieren findet die passende machzahl.
double subsonicMach(double flowPerArea, Reading gas) {
    if (flowPerArea == 0) return 0;
    double factor = gas.bar * 100000 * std::sqrt(1.4 / (287 * gas.kelvin));
    double low = 0;
    double high = 1;
    for (int i = 0; i < 24; ++i) {
        double m = (low + high) / 2;
        double flow = factor * m / std::pow(1 + 0.2 * m * m, 3);
        if (flow < flowPerArea) low = m;
        else high = m;
    }
    return (low + high) / 2;
}
}

// widerstand einer kleinen messfläche quer zur strömung, cw = 1
double loadForce(double dynamicPressure, double areaCm2) {
    if (!std::isfinite(dynamicPressure) || !std::isfinite(areaCm2) || dynamicPressure <= 0 || areaCm2 <= 0)
        return 0;
    return dynamicPressure * (areaCm2 / 10000);
}

Measurement measure(const Engine& engine, Spot spot) {
    Vector3 p = spot.position;
    Ring ring = ductAt(p.x, spot.bypass);
    float radius = p.z == cutDepth ? std::abs(p.y) : std::hypot(p.y, p.z);
    double lane = (radius - ring.inner) / (ring.outer - ring.inner);
    double height = std::clamp(lane, 0.0, 1.0) - 0.5;
    Reading gas = sampleGas(engine.readings(), p.x, height, spot.bypass);

    // vor der aufteilung zählt der gesamte einlass. eine modelleinheit ist ein halber meter.
    double massFlow = fullFlow * engine.speed();
    if (p.x < stationX[Fan]) {
        ring.inner = ductAt(p.x, false).inner;
        ring.outer = ductAt(p.x, true).outer;
    } else {
        massFlow *= spot.bypass ? 1 - coreShare : coreShare;
    }
    double area = PI * 0.25 * (ring.outer * ring.outer - ring.inner * ring.inner);
    double mach = subsonicMach(massFlow / area, gas);

    // aus den totalwerten folgen die lokale schallgeschwindigkeit und der statische druck
    double ratio = 1 + 0.2 * mach * mach;
    double velocity = mach * std::sqrt(1.4 * 287 * gas.kelvin / ratio);
    double staticPressure = gas.bar * 100000 / std::pow(ratio, 3.5);
    double dynamicPressure = 0.7 * staticPressure * mach * mach;
    double force = loadForce(dynamicPressure, 1);
    return {gas.kelvin, gas.bar, velocity, massFlow, mach, dynamicPressure, force};
}

// der staub folgt der luft. die menge allein sagt nichts über den abrieb aus.
DustExposure dustExposure(double concentration, double speed, double minutes) {
    constexpr double density = 1.225; // kg/m³ am einlass
    double air = fullFlow * speed;
    double volume = air / density * minutes * 60;
    double grams = concentration * volume / 1000;
    return {air, volume, grams, grams * coreShare};
}
