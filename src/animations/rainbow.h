#ifndef RAINBOW_H
#define RAINBOW_H
#include <Arduino.h>
#include <TFT_eSPI.h>

class Rainbow {
public:
  Rainbow(TFT_eSPI* tft, int w, int h);
  ~Rainbow() = default;
  void run();
  void invalidate() { _drawn = false; }

private:
  TFT_eSPI* _tft;
  int _w, _h;
  bool _drawn;
  uint16_t hsvToRgb565(float h, float s, float v) const;
};
#endif
