#ifndef FISH_SCHOOL_H
#define FISH_SCHOOL_H

#include "fish.h"
#include <vector>
#include <TFT_eSPI.h>

class FishSchool {
public:
  static const uint8_t MAX = 10;

  // Manage fish logic only
  FishSchool(TFT_eSPI* tft, int screenWidth, int screenHeight, uint16_t bgColor, uint8_t initialCount = 1);
  ~FishSchool();

  // Update positions and prepare drawing
  void updateAll();
  void drawTo(TFT_eSprite* dst);

  // Controls
  void setSpeedMultiplier(float m);
  void setCount(uint8_t n);
  void setBackgroundColor(uint16_t c);
  void resetAll();
  void setAudioLevel(float l);

    // set one colour for all fish
  void setGlobalBodyColor(uint16_t c);
  // set per-fish colours (vector size == activeCount or MAX)
  void setBodyColors(const std::vector<uint16_t>& colors);

  // Save/restore fish positions
  std::vector<FishState> getStates() const;
  void setStates(const std::vector<FishState>& states);

private:
  TFT_eSPI*           tft;
  int                 w, h;
  uint16_t            bgColor;
  float               speedMult   = 1.0f;
  uint8_t             activeCount = 0;
  std::vector<Fish*>  fish;  // fixed size == MAX
  uint16_t            globalBodyColor = 0xF940; // Track current global fish color
};

#endif // FISH_SCHOOL_H