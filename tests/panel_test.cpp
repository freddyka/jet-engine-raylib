#include "panel.h"
#include <cstdlib>
#include <string>

void check(bool ok, const char* message) {
    if (!ok) {
        TraceLog(LOG_ERROR,"%s",message);
        std::exit(1);
    }
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIDDEN);
    InitWindow(1280,800,"Panel test");
    check(IsWindowReady(),"Cannot create a window");
    {
        Panel panel;
        auto frame = [&](Input input, const char* file) {
            BeginDrawing();
            panel.frame(input,1.f/60);
            if (file) check(saveFrame(file),"Cannot save frame");
            EndDrawing();
        };
        frame({}, "ready.png");
        frame({{1190,35}, {}, true}, "start.png");
        check(panel.engine.running, "Start button");
        for (int i = 0; i < 240; ++i) panel.engine.advance(1./60);
        frame({}, "air.png");
        frame({{638,36},{},true}, "temperature.png");
        frame({{755,666},{},true}, "probe.png");
        frame({{755,666},{},true}, "unpin.png");
        check(panel.view.mode == Mode::Temperature, "Temperature button");
        frame({{808,34},{},true}, "pressure.png");
        check(panel.view.mode == Mode::Pressure, "Pressure button");
        frame({{1100,104},{},true}, "core.png");
        check(!panel.view.cut, "Cutaway button");
        for (int i = 0; i < StationCount; ++i) {
            std::string file = "part" + std::to_string(i) + ".png";
            frame({{120.f+i*204,762},{},true},nullptr);
            check(panel.view.part == i,"Part selector");
            frame({},file.c_str());
        }
        frame({{120,762},{},true}, "reset.png");
        frame({{1100,104},{},true}, "closed.png");
        frame({{600,400},{135,0}}, "front.png");
        frame({{600,400},{-390,0}}, "back.png");
        frame({{600,400},{},false,KEY_HOME}, "home.png");
        frame({{1190,35},{},true}, "stop.png");
        check(!panel.engine.running,"Stop button");
        SetWindowSize(960,620);
        frame({{0,0},{},false,KEY_ONE}, "small.png");
        frame({{0,0},{},false,KEY_TWO}, "small-heat.png");
    }
    CloseWindow();
}
