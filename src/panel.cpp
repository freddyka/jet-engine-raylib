#include "panel.h"
#include <raymath.h>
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

constexpr Tab modes[] = {{"Airflow", 30}, {"Total temperature", 118}, {"Total pressure", 289}};
constexpr Tab parts[] = {{"Full engine", 30}, {"Fan", 151},     {"Compressor", 211},
                         {"Combustor", 344},  {"Turbine", 473}, {"Nozzle", 569}};

const char* names[] = {"Inlet", "Fan", "Compressor", "Combustor", "Turbine", "Nozzle"};
const char* explanations[] = {"Outside air enters the fan.",
                              "The fan sends 90% of the air around the core.",
                              "Compression raises both pressure and temperature.",
                              "Burning fuel adds heat and costs a little pressure.",
                              "The gas spins the shafts that drive the fan and compressor.",
                              "The gas speeds up while total pressure and temperature stay constant."};

// unter dem farbfeld braucht das diagramm platz
int tabsY(Mode mode) {
    return GetScreenHeight() - (mode == Mode::Airflow ? 144 : 252);
}

bool clickedTab(const Input& input, Font font, Tab tab, float y) {
    if (!input.pressed) return false;
    float width = MeasureTextEx(font, tab.title, 20, 0.4f).x;
    Rectangle area{tab.x - 8, y, width + 16, row};
    return CheckCollisionPointRec(input.mouse, area);
}

// beim drehen bleibt der zoom fest
Camera3D cameraFor(const View& view, int bottom) {
    constexpr float center[] = {0.01f, -1.93f, -0.44f, 1.2f, 2.4f, 3.58f};
    constexpr float width[] = {8.85f, 5.98f, 3.8f, 3.05f, 3.04f, 3.02f};
    constexpr float height[] = {4.65f, 4.55f, 2.78f, 2.34f, 2.74f, 2.66f};
    int i = view.part;
    bool air = view.mode == Mode::Airflow;
    bool core = !air && !view.cut;
    float modelWidth = air ? width[i] : 9.55f;
    float modelHeight = core ? 2.54f : height[i];
    float scale = std::min(GetScreenWidth() / modelWidth, (bottom - header) / modelHeight);
    float yaw = view.yaw, pitch = view.pitch;
    Vector3 dir{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
    Vector3 right{std::cos(yaw), 0, -std::sin(yaw)};
    Vector3 up = Vector3CrossProduct(dir, right);
    float offset = (header + bottom - GetScreenHeight()) / (2.f * scale);
    if (i == Inlet && !core) offset += 1.57f * std::sin(yaw) * std::sin(pitch);
    Vector3 target = Vector3{center[i], 0, 0} + up * offset;
    return {target + dir * 18.f, target, up, GetScreenHeight() / scale, CAMERA_ORTHOGRAPHIC};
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
        font = LoadFontEx(file.c_str(), 36, nullptr, 0);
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
    float y = tabsY(view.mode);
    for (int i = 0; i < int(std::size(modes)); ++i) {
        if (input.key == KEY_ONE + i || clickedTab(input, font, modes[i], y)) {
            view.mode = static_cast<Mode>(i);
            view.part = Inlet;
            view.cut = true;
            resetCamera();
        }
    }
    for (int i = 0; i < StationCount; ++i) {
        if (input.key == KEY_F1 + i || clickedTab(input, font, parts[i], y + row)) {
            view.part = i;
            view.mode = Mode::Airflow;
            view.cut = true;
            pinned = -1;
            resetCamera();
        }
    }
}

void Panel::drawTabs(Vector2 mouse) {
    int y = tabsY(view.mode);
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
    float x = GetScreenWidth() - 252;
    float y = tabsY(view.mode);
    Rectangle slider{x - 6, y, 172, row};
    if ((input.pressed || input.drag.x != 0) && CheckCollisionPointRec(input.mouse, slider)) {
        // jeder schritt von acht pixeln entspricht fünf prozent
        int step = int(std::round((input.mouse.x - x) / 8));
        view.dust = std::clamp(step, 0, 20) * 5;
        if (view.dust > 0) engine.running = true;
    }
    if (input.key == KEY_MINUS) view.dust = std::max(view.dust - 5, 0);
    if (input.key == KEY_EQUAL) view.dust = std::min(view.dust + 5, 100);

    label("Inlet dust", x - 100, y + 12, 18, ink);
    DrawRectangle(int(x), int(y) + 20, 160, 4, line);
    DrawCircle(int(x + 1.6f * view.dust), int(y) + 22, 7, ink);
    label(TextFormat("%d%%", view.dust), x + 178, y + 12, 18, ink);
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
    if (input.key == KEY_C || (input.pressed && overCut)) {
        view.cut = !view.cut;
        resetCamera();
    }
    if (input.key == KEY_HOME || (input.pressed && overReset)) resetCamera();
    selectTab(input);

    DrawRectangleRec(start, overStart ? Color{255, 135, 77, 255} : accent);
    if (engine.running)
        DrawRectangle(margin + 24, 36, 12, 12, ink);
    else
        DrawTriangle({margin + 24, 34}, {margin + 24, 50}, {margin + 37, 42}, ink);
    label(engine.running ? "Stop" : "Start", margin + 70, 31, 20, ink, true);

    Color text = view.cut && !overCut ? WHITE : ink;
    Color background = view.cut ? ink : paper;
    DrawRectangleRec(cut, overCut ? hover : background);
    DrawRectangleLinesEx(cut, 1, ink);
    DrawCircleLines(int(cut.x) + 21, 42, 9, text);
    DrawLineEx({cut.x + 21, 33}, {cut.x + 21, 51}, 2, text);
    DrawLineEx({cut.x + 13, 37}, {cut.x + 21, 45}, 2, text);
    const char* title = view.cut || view.mode == Mode::Airflow ? "Cutaway" : "Core";
    label(title, cut.x + 68, 31, 18, text, true);

    if (overReset) DrawRectangleRec(reset, hover);
    DrawRing({width - 52, 42}, 8, 10, -90, 205, 28, ink);
    DrawTriangle({width - 55, 32}, {width - 47, 38}, {width - 47, 26}, ink);

    // nach dem wechsel der ansicht können die reiter höher liegen
    drawTabs(input.mouse);
    if (view.mode == Mode::Airflow && view.part == Inlet) {
        dustSlider(input);
    }
}

void Panel::legend() {
    bool compact = GetScreenHeight() < 740;
    int y = compact ? GetScreenHeight() - 140 : tabsY(view.mode) - 48;
    int left = compact ? GetScreenWidth() / 2 + 120 : margin;
    int start = compact ? left + 14 : 246;
    bool temp = view.mode == Mode::Temperature;
    label(temp ? "Total temperature (K)" : "Total pressure (bar)", left, y, 19, ink);
    if (compact)
        y += 24;
    else
        label(view.cut ? "Core and bypass" : "Core", margin, y + 23, 16, muted);
    int segment = (GetScreenWidth() - margin - start - 18) / 7;
    for (int i = 0; i <= 7; ++i) {
        int value = temp ? 200 * (i + 1) : i * 4;
        int x = start + i * segment;
        if (i < 7)
            DrawRectangleGradientH(x, y + 3, segment, 10, fieldColor(view.mode, value),
                                   fieldColor(view.mode, value + (temp ? 200 : 4)));
        label(TextFormat("%d", value), x, y + 18, 16, muted, true);
    }
}

void Panel::chart(const Profile& values, int selected) {
    bool temp = view.mode == Mode::Temperature;
    int y = GetScreenHeight() - 140;
    int end = GetScreenWidth() / 2;
    int width = end - 148;
    for (int i = 0; i <= 2; ++i)
        DrawLine(148 + i * width / 2, y, 148 + i * width / 2, y + 125, line);
    for (int i = 0; i < StationCount; ++i) {
        double value = temp ? values[i].kelvin : values[i].bar;
        int length = int(width * value / (temp ? 1600 : 30));
        int top = y + 21 * i;
        if (i == selected) DrawRectangle(margin - 5, top, 4, 20, accent);
        label(names[i], margin + 4, top + 1, 17, ink);
        DrawRectangle(148, top + 5, length, 11, fieldColor(view.mode, value));
        label(temp ? TextFormat("%.0f K", value) : TextFormat("%.2f bar", value), end + 14, top + 1, 17, ink);
    }
    float right = end + 120;
    if (GetScreenHeight() < 740) {
        label(temp ? "The hottest gas leaves the combustor." : "Pressure peaks after compression.", right,
              y + 78, 17, ink);
        label("Values between probes are interpolated.", right, y + 103, 16, muted);
        return;
    }
    label(temp ? "Combustor exit" : "Compressor exit", right, y + 9, 21, ink);
    label(temp ? "Gas temperature peaks here at full speed." : "Total pressure peaks here at full speed.",
          right, y + 38, 17, ink);
    label(temp ? "The gas then cools as it drives the turbine."
               : "A little pressure is lost in the combustor.",
          right, y + 60, 17, ink);
    label("Values between probes are interpolated.", right, y + 94, 16, muted);
}

void Panel::stations(const Input& input, const Camera3D& camera) {
    if (view.part != Inlet) {
        label(explanations[view.part], margin, GetScreenHeight() - 39, 18, ink);
        return;
    }
    auto values = engine.readings();
    bool air = view.mode == Mode::Airflow;
    // von vorne verdeckt der fan die hinteren messstellen
    bool visible = view.cut || (!air && std::abs(std::cos(view.yaw)) > 0.35f);
    int hovered = -1;
    std::array<Vector2, StationCount> points{};
    for (int i = 0; i < StationCount; ++i) {
        points[i] = GetWorldToScreen(probePosition(i, view.cut), camera);
        Rectangle bar{margin, GetScreenHeight() - 140.f + i * 21, GetScreenWidth() / 2.f + 60, 21};
        bool clickedBar = !air && input.pressed && CheckCollisionPointRec(input.mouse, bar);
        bool overProbe = visible && CheckCollisionPointCircle(input.mouse, points[i], 15);
        if (clickedBar || overProbe) hovered = i;
    }
    if (input.pressed && hovered >= 0) pinned = pinned == hovered ? -1 : hovered;
    if (input.key == KEY_TAB) pinned = (pinned + 1) % StationCount;
    if (input.key == KEY_BACKSPACE) pinned = -1;
    int selected = hovered >= 0 ? hovered : pinned;

    if (air) {
        label(selected >= 0 ? explanations[selected] : "10% core    /    90% bypass", margin,
              GetScreenHeight() - 39, 18, ink);
        const char* hint =
            visible ? "Drag to rotate. Click a probe to pin it." : "Open the cutaway to see the probes.";
        label(hint, GetScreenWidth() - 320, GetScreenHeight() - 39, 17, muted);
    } else {
        chart(values, selected);
    }
    if (!visible) return;
    for (int i = 0; i < StationCount; ++i) {
        DrawCircleV(points[i], 8, ink);
        DrawCircleV(points[i], 7, WHITE);
        DrawCircleV(points[i], 5, i == selected ? accent : ink);
    }
    if (selected < 0) return;
    auto point = points[selected];
    auto reading = values[selected];
    float x = std::clamp(point.x, 106.f, GetScreenWidth() - 106.f);
    float y = point.y + (selected % 2 ? -50.f : 50.f);
    DrawRectangle(int(x) - 86, int(y) - 27, 172, 54, ink);
    label(names[selected], x, y - 22, 17, WHITE, true);
    label(TextFormat("%.0f K  /  %.2f bar", reading.kelvin, reading.bar), x, y, 18, WHITE, true);
}

void Panel::rotateCamera(const Input& input, int bottom) {
    bool overModel = input.mouse.y > header && input.mouse.y < bottom;
    if (!input.pressed && overModel) {
        view.yaw -= input.drag.x * 0.009f;
        view.pitch += input.drag.y * 0.006f;
    }
    if (input.key == KEY_LEFT) view.yaw -= 0.19f;
    if (input.key == KEY_RIGHT) view.yaw += 0.19f;
    if (input.key == KEY_UP) view.pitch += 0.1f;
    if (input.key == KEY_DOWN) view.pitch -= 0.1f;
    // im schnitt soll das innere des triebwerks sichtbar bleiben
    view.pitch = std::clamp(view.pitch, -0.265f, 0.265f);
    if (view.cut) view.yaw = std::clamp(view.yaw, -1.23f, 1.23f);
}

void Panel::frame(Input input, float seconds) {
    ClearBackground(paper);
    Mode previousMode = view.mode;
    toolbar(input);
    // ein klick auf den reiter darf keinen balken darunter treffen
    if (view.mode != previousMode) input.pressed = false;

    // nach einer pause höchstens eine zehntelsekunde nachholen
    engine.advance(std::clamp(seconds, 0.f, 0.1f));
    label(engine.stage(), margin + 131, 31, 19, ink);
    label(TextFormat("Spool  %.0f%%", 100 * engine.spool), margin + 250, 32, 18, muted);

    int bottom = tabsY(view.mode);
    if (view.mode != Mode::Airflow) {
        legend();
        if (GetScreenHeight() >= 740) bottom -= 52;
    }

    rotateCamera(input, bottom);
    Camera3D camera = cameraFor(view, bottom);
    BeginScissorMode(0, header, GetScreenWidth(), bottom - header);
    BeginMode3D(camera);
    model.draw(engine, view, camera);
    EndMode3D();
    EndScissorMode();
    stations(input, camera);
}
