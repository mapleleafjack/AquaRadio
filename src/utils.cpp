#include <math.h>
#include "utils.h"

uint16_t hueTo565(TFT_eSPI* tft, float hue, float s, float v) {
    float c = v * s;
    float x = c * (1 - fabs(fmod(hue / 60.0, 2) - 1));
    float m = v - c;
    float r, g, b;
    if (hue < 60)      { r = c; g = x; b = 0; }
    else if (hue < 120){ r = x; g = c; b = 0; }
    else if (hue < 180){ r = 0; g = c; b = x; }
    else if (hue < 240){ r = 0; g = x; b = c; }
    else if (hue < 300){ r = x; g = 0; b = c; }
    else               { r = c; g = 0; b = x; }
    uint8_t R = (uint8_t)((r + m) * 255);
    uint8_t G = (uint8_t)((g + m) * 255);
    uint8_t B = (uint8_t)((b + m) * 255);
    return tft->color565(R, G, B);
}

void hsvToRgb(float h, float s, float v, uint8_t& r, uint8_t& g, uint8_t& b) {
    float c = v * s;
    float x = c * (1 - fabs(fmod(h / 60.0, 2) - 1));
    float m = v - c;
    float rf, gf, bf;
    if (h < 60)      { rf = c; gf = x; bf = 0; }
    else if (h < 120){ rf = x; gf = c; bf = 0; }
    else if (h < 180){ rf = 0; gf = c; bf = x; }
    else if (h < 240){ rf = 0; gf = x; bf = c; }
    else if (h < 300){ rf = x; gf = 0; bf = c; }
    else             { rf = c; gf = 0; bf = x; }
    r = (uint8_t)((rf + m) * 255);
    g = (uint8_t)((gf + m) * 255);
    b = (uint8_t)((bf + m) * 255);
}
