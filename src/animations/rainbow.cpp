#include "rainbow.h"

Rainbow::Rainbow(TFT_eSPI* d, int w, int h)
    : _tft(d), _w(w), _h(h), _drawn(false) {}

void Rainbow::run() {
  if (_drawn) return;
  _drawn = true;

  _tft->fillScreen(TFT_BLACK);

  // Draw vertical rainbow stripes — full hue sweep across screen width
  for (int x = 0; x < _w; x++) {
    float hue = (float)x / (float)_w;
    uint16_t col = hsvToRgb565(hue, 1.0f, 1.0f);
    _tft->drawFastVLine(x, 0, _h / 3, col);
  }

  // Draw a saturation gradient in the middle third (hue fixed, sat 0→1)
  for (int x = 0; x < _w; x++) {
    float sat = (float)x / (float)_w;
    uint16_t col = hsvToRgb565(0.0f, sat, 1.0f);  // red, varying saturation
    _tft->drawFastVLine(x, _h / 3, _h / 3, col);
  }

  // Draw known reference colors in the bottom third
  int blockW = _w / 8;
  int y0 = (_h / 3) * 2;
  int bh = _h - y0;
  uint16_t refs[] = {
    TFT_RED, TFT_GREEN, TFT_BLUE,
    TFT_YELLOW, TFT_CYAN, TFT_MAGENTA,
    TFT_WHITE, TFT_ORANGE
  };
  const char* labels[] = {
    "R", "G", "B", "Y", "C", "M", "W", "O"
  };
  for (int i = 0; i < 8; i++) {
    _tft->fillRect(i * blockW, y0, blockW, bh, refs[i]);
    _tft->setTextColor(TFT_BLACK, refs[i]);
    _tft->setTextDatum(MC_DATUM);
    _tft->setTextSize(1);
    _tft->drawString(labels[i], i * blockW + blockW / 2, y0 + bh / 2);
  }

  // Labels
  _tft->setTextColor(TFT_WHITE, TFT_BLACK);
  _tft->setTextDatum(TL_DATUM);
  _tft->setTextSize(1);
  _tft->drawString("Hue", 2, 2);
  _tft->drawString("Sat", 2, _h / 3 + 2);
}

uint16_t Rainbow::hsvToRgb565(float h, float s, float v) const {
  float r, g, b;
  int i = int(h * 6);
  float f = h * 6 - i;
  float p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
  switch (i & 5) {
    case 0: r=v; g=t; b=p; break;
    case 1: r=q; g=v; b=p; break;
    case 2: r=p; g=v; b=t; break;
    case 3: r=p; g=q; b=v; break;
    case 4: r=t; g=p; b=v; break;
    default: r=v; g=p; b=q; break;
  }
  return _tft->color565(uint8_t(r * 255), uint8_t(g * 255), uint8_t(b * 255));
}
