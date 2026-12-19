#include "panel.h"
#include "camera.h"
#include <cstdlib>
#include <string>

void check(bool ok, const char* message) {
    if (!ok) {
        TraceLog(LOG_ERROR, "%s", message);
        std::exit(1);
    }
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIDDEN);
    InitWindow(1280, 800, "Panel test");
    check(IsWindowReady(), "Cannot create a window");
    {
        Panel panel;
        auto frame = [&](Input input, const char* file = nullptr) {
            BeginDrawing();
            panel.frame(input, 1.f / 60);
            if (file) check(saveFrame(file), "Cannot save frame");
            EndDrawing();
        };
        auto click = [&](Vector2 point) {
            frame({point, {}, true});
            frame({point, {}, false, 0, true});
        };
        auto key = [&](int code) { frame({{}, {}, false, code}); };

        frame({}, "ready.png");
        click({88, 40});
        check(panel.engine.running, "Start button");
        for (int i = 0; i < 240; ++i) panel.engine.advance(1. / 60);
        frame({}, "air.png");
        click({190, 570});
        check(panel.view.mode == Mode::Temperature && !panel.pinned, "Temperature button");
        frame({}, "temperature.png");

        // das diagramm misst am austritt, der punkt mitten im bauteil
        click({340, 738});
        check(panel.pinned && panel.pinned->position.x == stationX[Combustor], "Combustor exit");
        frame({}, "pinned.png");
        click({340, 738});
        check(!panel.pinned, "Unpin combustor");
        auto camera = cameraFor(panel.view, 66, 496);
        auto burner = GetWorldToScreen(marker(Combustor).position, camera);
        frame({burner}, "hover.png");
        check(!panel.pinned, "Hover does not pin");
        click(burner);
        check(panel.pinned && panel.pinned->part == Combustor, "Probe on the burner");
        click({352, 570});
        check(panel.view.mode == Mode::Pressure && panel.pinned, "Keep probe in pressure view");
        frame({}, "pressure.png");
        click({1210, 665});
        check(!panel.pinned, "Unpin button");

        // auch nach einer drehung muss der sichtbare punkt anklickbar sein
        frame({burner, {}, true});
        frame({{90, 260}, {-700, 20}});
        frame({{90, 260}, {}, false, 0, true});
        check(panel.view.yaw == 1.18f && !panel.pinned, "Dragging does not pin a probe");
        camera = cameraFor(panel.view, 66, 496);
        click(GetWorldToScreen(marker(Turbine).position, camera));
        check(panel.pinned && panel.pinned->part == Turbine, "Rotated turbine");
        frame({}, "rotated.png");
        for (int i = 0; i < 15; ++i) key(KEY_LEFT);
        check(panel.view.yaw == -1.18f, "Left cutaway limit");
        frame({}, "rotated-left.png");
        key(KEY_HOME);
        check(!panel.pinned, "Reset clears the probe");

        // eine freie messung neben den festen marken
        camera = cameraFor(panel.view, 66, 496);
        auto bypass = GetWorldToScreen({-0.8f, 1.2f, cutDepth}, camera);
        click(bypass);
        check(panel.pinned && panel.pinned->bypass, "Bypass picking");
        frame({}, "bypass.png");
        click({1136, 40});
        check(!panel.view.cut && !panel.pinned, "Closing the cutaway clears the probe");
        click({640, 280});
        check(panel.pinned && panel.pinned->position.z > cutDepth, "Core surface");
        frame({}, "core.png");
        key(KEY_ONE);
        click({640, 280});
        check(!panel.pinned, "Closed casing hides the probes");
        frame({}, "closed.png");

        const float parts[] = {70, 166, 263, 390, 500, 600};
        for (int i = 0; i < StationCount; ++i) {
            click({parts[i], 614});
            check(panel.view.part == i && panel.view.cut, "Part selector");
            check(!panel.pinned, "Changing parts clears the probe");
            std::string file = "part" + std::to_string(i);
            frame({}, (file + "-air.png").c_str());
            key(KEY_TWO);
            camera = cameraFor(panel.view, 66, 496);
            click(GetWorldToScreen(marker(i).position, camera));
            check(panel.pinned && panel.pinned->part == i, "Part probe");
            frame({}, (file + "-heat.png").c_str());
            key(KEY_THREE);
            check(panel.view.part == i && panel.pinned, "Keep component and pin");
            frame({}, (file + "-pressure.png").c_str());
            key(KEY_ONE);
        }

        key(KEY_TAB);
        check(panel.pinned && panel.pinned->part == Nozzle, "Tab stays on selected component");
        key(KEY_BACKSPACE);
        check(!panel.pinned, "Keyboard unpin");
        key(KEY_F1);
        click({1068, 570});
        check(panel.view.dust == 50, "Dust concentration");
        frame({}, "dust.png");
        click({88, 40});
        check(!panel.engine.running, "Stop button");

        SetWindowSize(960, 620);
        frame({}, "small.png");
        click({822, 390});
        check(panel.view.dust == 95 && panel.engine.running, "Slider starts the engine");
        key(KEY_EQUAL);
        check(panel.view.dust == 100, "Keyboard increases concentration");
        key(KEY_TWO);
        frame({}, "small-heat.png");
        click({352, 390});
        check(panel.view.mode == Mode::Pressure, "Small pressure tab");
        click({395, 434});
        check(panel.view.part == Combustor && panel.view.mode == Mode::Pressure, "Keep mode on part change");
        frame({}, "small-pressure.png");

        // bei kleinem fenster müssen auch die äußersten drehwinkel funktionieren
        key(KEY_F1);
        for (int i = 0; i < 10; ++i) key(KEY_RIGHT);
        for (int i = 0; i < 4; ++i) key(KEY_UP);
        camera = cameraFor(panel.view, 66, 368);
        for (int i = 0; i < StationCount; ++i) {
            click(GetWorldToScreen(marker(i).position, camera));
            check(panel.pinned && panel.pinned->part == i, "Small rotated probe");
        }
        frame({}, "small-rotated.png");
    }
    CloseWindow();
}
