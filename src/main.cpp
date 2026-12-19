#include "panel.h"
#include <string_view>

int main(int argc, char** argv) {
    bool snapshot = argc == 3 && std::string_view(argv[1]) == "--snapshot";
    if (snapshot && (FileExists(argv[2]) || !IsFileExtension(argv[2],".png"))) return 1;
    SetConfigFlags(FLAG_MSAA_4X_HINT | (snapshot ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE));
    InitWindow(1280, 800, "Turbofan Lab");
    if (!IsWindowReady()) return 1;
    SetWindowMinSize(960, 620);
    SetTargetFPS(60);
    bool success = true;
    {
        Panel panel;
        if (snapshot) {
            panel.engine.running = true;
            for (int i = 0; i < 240; ++i) panel.engine.advance(1.0/60);
            panel.view.mode = Mode::Temperature;
            panel.view.yaw = -0.25f;
            panel.view.pitch = 0.095f;
            panel.pinned = Combustor;
            BeginDrawing();
            panel.frame({},0);
            success = saveFrame(argv[2]);
            EndDrawing();
        }
        while (!snapshot && !WindowShouldClose()) {
            Input input{};
            input.mouse = GetMousePosition();
            input.pressed = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
            if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) input.drag = GetMouseDelta();
            input.key = GetKeyPressed();

            BeginDrawing();
            panel.frame(input, GetFrameTime());
            EndDrawing();
        }
    } // grafikdaten vor dem fenster freigeben
    CloseWindow();
    return success ? 0 : 1;
}
