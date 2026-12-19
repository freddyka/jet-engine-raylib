#include "panel.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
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

const char* names[] = {"Inlet", "Fan", "Compressor", "Combustor", "Turbine", "Nozzle"};
const char* explanations[] = {
    "Outside air enters the fan.",
    "The fan sends 90% of the air around the core.",
    "Compression raises both pressure and temperature.",
    "Burning fuel adds heat and costs a little pressure.",
    "The gas spins the shafts that drive the fan and compressor.",
    "The gas speeds up while total pressure and temperature stay constant."
};

// unter dem farbfeld braucht das diagramm platz
int tabsY(Mode mode) {
    return GetScreenHeight() - (mode == Mode::Airflow ? 144 : 252);
}

// beim drehen bleibt der zoom fest
Camera3D cameraFor(const View& view, int bottom) {
    constexpr float center[] = {.01f, -1.93f, -.44f, 1.2f, 2.4f, 3.58f};
    constexpr float width[] = {8.85f, 5.98f, 3.8f, 3.05f, 3.04f, 3.02f};
    constexpr float height[] = {4.65f, 4.55f, 2.78f, 2.34f, 2.74f, 2.66f};
    int i = view.part;
    bool air = view.mode == Mode::Airflow;
    bool core = !air && !view.cut;
    float scale = std::min(GetScreenWidth() / (air ? width[i] : 9.55f),
                           (bottom-header) / (core ? 2.54f : height[i]));
    float yaw = view.yaw, pitch = view.pitch;
    Vector3 dir{std::sin(yaw)*std::cos(pitch), std::sin(pitch), std::cos(yaw)*std::cos(pitch)};
    Vector3 right{std::cos(yaw), 0, -std::sin(yaw)};
    Vector3 up = Vector3CrossProduct(dir, right);
    float offset = (header+bottom-GetScreenHeight())/(2.f*scale);
    if (i == Inlet && !core) offset += 1.57f*std::sin(yaw)*std::sin(pitch);
    Vector3 target = Vector3{center[i],0,0} + up * offset;
    return {target + dir*18.f, target, up, GetScreenHeight()/scale, CAMERA_ORTHOGRAPHIC};
}
}

bool saveFrame(const char* path) {
    // doppelte skalierung vermeiden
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

void Panel::tab(const char* title, float x, float y, bool active, Vector2 mouse) {
    int width = int(MeasureTextEx(font,title,20,.4f).x);
    bool over = CheckCollisionPointRec(mouse,{x-8,y,float(width+16),row});
    label(title,x,y+11,20,over ? Color{7,91,144,255} : ink);
    if (active) DrawRectangle(int(x),int(y)+row-3,width,3,{212,80,11,255});
}

void Panel::resetCamera() {
    view.yaw = view.mode == Mode::Airflow ? -.42f : -.25f;
    view.pitch = view.mode == Mode::Airflow ? .105f : .095f;
}

void Panel::toolbar(const Input& input) {
    float w = GetScreenWidth();
    float y = tabsY(view.mode);
    Rectangle start{margin,20,116,44};
    Rectangle cut{w-194,20,112,44};
    Rectangle reset{w-74,20,44,44};
    auto over = [&](Rectangle area) { return CheckCollisionPointRec(input.mouse,area); };
    auto clicked = [&](Rectangle area, int shortcut) {
        return input.key == shortcut || (input.pressed && over(area));
    };
    if (clicked(start,KEY_SPACE)) engine.running = !engine.running;
    if (clicked(cut,KEY_C)) {
        view.cut = !view.cut;
        resetCamera();
    }
    if (clicked(reset,KEY_HOME)) resetCamera();

    const char* modes[] = {"Airflow","Total temperature","Total pressure"};
    const char* parts[] = {"Full engine","Fan","Compressor","Combustor","Turbine","Nozzle"};
    constexpr float modeX[] = {30,118,289};
    constexpr float partX[] = {30,151,211,344,473,569};
    for (int i = 0; i < 3; ++i) {
        float width = MeasureTextEx(font,modes[i],20,.4f).x;
        if (clicked({modeX[i]-8,y,width+16,row}, KEY_ONE+i)) {
            view.mode = static_cast<Mode>(i);
            view.part = Inlet;
            view.cut = true;
            resetCamera();
        }
    }
    for (int i = 0; i < StationCount; ++i) {
        float width = MeasureTextEx(font,parts[i],20,.4f).x;
        if (clicked({partX[i]-8,y+row,width+16,row},KEY_F1+i)) {
            view.part = i;
            view.mode = Mode::Airflow;
            view.cut = true;
            pinned = -1;
            resetCamera();
        }
    }

    DrawRectangleRec(start,over(start) ? Color{255,135,77,255} : accent);
    if (engine.running) DrawRectangle(margin+24,36,12,12,ink);
    else DrawTriangle({margin+24,34},{margin+24,50},{margin+37,42},ink);
    label(engine.running ? "Stop" : "Start",margin+70,31,20,ink,true);

    Color text = view.cut && !over(cut) ? WHITE : ink;
    DrawRectangleRec(cut,over(cut) ? hover : view.cut ? ink : paper);
    DrawRectangleLinesEx(cut,1,ink);
    DrawCircleLines(int(cut.x)+21,42,9,text);
    DrawLineEx({cut.x+21,33},{cut.x+21,51},2,text);
    DrawLineEx({cut.x+13,37},{cut.x+21,45},2,text);
    label(view.cut || view.mode==Mode::Airflow ? "Cutaway" : "Core",cut.x+68,31,18,text,true);
    if (over(reset)) DrawRectangleRec(reset,hover);
    DrawRing({w-52,42},8,10,-90,205,28,ink);
    DrawTriangle({w-55,32},{w-47,38},{w-47,26},ink);

    // erst nach der eingabe die neuen zeilen zeichnen
    y = tabsY(view.mode);
    for (int j = 0; j < 3; ++j) DrawLine(margin,int(y)+j*row,int(w)-margin,int(y)+j*row,line);
    for (int i = 0; i < 3; ++i) tab(modes[i],modeX[i],y,int(view.mode)==i,input.mouse);
    for (int i = 0; i < StationCount; ++i) tab(parts[i],partX[i],y+row,view.part==i,input.mouse);

    if (view.mode == Mode::Airflow && view.part == Inlet) {
        label("Inlet dust",w-352,y+12,18,ink);
        float x = w-252;
        if ((input.pressed || input.drag.x != 0) && over({x-6,y,172,row})) {
            view.dust = std::clamp(int(std::round((input.mouse.x-x)/8)),0,20)*5;
            if (view.dust) engine.running = true;
        }
        if (input.key == KEY_MINUS) view.dust = std::max(view.dust-5,0);
        if (input.key == KEY_EQUAL) view.dust = std::min(view.dust+5,100);
        DrawRectangle(int(x),int(y)+20,160,4,line);
        DrawCircle(int(x+1.6f*view.dust),int(y)+22,7,ink);
        label(TextFormat("%d%%",view.dust),x+178,y+12,18,ink);
    }
}

void Panel::legend() {
    bool compact = GetScreenHeight() < 740;
    int y = compact ? GetScreenHeight()-140 : tabsY(view.mode)-48;
    int left = compact ? GetScreenWidth()/2+120 : margin;
    int start = compact ? left+14 : 246;
    bool temp = view.mode == Mode::Temperature;
    label(temp ? "Total temperature (K)" : "Total pressure (bar)",left,y,19,ink);
    if (compact) y += 24;
    else label(view.cut ? "Core and bypass" : "Core",margin,y+23,16,muted);
    int segment = (GetScreenWidth()-margin-start-18)/7;
    for (int i = 0; i <= 7; ++i) {
        int value = temp ? 200*(i+1) : i*4;
        int x = start+i*segment;
        if (i < 7) DrawRectangleGradientH(x,y+3,segment,10,fieldColor(view.mode,value),
                                        fieldColor(view.mode,value+(temp ? 200 : 4)));
        label(TextFormat("%d",value),x,y+18,16,muted,true);
    }
}

void Panel::chart(const Profile& values, int selected) {
    bool temp = view.mode == Mode::Temperature;
    int y = GetScreenHeight()-140;
    int end = GetScreenWidth()/2;
    int width = end-148;
    for (int i = 0; i <= 2; ++i) DrawLine(148+i*width/2,y,148+i*width/2,y+125,line);
    for (int i = 0; i < StationCount; ++i) {
        double value = temp ? values[i].kelvin : values[i].bar;
        int length = int(width * value / (temp ? 1600 : 30));
        int top = y+21*i;
        if (i==selected) DrawRectangle(margin-5,top,4,20,accent);
        label(names[i],margin+4,top+1,17,ink);
        DrawRectangle(148,top+5,length,11,fieldColor(view.mode,value));
        label(temp ? TextFormat("%.0f K",value) : TextFormat("%.2f bar",value),end+14,top+1,17,ink);
    }
    float right = end+120;
    if (GetScreenHeight() < 740) {
        label(temp ? "The hottest gas leaves the combustor." : "Pressure peaks after compression.",right,y+78,17,ink);
        label("Values between probes are interpolated.",right,y+103,16,muted);
        return;
    }
    label(temp ? "Combustor exit" : "Compressor exit",right,y+9,21,ink);
    label(temp ? "Gas temperature peaks here at full speed." : "Total pressure peaks here at full speed.",right,y+38,17,ink);
    label(temp ? "The gas then cools as it drives the turbine." : "A little pressure is lost in the combustor.",right,y+60,17,ink);
    label("Values between probes are interpolated.",right,y+94,16,muted);
}

void Panel::stations(const Input& input, const Camera3D& camera) {
    if (view.part != Inlet) {
        label(explanations[view.part],margin,GetScreenHeight()-39,18,ink);
        return;
    }
    auto values = engine.readings();
    bool air = view.mode==Mode::Airflow;
    // von vorne verdeckt der fan die hinteren messstellen
    bool visible = view.cut || (!air && std::abs(std::cos(view.yaw)) > .35f);
    int hovered = -1;
    std::array<Vector2, StationCount> points{};
    for (int i = 0; i < StationCount; ++i) {
        points[i] = GetWorldToScreen(probePosition(i,view.cut),camera);
        Rectangle bar{margin,GetScreenHeight()-140.f+i*21,GetScreenWidth()/2.f+60,21};
        if ((!air && input.pressed && CheckCollisionPointRec(input.mouse,bar)) ||
            (visible && CheckCollisionPointCircle(input.mouse,points[i],15))) hovered = i;
    }
    if (input.pressed && hovered >= 0) pinned = pinned == hovered ? -1 : hovered;
    if (input.key == KEY_TAB) pinned = (pinned+1) % StationCount;
    if (input.key == KEY_BACKSPACE) pinned = -1;
    int selected = hovered >= 0 ? hovered : pinned;

    if (air) {
        label(selected >= 0 ? explanations[selected] : "10% core    /    90% bypass",margin,GetScreenHeight()-39,18,ink);
        const char* hint = visible ? "Drag to rotate. Click a probe to pin it." : "Open the cutaway to see the probes.";
        label(hint,GetScreenWidth()-320,GetScreenHeight()-39,17,muted);
    } else {
        chart(values,selected);
    }
    if (!visible) return;
    for (int i = 0; i < StationCount; ++i) {
        DrawCircleV(points[i],8,ink);
        DrawCircleV(points[i],7,WHITE);
        DrawCircleV(points[i],5,i==selected ? accent : ink);
    }
    if (selected < 0) return;
    auto point = points[selected];
    auto reading = values[selected];
    float x = std::clamp(point.x,106.f,GetScreenWidth()-106.f);
    float y = point.y + (selected%2 ? -50.f : 50.f);
    DrawRectangle(int(x)-86,int(y)-27,172,54,ink);
    label(names[selected],x,y-22,17,WHITE,true);
    label(TextFormat("%.0f K  /  %.2f bar",reading.kelvin,reading.bar),x,y,18,WHITE,true);
}

void Panel::frame(Input input, float dt) {
    ClearBackground(paper);
    Mode previous = view.mode;
    toolbar(input);
    // ein klick auf den reiter darf keinen balken darunter treffen
    if (view.mode != previous) input.pressed = false;
    engine.advance(std::clamp(dt,0.f,.1f));
    label(engine.stage(),margin+131,31,19,ink);
    label(TextFormat("Spool  %.0f%%",100*engine.spool),margin+250,32,18,muted);
    int bottom = tabsY(view.mode);
    if (view.mode != Mode::Airflow) {
        legend();
        if (GetScreenHeight() >= 740) bottom -= 52;
    }
    if (!input.pressed && input.mouse.y > header && input.mouse.y < bottom) {
        view.yaw -= input.drag.x * .009f;
        view.pitch += input.drag.y * .006f;
    }
    if (input.key == KEY_LEFT) view.yaw -= .19f;
    if (input.key == KEY_RIGHT) view.yaw += .19f;
    if (input.key == KEY_UP) view.pitch += .1f;
    if (input.key == KEY_DOWN) view.pitch -= .1f;
    view.pitch = std::clamp(view.pitch,-.265f,.265f);
    if (view.cut) view.yaw = std::clamp(view.yaw,-1.23f,1.23f);

    Camera3D camera = cameraFor(view,bottom);
    BeginScissorMode(0,header,GetScreenWidth(),bottom-header);
    BeginMode3D(camera);
    model.draw(engine,view,camera);
    EndMode3D();
    EndScissorMode();
    stations(input,camera);
}
