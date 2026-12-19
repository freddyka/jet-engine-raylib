#include "panel.h"

#include <string_view>

namespace {
Input readInput() {
    Input input{};
    input.mouse = GetMousePosition();
    input.pressed = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    input.released = IsMouseButtonReleased(MOUSE_LEFT_BUTTON);
    input.key = GetKeyPressed();
    if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
        input.drag = GetMouseDelta();
    }
    return input;
}

void runSimulation() {
    Panel panel;
    while (!WindowShouldClose()) {
        Input input = readInput();
        float seconds = GetFrameTime();

        BeginDrawing();
        panel.frame(input, seconds);
        EndDrawing();
    }
}

// die vorschau zeigt die brennkammer vier sekunden nach dem start
bool savePreview(const char* path) {
    Panel panel;
    panel.engine.running = true;
    for (int frame = 0; frame < 4 * 60; ++frame) {
        panel.engine.advance(1.0 / 60);
    }

    panel.view.mode = Mode::Temperature;
    panel.view.yaw = -0.25f;
    panel.view.pitch = 0.095f;
    panel.pinned = exitProbe(Combustor);

    BeginDrawing();
    panel.frame({}, 0);
    bool saved = saveFrame(path);
    EndDrawing();
    return saved;
}
}

int main(int argc, char** argv) {
    bool snapshot = argc == 3 && std::string_view(argv[1]) == "--snapshot";
    if (snapshot && (FileExists(argv[2]) || !IsFileExtension(argv[2], ".png"))) {
        return 1;
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | (snapshot ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE));
    InitWindow(1280, 800, "Turbofan Lab");
    if (!IsWindowReady()) return 1;
    SetWindowMinSize(960, 620);
    SetTargetFPS(60);

    bool success = true;
    if (snapshot) {
        success = savePreview(argv[2]);
    } else {
        runSimulation();
    }

    // hier hat das panel seine grafikdaten schon freigegeben
    CloseWindow();
    return success ? 0 : 1;
}
