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
#include "animations/clock.h"
#include "animations/rainbow.h"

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
float   gSensitivity  = 1.0f; // Shared audio-reactive sensitivity (0.1 – 3.0)
float   gFishSpeed    = 0.5f; // Aquarium base fish speed (lower default)
float   gBarsHue      = 200.0f; // Default blue hue for bars
int     gNumBands     = 8;   // Dynamic band count, default 16
uint16_t gBandsColor  = 0x001F; // default blue, 16-bit RGB565

/* ── DNA visual adjustable array (now with rotation and color) ─ */
VisSetting dnaSettings[] = {
    { "Sensitivity",  &gSensitivity, 0.1f, 0.1f, 3.0f },
    { "Rotation",     &gHelixRot,    1.0f, -180.0f, 180.0f },
};
const int kDnaSettingsCount = sizeof(dnaSettings) / sizeof(dnaSettings[0]);

/* ── Pointers to visualiser instances (global so MenuManager can reset) */
std::unique_ptr<DNA>      dna;
std::unique_ptr<Aquarium> aquarium;
static std::unique_ptr<Bars> bars;
static std::unique_ptr<DigitalClock> digitalClock;
static std::unique_ptr<Rainbow> rainbow;
float  gHelixRot = 0.0f;           // rotation offset for DNA when stopped
uint16_t gDnaColor = 0xFFFF;      // default white, 16-bit RGB565
float gFishCount = 8.0f;               // default number of fishes (was int)
float gFishHue = 120.0f;               // default green hue
float gBgHue = 0.0f;                   // default black (hue doesn't matter for black)
uint16_t gFishColor = 0x07E0;          // default green, 16-bit RGB565
uint16_t gFishBgColor = 0x0000;        // default black background

/* ── Aquarium visual adjustable array ─ */
VisSetting aquariumSettings[] = {
    { "Sensitivity",  &gSensitivity, 0.1f, 0.1f, 3.0f },
    { "Fish speed",   &gFishSpeed,   0.1f, 0.1f, 2.0f },
    { "Fish count",   &gFishCount,   1.0f, 1.0f, 32.0f },
    { "Fish color",   &gFishHue,     1.0f, 0.0f, 359.0f },
    { "Bg color",     &gBgHue,       1.0f, 0.0f, 359.0f },
};
const int kAquariumSettingsCount = sizeof(aquariumSettings) / sizeof(aquariumSettings[0]);

/* ── Bars visual adjustable array ─ */
float gBarsCount = 8.0f;
float gBarsRefreshMs = 10.0f;
VisSetting barsSettings[] = {
    { "Sensitivity",  &gSensitivity, 0.1f, 0.1f, 3.0f },
    { "Bar color",    &gBarsHue,     1.0f, 0.0f, 359.0f },
};
const int kBarsSettingsCount = sizeof(barsSettings) / sizeof(barsSettings[0]);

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
void setupBacklight();
void setupWiFi();
void ensureVis();
void handleInput();
void updateVisualisation();
void pushSampleToAnalyzer(int16_t sample);

/* =================================================== */
void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.printf("[boot] Free heap: %u\n", ESP.getFreeHeap());

    prefs.begin("radio", false);
    loadSettings();
    // audioMgr.setVisGain(gVisGain); // Ensure AudioManager uses the loaded gain

    setupWiFi();
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    Serial.println("[boot] NTP sync started");
    setupPeripherals();
    setupDisplay();
    setupBacklight();
    ensureVis();

    menuMgr.begin();
    audioMgr.begin();
    
    Serial.println("Setup complete! Display should be initialized.");
    Serial.print("TFT width: ");
    Serial.println(tft.width());
    Serial.print("TFT height: ");
    Serial.println(tft.height());
}

/* =================================================== */
void loop() {
    handleInput();
    audioMgr.poll();
    menuMgr.saveIfDirty();
    updateVisualisation();
    yield();  // feed the WDT
}

void setupDisplay() {
    Serial.println("Initializing TFT display...");
    tft.init();
    Serial.println("TFT init done");
    
    tft.setRotation(1);
    Serial.println("Set rotation to 1 (landscape)");
    
    // Test with WHITE screen first - should be very obvious
    tft.fillScreen(TFT_WHITE);
    Serial.println("Filled screen with WHITE - should be visible!");
    delay(2000);
    
    tft.fillScreen(TFT_BLACK);
    Serial.println("Filled screen with black");
    
    // Test: Draw LARGE bright blocks across entire screen
    for (int i = 0; i < tft.width(); i += 40) {
        uint16_t color = (i / 40) % 3 == 0 ? TFT_RED : (i / 40) % 3 == 1 ? TFT_GREEN : TFT_BLUE;
        tft.fillRect(i, 0, 40, tft.height(), color);
    }
    Serial.println("Drew LARGE color test rectangles across full screen");
    
    delay(2000);
    
    tft.fillScreen(TFT_BLACK);
    
    // Draw octopus logo (64x64) centered
    int cx = tft.width()/2 - 32;
    int cy = tft.height()/2 - 32;
    tft.setSwapBytes(true);
    tft.pushImage(cx, cy, 64, 64, octopus_cute);
    tft.setSwapBytes(false);
    Serial.println("Drew octopus logo");
    
    delay(1200); // Show logo for 1.2 seconds
}

void setupPeripherals() {
    debSw.attach(25, INPUT_PULLUP);
    debSw.interval(15);
    encoder.attachFullQuad(26, 27);
    encoder.clearCount();
}

void setupBacklight() {
    // Must be called AFTER tft.init() so TFT_eSPI doesn't override pin 32
    ledcSetup(0, 5000, 8);
    ledcAttachPin(32, 0);
    ledcWrite(0, gBrightness);
    Serial.print("LED PWM brightness set to: ");
    Serial.println(gBrightness);
}

void setupWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(kSsid, kPassword);
}

constexpr int FFT_SAMPLES = 128;
constexpr int kTestVisBuffer = 32;
constexpr float FFT_SAMPLING_FREQ = 4000.0f;
static AudioAnalyzer audioAnalyzer(FFT_SAMPLES, 16, FFT_SAMPLING_FREQ, true);
static VisKind loadedVis = (VisKind)255; // sentinel: nothing loaded

static std::vector<FishState> savedFishStates;

void freeVis() {
    if (aquarium) savedFishStates = aquarium->getFishStates();
    dna.reset();
    aquarium.reset();
    bars.reset();
    digitalClock.reset();
    rainbow.reset();
    loadedVis = (VisKind)255;
    Serial.printf("[vis] freed, heap=%u\n", ESP.getFreeHeap());
}

void ensureVis() {
    if (loadedVis == gVisKind) return;
    Serial.printf("[vis] switching %d -> %d, heap=%u\n", (int)loadedVis, (int)gVisKind, ESP.getFreeHeap());

    // Free everything first
    dna.reset();
    aquarium.reset();
    bars.reset();
    digitalClock.reset();
    rainbow.reset();

    // Allocate only what's needed
    switch (gVisKind) {
        case VisKind::DNA:
            dna.reset(new DNA(&tft, tft.width(), tft.height()));
            break;
        case VisKind::Aquarium:
            aquarium.reset(new Aquarium(&tft, tft.width(), tft.height(), gFishBgColor, (uint8_t)gFishCount));
            aquarium->setFishBodyColor(gFishColor);
            aquarium->setBackgroundColor(gFishBgColor);
            if (!savedFishStates.empty()) {
                aquarium->setFishStates(savedFishStates);
                savedFishStates.clear();
            }
            break;
        case VisKind::Bands:
            bars.reset(new Bars(&tft, tft.width(), tft.height(), gNumBands));
            gBandsColor = hueTo565(&tft, gBarsHue);
            bars->setBarColor(gBandsColor);
            bars->setBgColor(gFishBgColor);
            bars->forceClearOnNextDraw();
            audioAnalyzer.reinit(FFT_SAMPLES, gNumBands, FFT_SAMPLING_FREQ, true);
            break;
        case VisKind::Clock:
            digitalClock.reset(new DigitalClock(&tft, tft.width(), tft.height()));
            break;
        case VisKind::Rainbow:
            rainbow.reset(new Rainbow(&tft, tft.width(), tft.height()));
            break;
        default:
            break;
    }
    loadedVis = gVisKind;
    tft.fillScreen(TFT_BLACK);
    Serial.printf("[vis] loaded %d, heap=%u\n", (int)gVisKind, ESP.getFreeHeap());
}

void handleInput() {
    debSw.update();
    bool down = !debSw.read();
    uint32_t nowMs = millis();

    static uint32_t pressStart = 0;
    static bool     longDone   = false;
    bool isShort = false, isLong = false;

    static int prevStationIndex = gStationIndex;
    if (gStationIndex != prevStationIndex && gUiState == UiState::Display) {
        audioMgr.requestPlay(gStationIndex, gVolume);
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
    static bool wasInMenu = false;
    if (gUiState != UiState::Display) {
        wasInMenu = true;
        return;
    }
    if (wasInMenu) {
        wasInMenu = false;
        if (digitalClock) digitalClock->invalidate();
        if (rainbow) rainbow->invalidate();
    }
    ensureVis();
    
    static uint32_t debugTimer = 0;
    if (millis() - debugTimer > 5000) {
        Serial.println("updateVisualisation running...");
        Serial.print("gVisKind: ");
        Serial.println((int)gVisKind);
        debugTimer = millis();
    }
    
    static float levels[kTestVisBuffer] = {0};
    static float dnaLevels[32] = {0}; 
    static float idleBands[32] = {0}; // Ensure at least 32, but use gNumBands at runtime
    // Defensive: clamp gNumBands to buffer size
    int safeNumBands = gNumBands;
    if (safeNumBands > 32) safeNumBands = 32;
    if (safeNumBands < 1) safeNumBands = 1;
    float idleFill = (gVisKind == VisKind::DNA) ? 1.0f : 0.0f;
    audioMgr.getLevels(levels, safeNumBands, 0.07f, idleFill);

    // Apply shared sensitivity to levels (no upper clamp — let sensitivity amplify)
    for (int i = 0; i < safeNumBands; ++i)
        levels[i] *= gSensitivity;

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
            if (aquarium) {
                float avgLevel = 0.0f;
                for (int i = 0; i < safeNumBands; ++i) avgLevel += levels[i];
                avgLevel /= safeNumBands;
                aquarium->setSpeedMultiplier(gFishSpeed);
                aquarium->setAudioLevel(avgLevel);
                aquarium->run();
            }
        } else if (gVisKind == VisKind::Clock) {
            if (digitalClock) digitalClock->run();
        } else if (gVisKind == VisKind::Rainbow) {
            if (rainbow) rainbow->run();
        } else if (gVisKind == VisKind::Bands) {
            audioAnalyzer.update();
            const float* bands = audioAnalyzer.getBands();
            size_t analyzerBands = audioAnalyzer.getNumBands();
            if (bars && bands && analyzerBands == safeNumBands) {
                    if (safeNumBands <= 32) {
                    bars->draw(levels);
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
    // Quantize to 332 palette so colors match the 8-bit aquarium canvas
    gFishColor    = quantize565to332(&tft, hueTo565(&tft, gFishHue, 1.0f, 1.0f));
    gFishBgColor  = quantize565to332(&tft, hueTo565(&tft, gBgHue, 1.0f, 1.0f));
    gHelixRot     = prefs.getFloat("helixrot", 0.0f);
    gSensitivity  = prefs.getFloat("sens", 1.0f);
    gFishSpeed    = prefs.getFloat("fishspd", 0.5f);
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
