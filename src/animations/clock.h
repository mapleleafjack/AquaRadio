#ifndef CLOCK_H
#define CLOCK_H
#include <Arduino.h>
#include <TFT_eSPI.h>

class DigitalClock {
public:
  DigitalClock(TFT_eSPI* tft, int w, int h);
  ~DigitalClock() = default;
  void run();
  void invalidate() { _lastSec = -1; }

private:
  TFT_eSPI* _tft;
  int _w, _h;
  int _lastSec;
  bool _ntpStarted;
  void trySyncNTP();
  uint16_t hsvToRgb(float h, float s, float v) const;
};
#endif