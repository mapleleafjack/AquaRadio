#pragma once
#include <stdint.h>
#include <TFT_eSPI.h> // Include the TFT_eSPI library

// Convert hue (0-359), optional saturation and value, to RGB565 using TFT's color565
uint16_t hueTo565(TFT_eSPI* tft, float hue, float s = 1.0f, float v = 1.0f);

// Convert HSV (0-359, 0-1, 0-1) to RGB (0-255)
void hsvToRgb(float h, float s, float v, uint8_t& r, uint8_t& g, uint8_t& b);
