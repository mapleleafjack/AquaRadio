#include "aquarium.h"

Aquarium::Aquarium(TFT_eSPI* tft, int screenWidth, int screenHeight, uint16_t bgColor, uint8_t initialFishCount)
  : tft(tft), w(screenWidth), h(screenHeight), bgColor(bgColor)
{
  canvas = new TFT_eSprite(tft);
  canvas->setColorDepth(8);
  canvas->createSprite(w, h);
  canvas->setSwapBytes(false);

  fishSchool = new FishSchool(tft, w, h, bgColor, initialFishCount);
  bubbleManager = new Bubble(tft, w, h);
  bubbleManager->setUserMax(3);
}

Aquarium::~Aquarium()
{
  delete fishSchool;
  delete bubbleManager;
  if (canvas) { canvas->deleteSprite(); delete canvas; }
}

void Aquarium::run()
{
  canvas->fillSprite(bgColor);

  if (bubbleEnabled) bubbleManager->run();
  if (fishEnabled)   fishSchool->updateAll();

  if (fishEnabled)   fishSchool->drawTo(canvas);
  if (bubbleEnabled) bubbleManager->drawTo(canvas);

  canvas->pushSprite(0, 0);
}

void Aquarium::setSpeedMultiplier(float m) {
  fishSchool->setSpeedMultiplier(m);
}

void Aquarium::setFishCount(uint8_t n) {
  fishSchool->setCount(n);
}

void Aquarium::setBackgroundColor(uint16_t c) {
  bgColor = c;
  fishSchool->setBackgroundColor(c);
}

void Aquarium::resetAll() {
  fishSchool->resetAll();
}