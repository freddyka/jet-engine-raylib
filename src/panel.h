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
    void frame(Input input, float seconds);

    Engine engine;
    View view;
    int pinned = -1;

private:
    Turbofan model;
    Font font{};

    void label(const char* text, float x, float y, float size, Color ink, bool center = false);
    void toolbar(const Input& input);
    void selectTab(const Input& input);
    void drawTabs(Vector2 mouse);
    void drawTab(const char* title, float x, float y, bool active, Vector2 mouse);
    void dustSlider(const Input& input);
    void legend();
    void stations(const Input& input, const Camera3D& camera);
    void chart(const Profile& values, int selected);
    void resetCamera();
    void rotateCamera(const Input& input, int bottom);
};
