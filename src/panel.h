#pragma once

#include "engine.h"

struct Input {
    Vector2 mouse{};
    Vector2 drag{};
    bool pressed = false;
    int key = 0;
};

bool saveFrame(const char* path);

class Panel {
public:
    Panel();
    ~Panel();
    void frame(Input input, float dt);

    Engine engine;
    View view;

private:
    Turbofan model;
    Font font{};
    int pinned = -1;

    void label(const char* text, float x, float y, float size, Color ink, bool center = false);
    void button(Rectangle rect, const char* text, bool active, Vector2 mouse);
    void toolbar(const Input& input);
    void legend();
    void stations(const Input& input, const Camera3D& camera);
    void resetCamera();
};
