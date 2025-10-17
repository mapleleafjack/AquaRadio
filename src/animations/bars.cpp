#include "bars.h"

Bars::Bars(TFT_eSPI* tft, int width, int height, int numBands)
    : _tft(tft), _width(width), _height(height), _numBands(numBands), _sprite(tft) {
    _sprite.createSprite(_width, _height);
    _sprite.setSwapBytes(true);
}

void Bars::clear() {
    _sprite.fillSprite(_bgColor);
}

void Bars::draw(const float* bands) {
    static uint32_t lastDraw = 0;
    uint32_t now = millis();
    const uint32_t minFrameInterval = 10; // 100fps
    if (now - lastDraw < minFrameInterval) return;
    lastDraw = now;
    if (_forceClear) {
        _tft->fillRect(0, 0, _width, _height, _bgColor);
        _forceClear = false;
    }
    int barCount = _numBands; // Use the actual number of bands
    int barWidth = _width / barCount;
    if (barWidth < 1) barWidth = 1;
    int spacing = 1; // Optional: add a gap between bars
    int usableBarWidth = barWidth - spacing;
    if (usableBarWidth < 1) usableBarWidth = 1;
    for (int i = 0; i < barCount; ++i) {
        int x = i * barWidth;
        int h = int(bands[i] * _height);
        if (h < 0) h = 0;
        if (h > _height) h = _height;
        // Fill above the bar to clear only that region
        if (h < _height) {
            _tft->fillRect(x, 0, usableBarWidth, _height - h, _bgColor);
        }
        _tft->fillRect(x, _height - h, usableBarWidth, h, _barColor);
    }
}

void Bars::forceClearOnNextDraw() {
    _forceClear = true;
}
