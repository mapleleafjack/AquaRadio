#ifndef BUBBLE_H
#define BUBBLE_H

#include <TFT_eSPI.h>
#include <Arduino.h>

class Bubble {
  public:
    // Constructor: requires a pointer to the TFT display and screen dimensions.
    Bubble(TFT_eSPI* tft, int screenWidth, int screenHeight);
    ~Bubble();
    static const int MAX_BUBBLES = 10;  // Maximum number of active bubbles

    // Call this in your loop() to update and draw bubbles at ~60 FPS.
    void run();
    void setUserMax(uint8_t m) { userMax = constrain(m, 1, MAX_BUBBLES); }
    void drawTo(TFT_eSprite* dst);

  private:
    // A structure for each bubble's properties.
    typedef struct {
      float x;           // Horizontal position
      float y;           // Vertical position
      float speed;       // Upward speed in pixels per frame
      float radius;      // Bubble radius (size)
      uint16_t color;    // Color for the bubble outline
      float shinePhase;  // Phase for the shimmering highlight
      bool active;       // Is this bubble active?
    } Bubble_t;


    Bubble_t bubbles[MAX_BUBBLES];      // Bubble pool
    
    uint8_t userMax = MAX_BUBBLES;

    TFT_eSPI* tft;         // Pointer to the main TFT display
    int screenWidth;
    int screenHeight;

    // The off‑screen sprite to draw bubbles onto.
    TFT_eSprite* bubbleSprite;

    // Helper functions
    void addBubble();
    void updateBubbles();
    void drawBubbles();
};

#endif  // BUBBLE_H
