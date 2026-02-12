#include "fish_school.h"

FishSchool::FishSchool(TFT_eSPI* tft, int screenWidth, int screenHeight, uint16_t bgColor, uint8_t initialCount)
  : tft(tft), w(screenWidth), h(screenHeight), bgColor(bgColor)
{
  fish.reserve(MAX);
  for (uint8_t i = 0; i < MAX; ++i) {
    fish.push_back(new Fish(tft, w, h, bgColor));
    fish.back()->setSpeedMultiplier(speedMult);
  }
  setCount(initialCount);
}

FishSchool::~FishSchool()
{
  for (auto* f : fish) delete f;
  fish.clear();
}

void FishSchool::updateAll()
{
  for (uint8_t i = 0; i < activeCount; ++i)
    fish[i]->update();
}

void FishSchool::drawTo(TFT_eSprite* dst)
{
  for (uint8_t i = 0; i < activeCount; ++i)
    fish[i]->drawTo(dst);
}

void FishSchool::setSpeedMultiplier(float m)
{
  speedMult = m;
  for (auto* f : fish)
    f->setSpeedMultiplier(m);
}

void FishSchool::setCount(uint8_t n)
{
  n = constrain(n, 1u, MAX);
  if (n > activeCount) {
    for (uint8_t i = activeCount; i < n; ++i)
      fish[i]->reset(w, h);
  }
  activeCount = n;
}

void FishSchool::setBackgroundColor(uint16_t c)
{
  bgColor = c;
  for (auto* f : fish)
    f->setBackgroundColor(c);
}

void FishSchool::resetAll()
{
  for (uint8_t i = 0; i < activeCount; ++i)
    fish[i]->reset(w, h);
  // Reapply the last global body color to all active fish after reset
  for (uint8_t i = 0; i < activeCount; ++i)
    fish[i]->setBodyColor(globalBodyColor);
}

void FishSchool::setAudioLevel(float l) {
  for (uint8_t i = 0; i < activeCount; ++i)
    fish[i]->setAudioLevel(l);
}

void FishSchool::setGlobalBodyColor(uint16_t c) {
  globalBodyColor = c;
  for (auto* f : fish) f->setBodyColor(c);
}

void FishSchool::setBodyColors(const std::vector<uint16_t>& colors) {
  for (uint8_t i = 0; i < fish.size() && i < colors.size(); ++i)
    fish[i]->setBodyColor(colors[i]);
}

std::vector<FishState> FishSchool::getStates() const {
  std::vector<FishState> states;
  states.reserve(activeCount);
  for (uint8_t i = 0; i < activeCount; ++i)
    states.push_back(fish[i]->getState());
  return states;
}

void FishSchool::setStates(const std::vector<FishState>& states) {
  for (uint8_t i = 0; i < states.size() && i < fish.size(); ++i)
    fish[i]->setState(states[i]);
}
