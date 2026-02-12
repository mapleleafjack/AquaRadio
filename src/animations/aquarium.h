#ifndef AQUARIUM_H
#define AQUARIUM_H

#include <TFT_eSPI.h>
#include "fish_school.h"
#include "bubble.h"

class Aquarium {
public:
  Aquarium(TFT_eSPI* tft, int screenWidth, int screenHeight, uint16_t bgColor, uint8_t initialFishCount = 1);
  ~Aquarium();

  // Called each frame
  void run();

  // Live controls
  void setSpeedMultiplier(float m);
  void setFishCount(uint8_t n);
  void setBackgroundColor(uint16_t c);
  void resetAll();

  // New controls
  void enableFish(bool enabled)   { fishEnabled = enabled; }
  void setBubbleCount(uint8_t n)  { bubbleManager->setUserMax(n); }
  void enableBubbles(bool enabled){ bubbleEnabled = enabled; }
  void setAudioLevel(float l)             { fishSchool->setAudioLevel(l); }
  void setFishBodyColor(uint16_t c)      { fishSchool->setGlobalBodyColor(c); }
  void setFishBodyColors(const std::vector<uint16_t>& cs) { fishSchool->setBodyColors(cs); }
  std::vector<FishState> getFishStates() const { return fishSchool->getStates(); }
  void setFishStates(const std::vector<FishState>& s) { fishSchool->setStates(s); }

private:
  TFT_eSPI*    tft;
  TFT_eSprite* canvas;
  int          w, h;
  uint16_t     bgColor;

  FishSchool*  fishSchool;
  Bubble*      bubbleManager;

  bool fishEnabled   = true;
  bool bubbleEnabled = true;
};

#endif // AQUARIUM_H