#include "panel.h"
#include "camera.h"
#include "probe.h"
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <string>

namespace {
constexpr Color paper{237, 240, 237, 255};
constexpr Color line{182, 196, 202, 255};
constexpr Color ink{23, 47, 71, 255};
constexpr Color muted{63, 83, 107, 255};
constexpr Color accent{255, 112, 42, 255};
constexpr Color hover{201, 220, 229, 255};
constexpr int header = 66;
constexpr int margin = 30;
constexpr int row = 44;

struct Tab {
    const char* title;
    float x;
};

constexpr Tab modes[] = {{"Airflow", 30}, {"Total temperature", 118}, {"Total pressure", 289}, {"Forces", 438}};
constexpr Tab parts[] = {{"Full engine", 30}, {"Fan", 151},     {"Compressor", 211},
                         {"Combustor", 344},  {"Turbine", 473}, {"Nozzle", 569}};

const char* names[] = {"Inlet", "Fan", "Compressor", "Combustor", "Turbine", "Nozzle"};
const char* explanations[] = {"Outside air enters the fan.",
                              "The fan sends most of the air around the core.",
                              "Compression raises pressure and temperature.",
                              "Burning fuel adds heat and costs a little pressure.",
                              "The gas drives the turbine and both shafts.",
                              "The nozzle speeds up the exhaust gas."};

int tabsY() {
    return GetScreenHeight() - 252;
}

bool visibleInPart(int station, int part) {
    return part == Inlet || part == station || (part == Fan && station == Inlet);
}

bool inBypass(Spot spot) {
    return spot.bypass && spot.position.x >= stationX[Fan];
}

Rectangle chartRow(int i) {
    return {margin, GetScreenHeight() - 132.f + i * 20, GetScreenWidth() / 2.f - margin, 20};
}

Rectangle unpinButton() {
    return {GetScreenWidth() - 114.f, GetScreenHeight() - 152.f, 84, 32};
}

bool clickedTab(const Input& input, Font font, Tab tab, float y) {
    if (!input.pressed) return false;
    float width = MeasureTextEx(font, tab.title, 20, 0.4f).x;
    Rectangle area{tab.x - 8, y, width + 16, row};
    return CheckCollisionPointRec(input.mouse, area);
}

}

bool saveFrame(const char* path) {
    // doppelte skalierung vermeiden
    rlDrawRenderBatchActive();
    int w = GetRenderWidth(), h = GetRenderHeight();
    Image image{rlReadScreenPixels(w, h), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    bool saved = ExportImage(image, path);
    UnloadImage(image);
    return saved;
}

Panel::Panel() {
    font = GetFontDefault();
#ifdef _WIN32
    const char* windows = std::getenv("WINDIR");
    if (!windows) return;
    std::string file = std::string(windows) + "/Fonts/seguisb.ttf";
#elif defined(__APPLE__)
    std::string file = "/System/Library/Fonts/Supplemental/Arial.ttf";
#else
    std::string file = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
    if (FileExists(file.c_str())) {
        // neben ascii brauchen die einheiten noch die hochzahlen 2 und 3
        int glyphs[97];
        for (int i = 0; i < 95; ++i) glyphs[i] = 32 + i;
        glyphs[95] = 178;
        glyphs[96] = 179;
        font = LoadFontEx(file.c_str(), 36, glyphs, 97);
        SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    }
}

Panel::~Panel() {
    if (font.texture.id != GetFontDefault().texture.id) UnloadFont(font);
}

void Panel::label(const char* text, float x, float y, float size, Color color, bool center) {
    if (center) x -= MeasureTextEx(font, text, size, 0.4f).x / 2;
    DrawTextEx(font, text, {std::round(x), std::round(y)}, size, 0.4f, color);
}

void Panel::drawTab(const char* title, float x, float y, bool active, Vector2 mouse) {
    int width = int(MeasureTextEx(font, title, 20, 0.4f).x);
    bool over = CheckCollisionPointRec(mouse, {x - 8, y, float(width + 16), row});
    label(title, x, y + 11, 20, over ? Color{7, 91, 144, 255} : ink);
    if (active) DrawRectangle(int(x), int(y) + row - 3, width, 3, {212, 80, 11, 255});
}

void Panel::resetCamera() {
    view.yaw = view.mode == Mode::Airflow ? -0.42f : -0.25f;
    view.pitch = view.mode == Mode::Airflow ? 0.105f : 0.095f;
}

void Panel::selectTab(const Input& input) {
    float y = tabsY();
    for (int i = 0; i < int(std::size(modes)); ++i) {
        if (input.key == KEY_ONE + i || clickedTab(input, font, modes[i], y)) {
            view.mode = static_cast<Mode>(i);
            if (!view.cut) pinned.reset();
            if (view.mode == Mode::Forces) view.cut = true;
        }
    }
    for (int i = 0; i < StationCount; ++i) {
        if (input.key == KEY_F1 + i || clickedTab(input, font, parts[i], y + row)) {
            view.part = i;
            view.cut = true;
            pinned.reset();
            resetCamera();
        }
    }
}

void Panel::drawTabs(Vector2 mouse) {
    int y = tabsY();
    for (int i = 0; i < 3; ++i) {
        int lineY = y + i * row;
        DrawLine(margin, lineY, GetScreenWidth() - margin, lineY, line);
    }
    for (int i = 0; i < int(std::size(modes)); ++i) {
        drawTab(modes[i].title, modes[i].x, y, int(view.mode) == i, mouse);
    }
    for (int i = 0; i < StationCount; ++i) {
        drawTab(parts[i].title, parts[i].x, y + row, view.part == i, mouse);
    }
}

void Panel::dustSlider(const Input& input) {
    float x = GetScreenWidth() - 292;
    float y = tabsY();
    Rectangle slider{x - 9, y, 178, row};
    if (input.pressed) movingSlider = CheckCollisionPointRec(input.mouse, slider);
    if (movingSlider) {
        // jeder schritt von acht pixeln entspricht fünf mg pro kubikmeter
        int step = int(std::round((input.mouse.x - x) / 8));
        view.dust = std::clamp(step, 0, 20) * 5;
    }
    if (input.key == KEY_MINUS) view.dust = std::max(view.dust - 5, 0);
    if (input.key == KEY_EQUAL) view.dust = std::min(view.dust + 5, 100);
    if (view.dust > 0 && (movingSlider || input.key == KEY_EQUAL)) engine.running = true;
    if (input.released) movingSlider = false;

    label("Inlet dust", x - 93, y + 12, 18, ink);
    DrawRectangle(int(x), int(y) + 20, 160, 4, line);
    DrawRectangle(int(x), int(y) + 20, int(1.6f * view.dust), 4, accent);
    DrawCircle(int(x + 1.6f * view.dust), int(y) + 22, 7, ink);
    label(TextFormat(u8"%d mg/m\u00b3", view.dust), x + 175, y + 12, 18, ink);

    if (view.dust > 0) {
        auto dust = dustExposure(view.dust, engine.speed(), 10);
        label(TextFormat("%.1f g through core in 10 min", dust.coreGrams), x - 20, y + 48, 17, ink);
        label("Dust can erode compressor blades.", x - 20, y + 67, 16, muted);
    }
}

void Panel::toolbar(const Input& input) {
    float width = GetScreenWidth();
    Rectangle start{margin, 20, 116, 44};
    Rectangle cut{width - 194, 20, 112, 44};
    Rectangle reset{width - 74, 20, 44, 44};
    bool overStart = CheckCollisionPointRec(input.mouse, start);
    bool overCut = CheckCollisionPointRec(input.mouse, cut);
    bool overReset = CheckCollisionPointRec(input.mouse, reset);

    if (input.key == KEY_SPACE || (input.pressed && overStart)) {
        engine.running = !engine.running;
    }
    if (view.mode != Mode::Forces && (input.key == KEY_C || (input.pressed && overCut))) {
        view.cut = !view.cut;
        pinned.reset();
        resetCamera();
    }
    if (input.key == KEY_HOME || (input.pressed && overReset)) {
        pinned.reset();
        resetCamera();
    }
    selectTab(input);

    DrawRectangleRec(start, overStart ? Color{255, 135, 77, 255} : accent);
    if (engine.running)
        DrawRectangle(margin + 24, 36, 12, 12, ink);
    else
        DrawTriangle({margin + 24, 34}, {margin + 24, 50}, {margin + 37, 42}, ink);
    label(engine.running ? "Stop" : "Start", margin + 70, 31, 20, ink, true);

    if (view.mode != Mode::Forces) {
        Color text = view.cut && !overCut ? WHITE : ink;
        Color background = view.cut ? ink : paper;
        DrawRectangleRec(cut, overCut ? hover : background);
        DrawRectangleLinesEx(cut, 1, ink);
        DrawCircleLines(int(cut.x) + 21, 42, 9, text);
        DrawLineEx({cut.x + 21, 33}, {cut.x + 21, 51}, 2, text);
        DrawLineEx({cut.x + 13, 37}, {cut.x + 21, 45}, 2, text);
        const char* title = view.cut || view.mode == Mode::Airflow ? "Cutaway" : "Core";
        label(title, cut.x + 68, 31, 18, text, true);
    } else {
        label("Click in the flow to pin the probe.", width - 346, 32, 18, muted);
    }

    if (overReset) DrawRectangleRec(reset, hover);
    DrawRing({width - 52, 42}, 8, 10, -90, 205, 28, ink);
    DrawTriangle({width - 55, 32}, {width - 47, 38}, {width - 47, 26}, ink);

    drawTabs(input.mouse);
    dustSlider(input);
}

void Panel::legend() {
    bool compact = GetScreenHeight() < 740;
    int y = compact ? 14 : tabsY() - 48;
    int left = compact ? 406 : margin;
    int start = compact ? left + 14 : 246;
    int end = compact ? GetScreenWidth() - 228 : GetScreenWidth() - margin - 18;
    bool temp = view.mode == Mode::Temperature;
    label(temp ? "Total temperature (K)" : "Total pressure (bar)", left, y, 19, ink);
    if (compact)
        y += 20;
    else
        label(view.cut && view.part <= Fan ? "Core and bypass" : "Core", margin, y + 23, 16, muted);
    int segment = (end - start) / 7;
    for (int i = 0; i <= 7; ++i) {
        int value = temp ? 200 * (i + 1) : i * 4;
        int x = start + i * segment;
        if (i < 7)
            DrawRectangleGradientH(x, y + 3, segment, 10, fieldColor(view.mode, value),
                                   fieldColor(view.mode, value + (temp ? 200 : 4)));
        label(TextFormat("%d", value), x, y + 18, 16, muted, true);
    }
}

void Panel::airflow(Spot spot) {
    int y = GetScreenHeight() - 148;
    int width = GetScreenWidth() / 2 - 2 * margin;
    label("Air split at the fan", margin, y, 20, ink);
    DrawRectangle(margin, y + 34, width, 9, {36, 152, 205, 255});
    DrawRectangle(margin, y + 34, width / 10, 9, accent);
    label("10% core", margin, y + 48, 17, ink);
    label("90% bypass", margin + width / 2, y + 48, 17, ink, true);
    const char* text = inBypass(spot) ? "This air flows around the hot core." : explanations[spot.part];
    label(text, margin, y + 79, 17, ink);
    label(view.cut ? "Drag to rotate. Click in the airflow to pin a reading."
                   : "Open the cutaway to probe the airflow.", margin, y + 105, 16, muted);
}

void Panel::forcePanel(const Input& input, double dynamicPressure) {
    float y = GetScreenHeight() - 148.f;
    label("Probe area (A)", margin, y + 6, 19, ink);
    constexpr int areas[] = {1, 5, 10};
    Rectangle buttons[] = {{174, y, 76, 34}, {256, y, 76, 34}, {338, y, 76, 34}};
    for (int i = 0; i < 3; ++i) {
        if (input.key == KEY_A && areaCm2 == areas[i]) {
            areaCm2 = areas[(i + 1) % 3];
            break;
        }
        if (input.pressed && CheckCollisionPointRec(input.mouse, buttons[i])) areaCm2 = areas[i];
    }
    for (int i = 0; i < 3; ++i) {
        Rectangle box = buttons[i];
        bool selected = areas[i] == areaCm2;
        Color background = CheckCollisionPointRec(input.mouse, box) ? hover : paper;
        DrawRectangleRec(box, selected ? ink : background);
        DrawRectangleLinesEx(box, 1, ink);
        label(TextFormat(u8"%d cm\u00b2", areas[i]), box.x + 38, y + 7, 18, selected ? WHITE : ink, true);
    }

    double force = loadForce(dynamicPressure, areaCm2);
    y += 52;
    DrawLineEx({margin + 6, y + 10}, {margin + 32, y + 10}, 4, holdingColor);
    DrawTriangle({margin, y + 10}, {margin + 11, y + 17}, {margin + 11, y + 3}, holdingColor);
    label(TextFormat("Hold  %.3f N", force), margin + 42, y, 18, ink);
    DrawLineEx({margin + 208, y + 10}, {margin + 233, y + 10}, 4, dragColor);
    DrawTriangle({margin + 240, y + 10}, {margin + 229, y + 3}, {margin + 229, y + 17}, dragColor);
    label(TextFormat("Drag  %.3f N", force), margin + 250, y, 18, ink);
    label("The support balances the drag on the probe.", margin, y + 31, 17, ink);
    label("Drag = dynamic pressure x area (Cd = 1).", margin, y + 54, 16, muted);
}

void Panel::chart(const Profile& values, int selected) {
    bool temp = view.mode == Mode::Temperature;
    int y = int(chartRow(0).y);
    int end = GetScreenWidth() / 2 - 98;
    int width = end - 148;
    label("Inlet and component exits", margin + 4, y - 25, 16, muted);
    for (int i = 0; i <= 2; ++i)
        DrawLine(148 + i * width / 2, y, 148 + i * width / 2, y + 119, line);
    for (int i = 0; i < StationCount; ++i) {
        double value = temp ? values[i].kelvin : values[i].bar;
        int length = int(width * value / (temp ? 1600 : 30));
        int top = int(chartRow(i).y);
        if (i == selected) DrawRectangle(margin - 5, top, 4, 20, accent);
        Color color = visibleInPart(i, view.part) ? ink : muted;
        label(names[i], margin + 4, top + 1, 17, color);
        DrawRectangle(148, top + 5, length, 11, fieldColor(view.mode, value));
        label(temp ? TextFormat("%.0f K", value) : TextFormat("%.2f bar", value), end + 14, top + 1, 17, color);
    }
}

void Panel::meter(Spot spot, Measurement reading, Vector2 mouse) {
    int left = GetScreenWidth() / 2 + 20;
    int step = (GetScreenWidth() - left - 12) / 3;
    int y = GetScreenHeight() - 148;
    bool bypass = inBypass(spot);
    bool exit = spot.part != Inlet && spot.position.x == stationX[spot.part];
    const char* name = bypass ? "Bypass" : names[spot.part];
    label(exit && !bypass ? TextFormat("%s exit", name) : name, left, y, 21, ink);
    if (pinned) {
        Rectangle area = unpinButton();
        if (CheckCollisionPointRec(mouse, area)) DrawRectangleRec(area, hover);
        DrawRectangleLinesEx(area, 1, line);
        label("Unpin", area.x + area.width / 2, y + 2, 17, ink, true);
    } else {
        label("Model estimate", GetScreenWidth() - 145, y + 3, 16, muted);
    }

    auto value = [&](int col, int line, const char* title, const char* text) {
        int x = left + col * step;
        int top = y + 30 + line * 53;
        label(title, x, top, 16, muted);
        label(text, x, top + 18, 21, ink);
    };
    value(0, 0, "Total temperature", TextFormat("%.0f K", reading.kelvin));
    value(1, 0, "Total pressure", TextFormat("%.2f bar", reading.bar));
    value(2, 0, "Speed", TextFormat("%.0f m/s", reading.velocity));
    value(0, 1, "Mass flow", TextFormat("%.1f kg/s", reading.massFlow));
    value(1, 1, "Dynamic pressure", TextFormat("%.2f kPa", reading.dynamicPressure / 1000));
    if (view.mode == Mode::Forces)
        value(2, 1, "Net probe force", "0 N");
    else
        value(2, 1, u8"Ref. force on 1 cm\u00b2", TextFormat("%.2f N", reading.force));
}

// je nach blickwinkel würde eine feste textposition andere messpunkte verdecken
void Panel::readout(Vector2 point, Measurement reading, const std::array<Vector2, StationCount>& points, int bottom) {
    float x = std::clamp(point.x, 90.f, GetScreenWidth() - 90.f);
    float y = point.y + (point.y < (header + bottom) / 2 ? 18 : -52);
    Rectangle boxes[] = {{x - 78, y, 156, 34},
                         {point.x + 18, point.y - 17, 156, 34},
                         {point.x - 174, point.y - 17, 156, 34}};
    for (Rectangle box : boxes) {
        if (box.x < 0 || box.x + box.width > GetScreenWidth()) continue;
        if (box.y < header || box.y + box.height > bottom) continue;
        bool covered = false;
        for (Vector2 p : points) {
            if (CheckCollisionCircleRec(p, 11, box)) covered = true;
        }
        if (covered) continue;
        DrawRectangleRec(box, ink);
        const char* text = TextFormat("%.0f K  /  %.2f bar", reading.kelvin, reading.bar);
        label(text, box.x + box.width / 2, box.y + 7, 18, WHITE, true);
        break;
    }
}

// ein klick auf den balken misst am austritt, ein klick ins modell am mauszeiger
void Panel::stations(const Input& input, const Camera3D& camera, int bottom) {
    bool forces = view.mode == Mode::Forces;
    bool hasChart = view.mode == Mode::Temperature || view.mode == Mode::Pressure;
    bool overModel = input.mouse.y > header && input.mouse.y < bottom;
    std::optional<Spot> hovered;
    if (overModel && !dragging) {
        hovered = probeRay(GetScreenToWorldRay(input.mouse, camera), view);
    }
    std::array<Vector2, StationCount> points{};
    for (int i = 0; i < StationCount; ++i) {
        if (!visibleInPart(i, view.part)) continue;
        if (view.cut) {
            Spot spot = marker(i);
            Vector2 point = GetWorldToScreen(spot.position, camera);
            points[i] = point;
            DrawCircleV(point, 8, ink);
            DrawCircleV(point, 7, WHITE);
            DrawCircleV(point, 5, ink);
            if (!dragging && CheckCollisionPointCircle(input.mouse, point, 12)) hovered = spot;
        }
        if (hasChart && CheckCollisionPointRec(input.mouse, chartRow(i))) hovered = exitProbe(i, view.cut);
    }

    bool clicked = overModel ? input.released && pressPoint && !dragging : input.pressed;
    if (clicked && hovered) {
        if (pinned && Vector3Distance(pinned->position, hovered->position) < 0.001f)
            pinned.reset();
        else
            pinned = hovered;
    }
    if (input.released) {
        pressPoint.reset();
        dragging = false;
    }
    if (input.key == KEY_TAB && view.cut) {
        int i = pinned ? pinned->part : -1;
        do {
            i = (i + 1) % StationCount;
        } while (!visibleInPart(i, view.part));
        pinned = marker(i);
    }
    if (input.key == KEY_BACKSPACE || (input.pressed && CheckCollisionPointRec(input.mouse, unpinButton()))) {
        pinned.reset();
    }

    // am verdichter haben beide kraftpfeile platz
    int start = forces && view.part == Inlet ? Compressor : view.part;
    Spot active = pinned ? *pinned : hovered.value_or(marker(start));
    Measurement reading = measure(engine, active);
    if (forces) {
        forcePanel(input, reading.dynamicPressure);
        drawForces(camera, active, loadForce(reading.dynamicPressure, areaCm2), header, bottom);
    } else if (hasChart) {
        chart(engine.readings(), inBypass(active) ? -1 : active.part);
    } else {
        airflow(active);
    }
    if (view.cut && (pinned || hovered || forces)) {
        auto point = GetWorldToScreen(active.position, camera);
        DrawCircleV(point, 9, ink);
        DrawCircleV(point, 7, WHITE);
        DrawCircleV(point, 5, accent);
        if (!forces) readout(point, reading, points, bottom);
    }
    meter(active, reading, input.mouse);
}

void Panel::rotateCamera(const Input& input, int bottom) {
    bool overModel = input.mouse.y > header && input.mouse.y < bottom;
    if (input.pressed && overModel) pressPoint = input.mouse;
    if (pressPoint && Vector2Distance(input.mouse, *pressPoint) > 4) dragging = true;
    if (dragging && overModel) {
        view.yaw -= input.drag.x * 0.009f;
        view.pitch += input.drag.y * 0.006f;
    }
    if (input.key == KEY_LEFT) view.yaw -= 0.19f;
    if (input.key == KEY_RIGHT) view.yaw += 0.19f;
    if (input.key == KEY_UP) view.pitch += 0.1f;
    if (input.key == KEY_DOWN) view.pitch -= 0.1f;
    // im schnitt soll das innere des triebwerks sichtbar bleiben
    view.pitch = std::clamp(view.pitch, -0.265f, 0.265f);
    if (view.cut) view.yaw = std::clamp(view.yaw, -1.18f, 1.18f);
}

void Panel::frame(Input input, float seconds) {
    ClearBackground(paper);
    toolbar(input);

    // nach einer pause höchstens eine zehntelsekunde nachholen
    engine.advance(std::clamp(seconds, 0.f, 0.1f));
    label(engine.stage(), margin + 131, 31, 19, ink);
    label(TextFormat("Spool  %.0f%%", 100 * engine.spool), margin + 250, 32, 18, muted);

    int bottom = tabsY();
    if (view.mode == Mode::Temperature || view.mode == Mode::Pressure) {
        legend();
        if (GetScreenHeight() >= 740) bottom -= 52;
    }

    rotateCamera(input, bottom);
    Camera3D camera = cameraFor(view, header, bottom);
    BeginScissorMode(0, header, GetScreenWidth(), bottom - header);
    BeginMode3D(camera);
    model.draw(engine, view, camera);
    EndMode3D();
    EndScissorMode();
    stations(input, camera, bottom);
}
