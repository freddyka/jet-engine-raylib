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
        frame({{88,40}, {}, true}, "start.png");
        check(panel.engine.running, "Start button");
        for (int i = 0; i < 240; ++i) panel.engine.advance(1./60);
        frame({}, "air.png");
        frame({{190,678},{},true}, "temperature.png");
        check(panel.pinned == -1, "Mode switch must not pin the inlet");
        frame({{340,734},{},true}, "probe.png");
        frame({}, "pinned.png");
        check(panel.pinned == Combustor, "Combustor pin");
        frame({{340,734},{},true}, nullptr);
        frame({}, "unpin.png");
        check(panel.pinned == -1, "Unpin combustor");
        check(panel.view.mode == Mode::Temperature, "Temperature button");
        frame({{352,570},{},true}, "pressure.png");
        check(panel.view.mode == Mode::Pressure, "Pressure button");
        frame({{1136,40},{},true}, "core.png");
        check(!panel.view.cut, "Cutaway button");
        const float parts[] = {70,166,263,390,500,600};
        for (int i = 0; i < StationCount; ++i) {
            std::string file = "part" + std::to_string(i) + ".png";
            frame({{parts[i],i==0 ? 614.f : 722.f},{},true},nullptr);
            check(panel.view.part == i,"Part selector");
            frame({},file.c_str());
        }
        frame({{70,722},{},true}, "reset.png");
        frame({{1100,678},{},true}, "dust.png");
        check(panel.view.dust > 0, "Inlet dust");
        frame({{1136,40},{},true}, "closed.png");
        frame({{600,400},{135,0}}, "front.png");
        frame({{673,276},{},true}, nullptr);
        check(panel.pinned == -1, "Closed casing hides the probes");
        frame({{600,400},{-390,0}}, "back.png");
        frame({{600,400},{},false,KEY_HOME}, "home.png");
        frame({{88,40},{},true}, "stop.png");
        check(!panel.engine.running,"Stop button");
        SetWindowSize(960,620);
        frame({{0,0},{},false,KEY_ONE}, "small.png");
        frame({{0,0},{},false,KEY_TWO}, "small-heat.png");
        frame({{352,390},{},true}, "small-pressure.png");
        check(panel.view.mode == Mode::Pressure, "Small pressure tab");
    }
    CloseWindow();
}
