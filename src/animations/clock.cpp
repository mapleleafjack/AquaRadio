#include "clock.h"
#include <time.h>
#include <WiFi.h>

DigitalClock::DigitalClock(TFT_eSPI* d, int w, int h)
    : _tft(d), _w(w), _h(h), _lastSec(-1), _ntpStarted(false) {}

void DigitalClock::trySyncNTP() {}

void DigitalClock::run() {

  struct tm ti;
  if (!getLocalTime(&ti, 0)) {
    // No time yet — draw a simple waiting message directly
    if (_lastSec == -1) {
      _tft->fillScreen(TFT_BLACK);
      _tft->setTextColor(TFT_WHITE, TFT_BLACK);
      _tft->setTextDatum(MC_DATUM);
      _tft->setTextSize(1);
      _tft->drawString("Syncing time...", _w / 2, _h / 2);
      _lastSec = -2;
    }
    return;
  }

  // Only redraw when seconds change
  if (ti.tm_sec == _lastSec) return;
  bool fullRedraw = (_lastSec < 0);
  _lastSec = ti.tm_sec;

  if (fullRedraw) _tft->fillScreen(TFT_BLACK);

  // Format time HH:MM
  char timeBuf[6];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);

  // Format seconds
  char secBuf[4];
  snprintf(secBuf, sizeof(secBuf), ":%02d", ti.tm_sec);

  // Format date
  char dateBuf[16];
  const char* months[] = {"Jan","Feb","Mar","Apr","May","Jun",
                           "Jul","Aug","Sep","Oct","Nov","Dec"};
  const char* days[]   = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
  snprintf(dateBuf, sizeof(dateBuf), "%s %d %s", days[ti.tm_wday],
           ti.tm_mday, months[ti.tm_mon]);

  // Cycling hue for the seconds accent
  float hue = (float)(ti.tm_sec) / 60.0f;
  uint16_t accentColor = hsvToRgb(hue, 1.0f, 1.0f);

  int timeY = _h / 2 - 8;

  // Clear and redraw the pulsing dot
  _tft->fillCircle(_w / 2, timeY - 20, 2, TFT_BLACK);
  int dotR = (ti.tm_sec % 2 == 0) ? 2 : 1;
  _tft->fillCircle(_w / 2, timeY - 20, dotR, accentColor);

  // Draw time large and centered (TFT_BLACK background auto-clears old text)
  _tft->setTextDatum(MC_DATUM);
  _tft->setTextColor(TFT_WHITE, TFT_BLACK);
  _tft->setTextSize(3);
  _tft->drawString(timeBuf, _w / 2 - 10, timeY);

  // Draw seconds smaller, accent colored
  _tft->setTextSize(2);
  _tft->setTextColor(accentColor, TFT_BLACK);
  _tft->setTextDatum(ML_DATUM);
  int secX = _w / 2 + _tft->textWidth("00:00", 3) / 2 - 6;
  _tft->drawString(secBuf, secX, timeY + 4);

  // Draw date below
  _tft->setTextSize(1);
  _tft->setTextColor(TFT_DARKGREY, TFT_BLACK);
  _tft->setTextDatum(MC_DATUM);
  _tft->drawString(dateBuf, _w / 2, timeY + 24);
}

uint16_t DigitalClock::hsvToRgb(float h, float s, float v) const {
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