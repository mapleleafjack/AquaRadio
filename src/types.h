#pragma once
#include <cstdint>

/* ── High-level state machines ───────────────────── */
enum class UiState : uint8_t {
    Display,
    Menu,
    AdjustVolume,
    AdjustBrightness,
    AdjustStation,
    AdjustVisValue
};

enum class VisKind : uint8_t {
    DNA,
    Aquarium,
    Bands,
    Clock,
    Rainbow,
    RobotFace
};

/* ── Forward reference to the gain scalar owned by main.cpp ── */
extern float gVisGain;              // defined in main.cpp

/* ── Generic descriptor for any adjustable parameter ───────── */
struct VisSetting {
    const char* name;
    float*      value;
    float       step;
    float       min;
    float       max;
};

/* ── Radio-station catalogue (defined in types.cpp) ─────────── */
extern const char* kStationNames[];
extern const char* kStationURLs[];
extern const int   kStationCount;

/* ── Input-tuning constants (defined in types.cpp) ──────────── */
extern const float kVolStep;
extern const float kVolMin;
extern const float kVolMax;
extern const int   kBrStep;
extern const int   kDetent;
constexpr int       kVisBuffer = 32;

/* ── DNA visual-specific settings (defined in main.cpp) ─────── */
extern VisSetting  dnaSettings[];
extern const int   kDnaSettingsCount;

// Additional DNA settings
extern float gHelixRot; // already defined in main.cpp
extern uint16_t gDnaColor; // Add this in main.cpp if you want color control

// Additional Aquarium settings
extern float gFishCount; // Change this to match main.cpp: was int, now float for menu compatibility
extern uint16_t gFishColor; // Add this in main.cpp if you want color control

// Shared audio-reactive sensitivity (used by DNA, Aquarium, Bars)
extern float gSensitivity;

// Aquarium base fish speed
extern float gFishSpeed;

// Additional Bars settings
extern VisSetting  barsSettings[];
extern const int   kBarsSettingsCount;
extern float gBarsHue;
extern float gBarsCount;
extern float gBarsRefreshMs;
