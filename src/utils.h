#pragma once
#include <stdint.h>
#include <TFT_eSPI.h> // Include the TFT_eSPI library

// Convert hue (0-359), optional saturation and value, to RGB565 using TFT's color565
uint16_t hueTo565(TFT_eSPI* tft, float hue, float s = 1.0f, float v = 1.0f);

// Convert HSV (0-359, 0-1, 0-1) to RGB (0-255)
void hsvToRgb(float h, float s, float v, uint8_t& r, uint8_t& g, uint8_t& b);

// Quantize RGB565 to 8-bit 332 palette and back to RGB565
// This gives the actual color that an 8-bit sprite will render
inline uint16_t quantize565to332(TFT_eSPI* tft, uint16_t c) {
    // Extract RGB from 565
    uint8_t r = (c >> 11) & 0x1F;
    uint8_t g = (c >> 5)  & 0x3F;
    uint8_t b =  c        & 0x1F;
    // Quantize to 332: R 3-bit, G 3-bit, B 2-bit
    r = (r >> 2) << 2; // keep top 3 bits of 5
    g = (g >> 3) << 3; // keep top 3 bits of 6
    b = (b >> 3) << 3; // keep top 2 bits of 5
    return (r << 11) | (g << 5) | b;
}
