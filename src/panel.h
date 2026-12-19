#pragma once

#include "flow.h"

struct Input {
    Vector2 mouse{};
    Vector2 drag{};
    bool pressed = false;
    int key = 0;
    bool released = false;
};

bool saveFrame(const char* path);

class Panel {
public:
    Panel();
    ~Panel();
    void frame(Input input, float seconds);

    Engine engine;
    View view;
    std::optional<Spot> pinned;
    int areaCm2 = 1;

private:
    Turbofan model;
    Font font{};
    std::optional<Vector2> pressPoint;
    bool dragging = false;
    bool movingSlider = false;

    void label(const char* text, float x, float y, float size, Color ink, bool center = false);
    void toolbar(const Input& input);
    void selectTab(const Input& input);
    void drawTabs(Vector2 mouse);
    void drawTab(const char* title, float x, float y, bool active, Vector2 mouse);
    void dustSlider(const Input& input);
    void legend();
    void stations(const Input& input, const Camera3D& camera, int bottom);
    void readout(Vector2 point, Measurement reading, const std::array<Vector2, StationCount>& points, int bottom);
    void meter(Spot spot, Measurement reading, Vector2 mouse);
    void airflow(Spot spot);
    void forcePanel(const Input& input, double dynamicPressure);
    void chart(const Profile& values, int selected);
    void resetCamera();
    void rotateCamera(const Input& input, int bottom);
};
