#ifndef FISH_H
#define FISH_H

#include <TFT_eSPI.h>
#include <Arduino.h>

struct FishState {
  float x, y, speed, sinOffset;
};

class Fish {
public:
  static const int W = 40;
  static const int H = 20;
  uint16_t bodyColor = 0xF940; // Expose for FishSchool

  Fish(TFT_eSPI* tft,
       int screenWidth,
       int screenHeight,
       uint16_t bgColor);
  ~Fish();

  void update();                      // physics only
  void drawTo(TFT_eSprite* dst);      // render into given sprite
  void reset(int screenW, int screenH);   // ➊ NEW

  void setSpeedMultiplier(float m) { speedMult = m; }
  void setAudioLevel(float l)       { audioLevel = l; }
  void setBackgroundColor(uint16_t c) { bgColor = c; }
  void setBodyColor(uint16_t c) { bodyColor = c; }

  FishState getState() const { return { x, y, speed, sinOffset }; }
  void setState(const FishState& s) { x = s.x; y = s.y; speed = s.speed; sinOffset = s.sinOffset; }

private:
  /* motion */
  float x, y;
  float speed, sinOffset;
  float speedMult = 1.0f;
  float audioLevel = 0.0f;

  /* env */
  int  screenWidth, screenHeight;
  uint16_t bgColor;
  TFT_eSPI* tft;

  /* tiny sprite that holds the fish graphic */
  TFT_eSprite* sprite;
  
};

#endif
