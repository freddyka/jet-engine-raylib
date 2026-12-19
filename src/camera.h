#pragma once

#include "engine.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>

// jedes bauteil hat einen festen bildausschnitt, auch beim drehen
inline Camera3D cameraFor(const View& view, int top, int bottom) {
    constexpr float center[] = {0.01f, -1.93f, -0.44f, 1.2f, 2.4f, 3.58f};
    constexpr float width[] = {8.85f, 5.98f, 3.8f, 3.05f, 3.04f, 3.02f};
    constexpr float height[] = {4.65f, 4.55f, 2.78f, 2.34f, 2.74f, 2.66f};
    int i = view.part;
    bool field = view.mode != Mode::Airflow;
    bool core = field && !view.cut;
    float modelWidth = field && i == Inlet ? 9.55f : width[i];
    float modelHeight = core ? 2.54f : height[i];
    float scale = std::min(GetScreenWidth() / modelWidth, (bottom - top) / modelHeight);

    float yaw = view.yaw, pitch = view.pitch;
    Vector3 dir{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
    Vector3 right{std::cos(yaw), 0, -std::sin(yaw)};
    Vector3 up = Vector3CrossProduct(dir, right);
    float offset = (top + bottom - GetScreenHeight()) / (2.f * scale);
    if (i == Inlet && !core) offset += 1.57f * std::sin(yaw) * std::sin(pitch);
    Vector3 target = Vector3{center[i], 0, 0} + up * offset;
    return {target + dir * 18.f, target, up, GetScreenHeight() / scale, CAMERA_ORTHOGRAPHIC};
}
