#include "fish.h"
#include <math.h>

/* ───────── ctor / dtor ───────── */
Fish::Fish(TFT_eSPI* t,
           int screenWidth,
           int screenHeight,
           uint16_t bg)
  : tft(t),
    screenWidth(screenWidth),
    screenHeight(screenHeight),
    bgColor(bg)
{
  x = -W;
  y = random(screenHeight / 3, 2 * screenHeight / 3);
  speed     = random(10, 20) / 10.0f;
  sinOffset = random(0, 628) / 100.0f;

  sprite = new TFT_eSprite(tft);
  sprite->setColorDepth(16);
  sprite->createSprite(W, H);
  sprite->setSwapBytes(false);
}
Fish::~Fish()
{
  if (sprite) { sprite->deleteSprite(); delete sprite; }
}

/* ───────── logic ───────── */
void Fish::update()
{
  float audioBoost = 1.0f + 2.0f * audioLevel;
  x += speed * speedMult * audioBoost;
  float wiggle = 1.5f + 3.0f * audioLevel;
  y += sin(sinOffset) * wiggle;
  sinOffset += 0.1f + 0.15f * audioLevel;

  if (x > screenWidth) {
    x = -W;
    y = random(screenHeight / 3, 2 * screenHeight / 3);
  }
}

void Fish::reset(int screenW, int screenH)
{
  x         = -W;
  y         = random(screenH / 3, 2 * screenH / 3);
  speed     = random(10, 20) / 10.0f;
  sinOffset = random(0, 628) / 100.0f;
}

void Fish::drawTo(TFT_eSprite* dst)
{
  /* redraw the tiny sprite */
  sprite->fillSprite(0);

  const int cx = W / 2, cy = H / 2;

  /* Use bodyColor directly (no channel swap) */
  sprite->fillCircle (cx, cy,  8, bodyColor);
  sprite->fillTriangle(cx -8, cy,
                       cx -16, cy -4,
                       cx -16, cy +4,
                       bodyColor);
  sprite->fillCircle (cx + 4, cy -2, 2, tft->color565(0,0,0));

  /* copy onto the destination canvas with colour 0 = transparent */
  sprite->pushToSprite(dst, (int)x, (int)y, 0); 
}
