#pragma once

// diese kleinen programme laufen auf der grafikkarte.
// der erste teil setzt die eckpunkte, der zweite färbt die pixel.
namespace shaders {
// webgl und desktop nutzen denselben shader mit unterschiedlicher versionszeile
#ifdef __EMSCRIPTEN__
#define GLSL_HEADER "#version 300 es\nprecision highp float;\nprecision highp int;\n"
#else
#define GLSL_HEADER "#version 330\n"
#endif
inline constexpr char metalVertex[] = GLSL_HEADER R"(
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 position;
out vec3 normal;
out vec3 paint;
void main() {
    gl_Position = mvp * vec4(vertexPosition, 1);
    position = vec3(matModel * vec4(vertexPosition, 1));
    normal = mat3(matModel) * vertexNormal;
    paint = vertexColor.rgb;
})";

inline constexpr char metalFragment[] = GLSL_HEADER R"(
in vec3 position;
in vec3 normal;
in vec3 paint;
uniform int cut;
uniform vec3 eye;
uniform float ignition;
uniform bool inspectTurbine;
out vec4 color;

// die lampe beleuchtet die fläche und setzt einen glanzpunkt
vec3 lamp(vec3 normalDir, vec3 light, vec3 power, vec3 base) {
    vec3 lightDir = normalize(light);
    vec3 halfway = normalize(lightDir + eye);
    float diffuse = max(dot(normalDir, lightDir), 0.0);
    float highlight = pow(max(dot(normalDir, halfway), 0.0), 48.0);
    return power * diffuse * (base + vec3(0.7, 0.9, 1.1) * highlight);
}

void main() {
    // die schnittebene bleibt fest, auch wenn die schaufeln rotieren
    if (cut == 1 && position.z > 0.0) discard;
    vec3 base = paint;
    if (inspectTurbine && position.x < 1.94 && paint.r > 0.7) base = vec3(1, 0.40, 0.04);
    // schnittkanten behalten ihre farbe unabhängig vom licht
    if (cut == 2) {
        color = vec4(base, 1);
        return;
    }
    vec3 n = normalize(normal);
    if (dot(n, eye) < 0.0) n = -n;
    base = pow(base, vec3(2.2));
    vec3 fill = mix(vec3(0.39, 0.49, 0.63), vec3(1, 0.98, 0.91), n.y * 0.5 + 0.5);
    vec3 rgb = 0.46 * base * fill;
    rgb += lamp(n, vec3(-5, 6, 3), vec3(0.62, 0.58, 0.51), base);
    rgb += lamp(n, vec3(3, 4, -3), vec3(0.35, 0.50, 0.66), base);
    rgb += lamp(n, vec3(5, 1, 5), vec3(0.2), base);
    rgb += lamp(n, vec3(-3, -2, -4), vec3(0.11, 0.11, 0.12), base);
    if (position.x > 0.8 && position.x < 1.68 && length(position.yz) < 0.75)
        rgb += ignition * vec3(0.38, 0.08, 0.008);
    color = vec4(pow(rgb, vec3(1.0 / 2.2)), 1);
})";

// das farbfeld nutzt dieselben sechs messwerte wie das balkendiagramm
inline constexpr char gasVertex[] = GLSL_HEADER R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 mvp;
out vec3 flow;
void main() {
    flow = vec3(vertexPosition.x, vertexTexCoord);
    gl_Position = mvp * vec4(vertexPosition, 1);
})";

inline constexpr char gasFragment[] = GLSL_HEADER R"(
in vec3 flow;
out vec4 color;
uniform vec3 palette[8];
uniform float station[6];
uniform bool bypass, heat, cut;
uniform float phase;
const float pi = 3.141593;

// zwischen den messstellen ist der verlauf nur angedeutet.
float sampleGas(float x, float height) {
    // der nebenstrom behält die werte vom fan
    if (bypass || x < -1.7) {
        float fan = smoothstep(-3.03, -2.22, x - height * 0.13);
        return mix(station[0], station[1], fan);
    }

    // verdichter
    if (x < 0.70) {
        float t = clamp((x + 1.48) / 2.18, 0.0, 1.0);
        t += (height * 0.28 + 0.034 * sin(7.0 * 2.0 * pi * t)) * t * (1.0 - t);
        if (heat) return mix(station[1], station[2], t);
        return station[1] * pow(station[2] / station[1], t);
    }

    // brennkammer
    if (x < 1.69) {
        float t = (x - 0.70) / 0.99;
        if (heat) t = smoothstep(0.0, 1.0, t + t * (1.0 - t) * (0.56 - 3.6 * height * height));
        return mix(station[2], station[3], t);
    }

    // turbine und düse
    float t = clamp((x - 1.69) / 1.41, 0.0, 1.0);
    t += (0.16 - height * 0.2 + 0.032 * sin(5.0 * 2.0 * pi * t)) * t * (1.0 - t);
    if (heat) return mix(station[3], station[4], t);
    return station[3] * pow(station[4] / station[3], t);
}

void main() {
    float value = sampleGas(flow.x, flow.y - 0.5);
    float level = clamp(heat ? (value - 200.0) / 200.0 : value / 4.0, 0.0, 6.99999);
    int i = int(level);
    vec3 rgb = mix(palette[i], palette[i + 1], fract(level));

    // eine isolinie pro 100 kelvin oder 2 bar.
    float width = max(0.0001, fwidth(level));
    float distance = abs(fract(level * 2.0 + 0.5) - 0.5);
    float line = 1.0 - smoothstep(0.22, 1.25, distance / (2.0 * width));
    float major = 1.0 - smoothstep(0.1, 0.45, abs(fract(level + 0.5) - 0.5));
    rgb = mix(rgb, vec3(0.035, 0.075, 0.14), line * (0.20 + 0.29 * major));

    // bewegte striche zeigen die strömungsrichtung
    float lane = flow.y * 6.0;
    float dash = fract(flow.x * 1.72 - phase * 1.3 + floor(lane) * 0.46);
    float traceWidth = clamp(0.79 * fwidth(lane), 0.04, 0.35);
    bool plane = abs(sin(flow.z)) < 0.001;
    if (cut && plane) {
        float trace = 1.0 - smoothstep(0.0, traceWidth, abs(fract(lane) - 0.5));
        rgb = mix(rgb, vec3(1), trace * (0.15 + 0.61 * pow(dash, 3.0)));
    } else if (!cut) {
        float roll = 1.0 - smoothstep(0.02, 0.08, abs(fract(flow.z * 12.0 / pi) - 0.5));
        rgb = mix(rgb, vec3(0.99), roll * (0.15 + 0.35 * pow(dash, 4.0)));
        rgb *= 0.86 + 0.14 * cos(flow.z - 1.08);
    }
    float opacity = 1.0;
    if (cut) opacity = plane ? 0.76 : 0.38;
    color = vec4(rgb, opacity);
})";
#undef GLSL_HEADER
}
