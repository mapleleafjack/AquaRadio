#pragma once
#include <TFT_eSPI.h>
#include <vector>

class Bars {
public:
    Bars(TFT_eSPI* tft, int width, int height, int numBands);
    void draw(const float* bands);
    void clear();
    void setBarColor(uint16_t color) { _barColor = color; }
    void setBgColor(uint16_t color) { _bgColor = color; }
    void forceClearOnNextDraw();
private:
    TFT_eSPI* _tft;
    TFT_eSprite _sprite;
    int _width, _height, _numBands;
    uint16_t _barColor = TFT_WHITE;
    uint16_t _bgColor = TFT_BLACK;
    bool _forceClear = false; // Add member to control full clear
};
