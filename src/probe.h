#pragma once

#include "flow.h"
#include <cmath>

// im schnitt trifft der mausstrahl die ebene zwischen den beiden hälften
inline std::optional<Spot> probeRay(Ray ray, const View& view) {
    if (!view.cut) {
        if (view.mode == Mode::Airflow) return std::nullopt;
        return locateCore(ray, view.part);
    }
    if (std::abs(ray.direction.z) < 0.0001f) return std::nullopt;
    float distance = (cutDepth - ray.position.z) / ray.direction.z;
    if (distance < 0) return std::nullopt;
    float x = ray.position.x + distance * ray.direction.x;
    float y = ray.position.y + distance * ray.direction.y;
    return locate(x, y, view.part);
}
