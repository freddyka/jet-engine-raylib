#include "panel.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace {
constexpr Color paper{12, 24, 37, 255};
constexpr Color line{45, 68, 87, 255};
constexpr Color ink{237, 244, 249, 255};
constexpr Color muted{161, 185, 204, 255};
constexpr Color accent{255, 139, 62, 255};
constexpr Color cyan{104, 213, 250, 255};
constexpr int header = 122;
constexpr int footer = 178;
constexpr float margin = 30;

const char* names[] = {"Inlet", "Fan", "Compressor", "Combustor", "Turbine", "Nozzle"};
const char* explanations[] = {
    "Outside air enters the fan.",
    "The fan sends 90% of the air around the core.",
    "Compression raises both pressure and temperature.",
    "Burning fuel adds heat and costs a little pressure.",
    "The gas spins the shafts that drive the fan and compressor.",
    "The gas speeds up while total pressure and temperature stay constant."
};

// Orthographic projection keeps the scale fixed while the user rotates a part.
Camera3D cameraFor(const View& view) {
    constexpr float center[] = {0, -1.7f, -0.5f, 1.2f, 2.4f, 3.6f};
    constexpr float width[] = {9.9f, 6.4f, 4.f, 3.2f, 3.4f, 3.f};
    constexpr float height[] = {4.65f, 4.7f, 2.8f, 2.5f, 2.9f, 2.8f};
    int i = view.part;
    int bottom = footer + 36;
    float scale = std::min(GetScreenWidth()/width[i], (GetScreenHeight()-header-bottom)/height[i]);
    float yaw = view.yaw, pitch = view.pitch;
    Vector3 dir{std::sin(yaw)*std::cos(pitch), std::sin(pitch), std::cos(yaw)*std::cos(pitch)};
    Vector3 right{std::cos(yaw), 0, -std::sin(yaw)};
    Vector3 up = Vector3CrossProduct(dir, right);
    float offset = (header-bottom)/(2.f*scale);
    if (i == Inlet) offset += 2.1f*std::sin(yaw)*std::sin(pitch);
    Vector3 target = Vector3{center[i],0,0} + up * offset;
    return {target + dir*18.f, target, up, GetScreenHeight()/scale, CAMERA_ORTHOGRAPHIC};
}
}

bool saveFrame(const char* path) {
    // Read the framebuffer size directly to avoid applying desktop scaling twice.
    rlDrawRenderBatchActive();
    int w = GetRenderWidth(), h = GetRenderHeight();
    Image image{rlReadScreenPixels(w,h), w,h,1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    bool saved = ExportImage(image,path);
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
    if (center) x -= MeasureTextEx(font,text,size,0.4f).x / 2;
    DrawTextEx(font,text,{std::round(x),std::round(y)},size,0.4f,color);
}

void Panel::button(Rectangle rect, const char* text, bool active, Vector2 mouse) {
    bool hover = CheckCollisionPointRec(mouse, rect);
    if (active || hover) DrawRectangleRec(rect, active ? ink : line);
    else DrawRectangleLinesEx(rect,1,line);
    label(text, rect.x+rect.width/2, rect.y+(rect.height-18)/2, 18, active ? paper : ink, true);
}

void Panel::resetCamera() {
    view.yaw = view.mode == Mode::Airflow ? -0.47f : -0.23f;
    view.pitch = 0.13f;
}

void Panel::toolbar(const Input& input) {
    float w = GetScreenWidth();
    float h = GetScreenHeight();

    // Small fan in the title bar follows the low-pressure shaft.
    for (int i = 0; i < 13; ++i) {
        float a = float(engine.lowAngle) + i*2*PI/13;
        Vector2 start{46+7*std::cos(a),38+7*std::sin(a)};
        Vector2 end{46+16*std::cos(a+.28f),38+16*std::sin(a+.28f)};
        DrawLineEx(start,end,2.7f,accent);
    }
    label("Turbofan Lab",77,20,34,ink);
    DrawLine(0,74,int(w),74,line);

    const char* modes[] = {"Airflow","Total temperature","Total pressure"};
    Rectangle tabs[] = {{w/2-200,18,99,38},{w/2-97,18,161,38},{w/2+68,18,146,38}};
    Rectangle cut{w-margin-210,87,98,33};
    Rectangle reset{w-margin-103,87,103,33};
    auto clicked = [&](Rectangle area, int shortcut) {
        return input.key == shortcut || (input.pressed && CheckCollisionPointRec(input.mouse,area));
    };
    for (int i = 0; i < 3; ++i) {
        if (clicked(tabs[i], KEY_ONE+i)) {
            view.mode = static_cast<Mode>(i);
            view.part = Inlet;
            view.cut = true;
            resetCamera();
        }
    }

    Rectangle start{w-margin-116,18,116,38};
    bool hover = CheckCollisionPointRec(input.mouse,start);
    if (clicked(start,KEY_SPACE)) engine.running = !engine.running;
    DrawRectangleRec(start,hover ? Color{255,170,113,255} : accent);
    if (engine.running) DrawRectangle(int(start.x)+18,31,11,11,paper);
    else DrawTriangle({start.x+18,29},{start.x+18,45},{start.x+31,37},paper);
    label(engine.running ? "Stop" : "Start",start.x+67,27,19,paper,true);

    if (clicked(cut,KEY_C)) {
        view.cut = !view.cut;
        resetCamera();
    }
    if (clicked(reset,KEY_HOME)) resetCamera();

    float itemWidth = (w-2*margin+5)/StationCount;
    std::array<Rectangle, StationCount> parts{};
    for (int i = 0; i < StationCount; ++i) {
        parts[i] = {margin+i*itemWidth,h-55,itemWidth-5,36};
        if (clicked(parts[i],KEY_F1+i)) {
            view.part = i;
            view.mode = Mode::Airflow;
            view.cut = true;
            pinned = -1;
            resetCamera();
        }
    }

    for (int i = 0; i < 3; ++i) button(tabs[i],modes[i],int(view.mode)==i,input.mouse);
    for (int i = 0; i < StationCount; ++i) {
        button(parts[i], i == Inlet ? "Full engine" : names[i],view.part==i,input.mouse);
    }
    button(cut,"Cutaway",view.cut,input.mouse);
    button(reset,"Reset view",false,input.mouse);

    if (view.mode == Mode::Airflow && view.part == Inlet) {
        label("Dust",w/2-110,95,17,muted);
        float startX = w/2-54;
        Rectangle slider{startX,87,118,33};
        if ((input.pressed || input.drag.x != 0) && CheckCollisionPointRec(input.mouse,slider)) {
            view.dust = int(std::round((input.mouse.x-startX)/118*20))*5;
            if (view.dust) engine.running = true;
        }
        if (input.key == KEY_MINUS) view.dust = std::max(view.dust-5,0);
        if (input.key == KEY_EQUAL) view.dust = std::min(view.dust+5,100);
        DrawRectangle(int(startX),102,118,3,line);
        DrawCircle(int(startX+1.18f*view.dust),103,6,ink);
        label(TextFormat("%d%%",view.dust),startX+132,95,17,ink);
    }
}

void Panel::legend() {
    float w = GetScreenWidth();
    float x = w/2 - 140;
    bool temp = view.mode == Mode::Temperature;
    for (int i = 0; i < 7; ++i) {
        double value = temp ? 200*(i+1) : i*4;
        double next = temp ? value+200 : value+4;
        DrawRectangleGradientH(int(x)+40*i,91,40,9,fieldColor(view.mode,value),fieldColor(view.mode,next));
    }
    for (int i = 0; i <= 7; ++i) {
        int value = temp ? 200*(i+1) : i*4;
        label(TextFormat("%d",value),x+40*i,103,15,muted,true);
    }
    label(temp ? "K" : "bar",x+310,96,17,ink);
}

void Panel::stations(const Input& input, const Camera3D& camera) {
    float w = GetScreenWidth(), h = GetScreenHeight();
    float width = (w-2*margin)/StationCount;
    float top = h-footer;
    auto values = engine.readings();
    int hover = -1;
    std::array<Vector2, StationCount> points{};
    for (int i = 0; i < StationCount; ++i) {
        points[i] = GetWorldToScreen(probePosition(i,view.cut),camera);
        Rectangle cell{margin+i*width,top,width,104};
        if (CheckCollisionPointRec(input.mouse,cell) ||
            (view.part==Inlet && view.cut && CheckCollisionPointCircle(input.mouse,points[i],12))) hover = i;
    }
    if (input.pressed && hover >= 0) pinned = pinned == hover ? -1 : hover;
    if (input.key == KEY_TAB) pinned = (pinned+1) % StationCount;
    if (input.key == KEY_BACKSPACE) pinned = -1;
    int selected = hover >= 0 ? hover : pinned;
    if (selected < 0 && view.part != Inlet) selected = view.part;

    DrawLine(int(margin),int(top),int(w-margin),int(top),line);
    for (int i = 0; i < StationCount; ++i) {
        Color color = view.mode == Mode::Airflow ? cyan :
            fieldColor(view.mode,view.mode == Mode::Temperature ? values[i].kelvin : values[i].bar);
        float x = margin+i*width;
        if (i == selected) {
            DrawRectangle(int(x),int(top),int(width),108,Color{28,48,65,255});
            DrawRectangle(int(x),int(top),int(width),3,accent);
        } else if (i) DrawLine(int(x),int(top)+15,int(x),int(top)+94,line);
        label(names[i],x+13,top+12,18,i==selected ? accent : muted);
        const char* temperature = TextFormat("%.0f K",values[i].kelvin);
        const char* pressure = TextFormat("%.2f bar",values[i].bar);
        bool showPressure = view.mode == Mode::Pressure;
        label(showPressure ? pressure : temperature,x+13,top+33,28,ink);
        label(showPressure ? temperature : pressure,x+13,top+67,18,muted);
        float level = showPressure ? float(values[i].bar/28) : float(values[i].kelvin/1600);
        DrawRectangle(int(x)+13,int(top)+94,int(width)-26,4,line);
        DrawRectangle(int(x)+13,int(top)+94,int((width-26)*level),4,color);

        if (view.part == Inlet && view.cut) {
            DrawCircleV(points[i],8,paper);
            DrawCircleV(points[i],5,i==selected ? accent : WHITE);
            if (i==selected) DrawCircleLinesV(points[i],13,accent);
        }
    }
    if (selected >= 0 && view.part == Inlet && view.cut) {
        auto point = points[selected];
        auto reading = values[selected];
        float x = std::clamp(point.x, 100.f, w-100.f);
        float y = point.y + (selected%2 ? 68.f : -68.f);
        if (y < header+28 || y > top-60) y = 2*point.y-y;
        y = std::clamp(y,header+28.f,top-60.f);
        DrawLineEx(point,{x,y},1.5f,accent);
        DrawRectangle(int(x)-88,int(y)-27,176,54,paper);
        DrawRectangleLines(int(x)-88,int(y)-27,176,54,accent);
        label(names[selected],x,y-22,17,accent,true);
        label(TextFormat("%.0f K  /  %.2f bar",reading.kelvin,reading.bar),x,y,18,ink,true);
    }
    const char* hint = view.mode == Mode::Airflow ? "Air mass    90% bypass    /    10% core" :
                       "Core stations    /    Colours interpolated between probes";
    label(selected >= 0 ? explanations[selected] : hint,margin,top-29,17,muted);
    label("Drag to rotate   /   Space to start or stop",w-margin-148,top-29,16,muted,true);
}

void Panel::frame(Input input, float dt) {
    int w = GetScreenWidth(), h = GetScreenHeight();
    ClearBackground(paper);
    toolbar(input);
    engine.advance(std::clamp(dt,0.f,.1f));
    DrawCircle(36,103,5,engine.running ? cyan : muted);
    label(engine.stage(),53,94,19,ink);
    label(TextFormat("Spool  %3.0f%%",100*engine.spool),189,94,18,muted);
    if (view.mode != Mode::Airflow) legend();

    if (!input.pressed && input.mouse.y > header && input.mouse.y < h-footer) {
        view.yaw -= input.drag.x * .008f;
        view.pitch += input.drag.y * .006f;
    }
    if (input.key == KEY_LEFT) view.yaw -= .15f;
    if (input.key == KEY_RIGHT) view.yaw += .15f;
    if (input.key == KEY_UP) view.pitch += .1f;
    if (input.key == KEY_DOWN) view.pitch -= .1f;
    view.pitch = std::clamp(view.pitch,-.32f,.32f);
    if (view.cut) view.yaw = std::clamp(view.yaw,-1.25f,1.25f);

    Camera3D camera = cameraFor(view);
    BeginScissorMode(0,header,w,h-header-footer-36);
    for (int y = header+20; y < h-footer-36; y += 24)
        for (int x = 20; x < w; x += 24) DrawPixel(x,y,line);
    BeginMode3D(camera);
    model.draw(engine,view,camera);
    EndMode3D();
    EndScissorMode();
    stations(input,camera);
}
