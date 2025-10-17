#ifndef DNA_H
#define DNA_H
#include <Arduino.h>
#include <TFT_eSPI.h>

constexpr int MAX_RUNGS = 42;

class DNA {
public:
  DNA(TFT_eSPI* tft,int w,int h);
  ~DNA();
  void run(float rotation=0.0f,
           float speedMul=1.0f,
           float zoom=1.0f,
           const float* amp=nullptr);   // amp 0…1

private:
  TFT_eSPI* tft;  TFT_eSprite* canvas;
  int screenW,screenH;  uint16_t bgColor;
  float helixAngle=0.0f; unsigned long lastTwistMs=0;
  void drawFrame(float rot,float speedMul,float zoom,const float* amp);
  uint16_t hsvToRgb(float h,float s,float v) const;
};
#endif
