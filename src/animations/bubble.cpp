#include "bubble.h"
#include <Arduino.h>
#include <math.h>

Bubble::Bubble(TFT_eSPI* tft, int screenWidth, int screenHeight) {
  this->tft = tft;
  this->screenWidth = screenWidth;
  this->screenHeight = screenHeight;

  // Initialize all bubbles as inactive.
  for (int i = 0; i < MAX_BUBBLES; i++) {
    bubbles[i].active = false;
  }
  
  // Create an off‑screen sprite with 8-bit color depth to support transparency.
  bubbleSprite = new TFT_eSprite(tft);
  bubbleSprite->setColorDepth(8);
  bubbleSprite->createSprite(screenWidth, screenHeight);
  // Fill with 0 which is the default transparent color in 8-bit sprites.
  bubbleSprite->fillSprite(0);
  bubbleSprite->setSwapBytes(true);
}

Bubble::~Bubble() {
  if (bubbleSprite) {
    bubbleSprite->deleteSprite();
    delete bubbleSprite;
  }
}

void Bubble::addBubble() {
  // Find an available slot and initialize a bubble.
  for (int i = 0; i < userMax; ++i) {
    if (!bubbles[i].active) {
      bubbles[i].active = true;
      bubbles[i].x = random(0, screenWidth);
      // Start a little below the bottom edge for a natural entrance.
      bubbles[i].y = screenHeight + random(0, 20);
      bubbles[i].radius = random(5, 15);
      // Upward speed between 1.0 and 3.0 pixels per update.
      bubbles[i].speed = random(10, 30) / 10.0;
      // Light blueish outline color.
      bubbles[i].color = tft->color565(200, 200, 255);
      // Randomize initial shine phase.
      bubbles[i].shinePhase = random(0, 628) / 100.0;
      break;  // Only add one bubble per call.
    }
  }
}

void Bubble::updateBubbles() {
  // With a 10% chance each frame, add a new bubble.
  if (random(0, 100) < 10) {
    addBubble();
  }
  
  // Update each active bubble.
  for (int i = 0; i < MAX_BUBBLES; i++) {
    if (bubbles[i].active) {
      // Move upward.
      bubbles[i].y -= bubbles[i].speed;
      // Increment shine phase for shimmering effect.
      bubbles[i].shinePhase += 0.1;
      // Deactivate bubble if it has left the top of the screen.
      if (bubbles[i].y + bubbles[i].radius < 0) {
        bubbles[i].active = false;
      }
    }
  }
}

void Bubble::drawBubbles() {
  // Clear the bubble sprite to transparent.
  bubbleSprite->fillSprite(0);
  
  // Draw each active bubble.
  for (int i = 0; i < MAX_BUBBLES; i++) {
    if (bubbles[i].active) {
      // Draw the bubble outline.
      bubbleSprite->drawCircle(bubbles[i].x, bubbles[i].y, bubbles[i].radius, bubbles[i].color);
      
      // Compute a highlight position for a shimmering effect using sin/cos modulation.
      int highlightOffset = bubbles[i].radius / 2;
      int offsetX = (int)(sin(bubbles[i].shinePhase) * (bubbles[i].radius / 4));
      int offsetY = (int)(-cos(bubbles[i].shinePhase) * (bubbles[i].radius / 4));
      int highlightX = bubbles[i].x - highlightOffset + offsetX;
      int highlightY = bubbles[i].y - highlightOffset + offsetY;
      // The highlight is roughly 30% of the bubble's radius.
      int highlightRadius = (int)(bubbles[i].radius * 0.3);
      
      bubbleSprite->fillCircle(highlightX, highlightY, highlightRadius, tft->color565(255, 255, 255));
    }
  }
  // Push the bubble sprite to the TFT display. Because the sprite is using transparency,
  // only the bubble graphics are rendered on top of the existing background.
  bubbleSprite->pushSprite(0, 0);
}

void Bubble::drawTo(TFT_eSprite* dst) {
  // same loop as drawBubbles(), but render INTO dst directly
  for (int i = 0; i < MAX_BUBBLES; i++) {
    if (!bubbles[i].active) continue;
    // outline
    dst->drawCircle(bubbles[i].x, bubbles[i].y,
                    bubbles[i].radius, bubbles[i].color);
    // shimmer highlight
    int off = bubbles[i].radius/2;
    int ox  = int(sin(bubbles[i].shinePhase)*(bubbles[i].radius/4));
    int oy  = int(-cos(bubbles[i].shinePhase)*(bubbles[i].radius/4));
    int r   = int(bubbles[i].radius*0.3);
    dst->fillCircle(bubbles[i].x-off+ox,
                    bubbles[i].y-off+oy,
                    r, tft->color565(255,255,255));
  }
}

void Bubble::run() {
  updateBubbles();
  // drawBubbles();
}
