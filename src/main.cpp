/**********************************************************************
 *  DNA_Demo_FRT_Stream_V4_4_persistent – web-radio + DNA / Aquarium
 *********************************************************************/

#include "types.h" 
#include <WiFi.h>
#include <TFT_eSPI.h>
#include <Bounce2.h>
#include <ESP32Encoder.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <memory>
#include "utils.h"
#include "Icons.h"
#include "arduinoFFT.h"
#include "enumsFFT.h"
#include "audio_analyzer.h"
#include "audio_output_fft.h"

/* ── Audio ─────────────────────────────────────────── */
#include "AudioFileSourceICYStream.h"
#include "AudioGeneratorMP3.h"
#include "AudioOutputI2S.h"
#include "AudioManager.h"

AudioManager audioMgr;

/* ── Visualisations ────────────────────────────────── */
#include "animations/dna.h"
#include "animations/aquarium.h"
#include "animations/bars.h"

/* ── Menu & shared types ───────────────────────────── */
#include "MenuManager.h"

/* ── Wi-Fi credentials ─────────────────────────────── */
static const char* kSsid     = "Onestream_28F4";
static const char* kPassword = "87650487";

/* ── Playback state ───────────────────────────────── */
volatile bool   gIsPlaying = false;
volatile bool   gStopFlag  = false;
AudioOutputI2S* gAudioOut  = nullptr;

/* ── App-wide mutable state (persists to NVS) ─────── */
UiState gUiState      = UiState::Display;
VisKind gVisKind      = VisKind::DNA;
float   gVolume       = 0.25f;
int     gBrightness   = 255;
int     gStationIndex = 0;

/*  **global gain scalar required by dnaSettings (extern in types.h)** */
float   gVisGain      = 1.0f; // No hardcoded 2.5f default, will be set by preferences
float   gBarsHue      = 200.0f; // Default blue hue for bars
int     gNumBands     = 8;   // Dynamic band count, default 16
uint16_t gBandsColor  = 0x001F; // default blue, 16-bit RGB565

/* ── DNA visual adjustable array (now with rotation and color) ─ */
VisSetting dnaSettings[] = {
    { "Height gain", &gVisGain, 0.1f, 0.5f, 5.0f },
    { "Rotation", &gHelixRot, 1.0f, -180.0f, 180.0f },
    { "Bars color", &gBarsHue, 1.0f, 0.0f, 359.0f }, // Bar color (hue)
    // For color, you may want a separate menu or use an int/float for hue
};
const int kDnaSettingsCount = sizeof(dnaSettings) / sizeof(dnaSettings[0]);

/* ── Pointers to visualiser instances (global so MenuManager can reset) */
std::unique_ptr<DNA>      dna;
std::unique_ptr<Aquarium> aquarium;
static std::unique_ptr<Bars> bars;
float  gHelixRot = 0.0f;           // rotation offset for DNA when stopped
uint16_t gDnaColor = 0xFFFF;      // default white, 16-bit RGB565
float gFishCount = 8.0f;               // default number of fishes (was int)
float gFishHue = 120.0f;               // default green hue
float gBgHue = 0.0f;                   // default black (hue doesn't matter for black)
uint16_t gFishColor = 0x07E0;          // default green, 16-bit RGB565
uint16_t gFishBgColor = 0x0000;        // default black background

/* ── Aquarium visual adjustable array (number of fishes, color) ─ */
VisSetting aquariumSettings[] = {
    { "Fish count", &gFishCount, 1.0f, 1.0f, 32.0f },
    { "Fish color", &gFishHue, 1.0f, 0.0f, 359.0f },
    { "Background color", &gBgHue, 1.0f, 0.0f, 359.0f },
};
const int kAquariumSettingsCount = sizeof(aquariumSettings) / sizeof(aquariumSettings[0]);

/* ── Framework objects ────────────────────────────── */
TFT_eSPI     tft;
Preferences  prefs;
Bounce       debSw;
ESP32Encoder encoder;

/* ── Menu manager ─────────────────────────────────── */
VisSetting* gCurrVisSettings = dnaSettings;
int         gCurrVisSetCount = kDnaSettingsCount;

MenuManager menuMgr(
    tft, prefs,
    gUiState, gVisKind,
    gVolume, gBrightness, gStationIndex,
    gVisGain, gCurrVisSettings, gCurrVisSetCount );

/* ── Forward decls ────────────────────────────────── */
static void loadSettings();
void setupDisplay();
void setupPeripherals();
void setupWiFi();
void setupVisualisations();
void handleInput();
void updateVisualisation();
void pushSampleToAnalyzer(int16_t sample);

/* =================================================== */
void setup() {
    Serial.begin(115200);
    delay(100);

    prefs.begin("radio", false);
    loadSettings();
    audioMgr.setVisGain(gVisGain); // Ensure AudioManager uses the loaded gain

    setupWiFi();
    setupPeripherals();
    setupDisplay();
    setupVisualisations();

    menuMgr.begin();
    audioMgr.begin();
}

/* =================================================== */
void loop() {
    handleInput();
    updateVisualisation();
}

void setupDisplay() {
    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);
    // Draw octopus logo (64x64) centered
    int cx = tft.width()/2 - 32;
    int cy = tft.height()/2 - 32;
    tft.setSwapBytes(true);
    tft.pushImage(cx, cy, 64, 64, octopus_cute);
    delay(1200); // Show logo for 1.2 seconds
}

void setupPeripherals() {
    debSw.attach(25, INPUT_PULLUP);
    debSw.interval(15);
    encoder.attachFullQuad(26, 27);
    encoder.clearCount();
    ledcSetup(0, 5000, 8);
    ledcAttachPin(32, 0);
    ledcWrite(0, gBrightness);
}

void setupWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(kSsid, kPassword);
}

constexpr int FFT_SAMPLES = 128;
constexpr int kTestVisBuffer = 32; // Always allocate max, use gNumBands at runtime
constexpr float FFT_SAMPLING_FREQ = 4000.0f;
static AudioAnalyzer audioAnalyzer(FFT_SAMPLES, 16, FFT_SAMPLING_FREQ, true); // Will be re-initialized

void setupVisualisations() {
    dna.reset(new DNA(&tft, tft.width(), tft.height()));
    aquarium.reset(new Aquarium(&tft, tft.width(), tft.height(), gFishBgColor, (uint8_t)gFishCount));
    aquarium->setFishBodyColor(gFishColor);
    aquarium->setBackgroundColor(gFishBgColor);
    bars.reset(new Bars(&tft, tft.width(), tft.height(), gNumBands)); // Use gNumBands
    gBandsColor = hueTo565(&tft, gBarsHue);
    bars->setBarColor(gBandsColor);
    bars->setBgColor(gFishBgColor); // Optionally use aquarium bg color for consistency
    bars->forceClearOnNextDraw(); // Ensure background is cleared on visualiser switch
    audioAnalyzer = AudioAnalyzer(FFT_SAMPLES, gNumBands, FFT_SAMPLING_FREQ, true); // Re-init analyzer
}

void handleInput() {
    debSw.update();
    bool down = !debSw.read();
    uint32_t nowMs = millis();

    static uint32_t pressStart = 0;
    static bool     longDone   = false;
    bool isShort = false, isLong = false;

    static int prevStationIndex = gStationIndex;
    if (gStationIndex != prevStationIndex) {
        audioMgr.stop();
        audioMgr.play(gStationIndex, gVolume);
        prevStationIndex = gStationIndex;
    }

    if (down && pressStart == 0) { pressStart = nowMs; longDone = false; }
    if (down && !longDone && nowMs - pressStart >= 1000) { longDone = true; isLong = true; }
    if (!down && pressStart) {
        if (!longDone && nowMs - pressStart < 1000) isShort = true;
        pressStart = 0;
    }

    static long prevCnt = 0;
    long nowCnt = encoder.getCount();
    int  det    = int((nowCnt - prevCnt) / kDetent);
    prevCnt    += det * kDetent;

    if (isLong)        menuMgr.onLongPress();
    else if (isShort)  menuMgr.onShortClick();
    if (det) {
        menuMgr.onEncoderDetents(det);
    }
}

void updateVisualisation() {
    if (gUiState != UiState::Display) {
        // Do not update visuals or audio levels when not in display mode (e.g., menu open)
        return;
    }
    static float levels[kTestVisBuffer] = {1};
    static float dnaLevels[32] = {1}; 
    static float idleBands[32] = {0.2f}; // Ensure at least 32, but use gNumBands at runtime
    // Defensive: clamp gNumBands to buffer size
    int safeNumBands = gNumBands;
    if (safeNumBands > 32) safeNumBands = 32;
    if (safeNumBands < 1) safeNumBands = 1;
    audioMgr.getLevels(levels, safeNumBands, 0.07f, 1.0f); // Use safeNumBands

    for (int i = 0; i < 32; ++i) {
        float pos = (float)i * (safeNumBands - 1) / 31.0f;
        int idx = (int)pos;
        float frac = pos - idx;
        // Defensive: clamp idx
        if (idx < 0) idx = 0;
        if (idx >= safeNumBands) idx = safeNumBands - 1;
        float v0 = levels[idx];
        float v1 = (idx < safeNumBands - 1) ? levels[idx + 1] : levels[idx];
        dnaLevels[i] = v0 + (v1 - v0) * frac;
    }
    static uint32_t lastFrame = 0;
    uint32_t nowMs = millis();
    if (nowMs - lastFrame >= 33) { // 30fps max
        lastFrame = nowMs;
        if (gVisKind == VisKind::DNA) {
            if (dna) dna->run(gHelixRot, 1.4f, 1.2f, dnaLevels);
        } else if (gVisKind == VisKind::Aquarium) {
            if (aquarium) aquarium->run();
        } else if (gVisKind == VisKind::Bands) {
            audioAnalyzer.update();
            const float* bands = audioAnalyzer.getBands();
            size_t analyzerBands = audioAnalyzer.getNumBands();
            if (bars && bands && analyzerBands == safeNumBands) {
                if (audioMgr.isPlaying()) {
                    bars->draw(bands);
                } else {
                    // Defensive: only pass idleBands if safeNumBands <= 32
                    if (safeNumBands <= 32) {
                        bars->draw(idleBands);
                    }
                }
            }
        }
    }
}

/* ── Load persistent settings ─────────────────────── */
static void loadSettings() {
    gVolume       = prefs.getFloat("volume",   gVolume);
    gBrightness   = prefs.getInt(  "bright",   gBrightness);
    gStationIndex = prefs.getInt(  "station",  gStationIndex);
    gVisKind      = static_cast<VisKind>(prefs.getUChar("viskind", uint8_t(gVisKind)));
    float visGainDefault = 1.0f;
    gVisGain = prefs.isKey("visgain") ? prefs.getFloat("visgain", visGainDefault) : visGainDefault;
    gFishCount    = prefs.getFloat("fishcount", 8.0f);
    gFishHue      = prefs.getFloat("fishhue", 120.0f);
    gBgHue        = prefs.getFloat("bghue", 0.0f);
    // Use TFT's color565 for fish color, matching menu preview (no swap needed)
    uint8_t r, g, b;
    hsvToRgb(gFishHue, 1.0f, 1.0f, r, g, b);
    gFishColor    = tft.color565(r, g, b);
    hsvToRgb(gBgHue, 1.0f, 1.0f, r, g, b);
    gFishBgColor  = tft.color565(r, g, b);
    gHelixRot     = prefs.getFloat("helixrot", 0.0f);
    gBarsHue      = prefs.getFloat("barshue", 200.0f);
    gBandsColor   = hueTo565(&tft, gBarsHue);
    gNumBands     = prefs.getInt("numbands", 16);
}


/* When bands color changes, update color and persist */
void onBandsColorChanged() {
    gBandsColor = hueTo565(&tft, gBarsHue);
    prefs.putFloat("barshue", gBarsHue);
    if (bars) {
        bars->setBarColor(gBandsColor);
        bars->forceClearOnNextDraw(); // Clear background when color changes
    }
}

void pushSampleToAnalyzer(int16_t sample) {
    // Only buffer the sample for FFT, do not log or do heavy work here!
    audioAnalyzer.pushSample(sample);
}
