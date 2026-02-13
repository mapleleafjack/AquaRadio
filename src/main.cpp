/**********************************************************************
 *  AquaRadio – web-radio + visualisations
 *
 *  Architecture:
 *    ALWAYS-ON (background):  AudioManager (core 0), WiFi, NTP, encoder HW
 *    SCREEN OWNER (one at a time on core 1):
 *      Vis  – one of DNA / Aquarium / Bars / Clock / Rainbow
 *      Menu – scrollable list
 *      Adjust – single-value editor (volume, brightness, station, vis param)
 *    Transitions happen ONLY at the top of loop().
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
#include <HTTPClient.h>
#include <ArduinoJson.h>

AudioManager audioMgr;

/* ── Visualisations ────────────────────────────────── */
#include "animations/dna.h"
#include "animations/aquarium.h"
#include "animations/bars.h"
#include "animations/clock.h"
#include "animations/rainbow.h"
#include "animations/robot_face.h"

/* ── Menu & shared types ───────────────────────────── */
#include "MenuManager.h"

/* ── Wi-Fi credentials ─────────────────────────────── */
static const char* kSsid     = "Onestream_28F4";
static const char* kPassword = "87650487";

/* ── TTS server (local Python proxy) ─────────────── */
const char* kTtsServerHost = "192.168.1.102";
const int   kTtsServerPort = 5123;

/* ── Playback state ───────────────────────────────── */
AudioOutputI2S* gAudioOut  = nullptr;

/* ── App-wide mutable state (persists to NVS) ─────── */
UiState gUiState      = UiState::Display;
VisKind gVisKind      = VisKind::DNA;
float   gVolume       = 0.25f;
int     gBrightness   = 255;
int     gStationIndex = 0;

float   gVisGain      = 1.0f;
float   gSensitivity  = 1.0f;
float   gFishSpeed    = 0.5f;
float   gBarsHue      = 200.0f;
int     gNumBands     = 8;
uint16_t gBandsColor  = 0x001F;

/* ── RobotFace adjustable settings ─ */
float   gRoboEyeSize   = 28.0f;
float   gRoboEyeSpace  = 8.0f;
float   gRoboEyeRadius = 6.0f;
float   gRoboMood      = 3.0f;   // 0=default, 1=tired, 2=angry, 3=happy
float   gRoboEyeHue    = 180.0f; // cyan by default

VisSetting robotFaceSettings[] = {
    { "Eye size",    &gRoboEyeSize,   2.0f, 10.0f, 50.0f },
    { "Eye spacing", &gRoboEyeSpace,  2.0f, 2.0f,  30.0f },
    { "Corner rnd",  &gRoboEyeRadius, 1.0f, 0.0f,  20.0f },
    { "Eye color",   &gRoboEyeHue,   10.0f, 0.0f, 350.0f },
    { "Mood",        &gRoboMood,      1.0f, 0.0f,  3.0f  },
};
const int kRobotFaceSettingsCount = sizeof(robotFaceSettings) / sizeof(robotFaceSettings[0]);

/* ── DNA visual adjustable array ─ */
VisSetting dnaSettings[] = {
    { "Sensitivity",  &gSensitivity, 0.1f, 0.1f, 3.0f },
    { "Rotation",     &gHelixRot,    1.0f, -180.0f, 180.0f },
};
const int kDnaSettingsCount = sizeof(dnaSettings) / sizeof(dnaSettings[0]);

/* ── Vis instance pointers (only one non-null at a time) ── */
std::unique_ptr<DNA>          dna;
std::unique_ptr<Aquarium>     aquarium;
static std::unique_ptr<Bars>         bars;
static std::unique_ptr<DigitalClock> digitalClock;
static std::unique_ptr<Rainbow>      rainbow;
std::unique_ptr<RobotFace>    robotFace;

float    gHelixRot    = 0.0f;
uint16_t gDnaColor    = 0xFFFF;
float    gFishCount   = 8.0f;
float    gFishHue     = 120.0f;
float    gBgHue       = 0.0f;
uint16_t gFishColor   = 0x07E0;
uint16_t gFishBgColor = 0x0000;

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

/* ── FFT / audio analysis ─────────────────────────── */
constexpr int   FFT_SAMPLES       = 128;
constexpr int   kTestVisBuffer    = 32;
constexpr float FFT_SAMPLING_FREQ = 4000.0f;
static AudioAnalyzer audioAnalyzer(FFT_SAMPLES, 16, FFT_SAMPLING_FREQ, true);

/* ── Screen transition state ──────────────────────── */
static UiState  sPrevUiState  = (UiState)255;   // sentinel: force first enter
static VisKind  sLoadedVis    = (VisKind)255;    // sentinel: nothing loaded
static std::vector<FishState> savedFishStates;

/* ── WiFi reconnection state ─────────────────────── */
static uint32_t sLastWiFiCheck = 0;
static const uint32_t kWiFiCheckMs = 5000;  // check every 5 seconds

/* ── Forward decls ────────────────────────────────── */
static void loadSettings();
void setupDisplay();
void setupPeripherals();
void setupBacklight();
void setupWiFi();
void handleInput();
void pushSampleToAnalyzer(int16_t sample);

// Screen lifecycle
static void leaveScreen(UiState old);
static void enterScreen(UiState next);
static void drawScreen();

// Vis management (called only during transitions)
static void freeVis();
static void loadVis();

/* =================================================== */
/* ── Background device poll task ──────────────────── */
static volatile bool gDevicePollEnabled = false;

static void devicePollTask(void* param) {
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(3000));
        if (!gDevicePollEnabled || !WiFi.isConnected()
            || audioMgr.isTTSBusy() || audioMgr.isPlaying()) continue;

        HTTPClient checkHttp;
        String url = String("http://") + kTtsServerHost + ":" + kTtsServerPort + "/device/check";
        checkHttp.begin(url);
        checkHttp.setTimeout(2000);
        int rc = checkHttp.GET();
        if (rc == 200) {
            String body = checkHttp.getString();
            JsonDocument doc;
            if (deserializeJson(doc, body) == DeserializationError::Ok && doc["pending"] == true) {
                Serial.println("[poll] Pending audio found, fetching...");
                checkHttp.end();
                audioMgr.requestFetchDevice();
            } else {
                checkHttp.end();
            }
        } else {
            checkHttp.end();
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.printf("[boot] Free heap: %u\n", ESP.getFreeHeap());

    prefs.begin("radio", false);
    loadSettings();

    setupWiFi();
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    Serial.println("[boot] NTP sync started");
    setupPeripherals();
    setupDisplay();
    setupBacklight();

    menuMgr.begin();
    audioMgr.begin();

    // Start background device poll task on core 0 (WiFi core)
    xTaskCreatePinnedToCore(devicePollTask, "devpoll", 4096, nullptr, 1, nullptr, 0);

    // Clear any encoder counts accumulated during boot
    encoder.clearCount();
    debSw.update();

    Serial.printf("[boot] Setup complete. %dx%d, heap=%u\n",
                  tft.width(), tft.height(), ESP.getFreeHeap());
}

/* =================================================== *
 *  MAIN LOOP – the only place transitions happen
 * =================================================== */
void loop() {
    /* 1. Handle transitions (safe point) */
    if (gUiState != sPrevUiState) {
        Serial.printf("[loop] transition %d -> %d, heap=%u\n",
                      (int)sPrevUiState, (int)gUiState, ESP.getFreeHeap());
        leaveScreen(sPrevUiState);
        enterScreen(gUiState);
        sPrevUiState = gUiState;
    }

    /* 2. Draw current screen frame + deferred menu/adjust redraws */
    drawScreen();
    menuMgr.drawIfDirty();

    /* 3. Read input (after draw so first frame is always visible) */
    handleInput();

    /* 4. Process pending audio requests (non-blocking) */
    audioMgr.poll();

    /* 5. Deferred NVS save */
    menuMgr.saveIfDirty();

    /* 6. WiFi reconnection */
    if (millis() - sLastWiFiCheck >= kWiFiCheckMs) {
        sLastWiFiCheck = millis();
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("[wifi] disconnected, reconnecting...");
            WiFi.disconnect();
            WiFi.begin(kSsid, kPassword);
        }
    }

    /* 7. Feed WDT */
    yield();
}

/* ── Screen lifecycle ─────────────────────────────── */

static void leaveScreen(UiState old) {
    if (old == UiState::Display) {
        freeVis();
    }
    // Menu / Adjust screens have no teardown (no sprites to free)
}

static void enterScreen(UiState next) {
    tft.fillScreen(TFT_BLACK);
    switch (next) {
        case UiState::Display:
            loadVis();
            break;
        case UiState::Menu:
            menuMgr.drawCurrentMenu();
            break;
        case UiState::AdjustVolume:
            menuMgr.drawAdjustVolume();
            break;
        case UiState::AdjustBrightness:
            menuMgr.drawAdjustBrightness();
            break;
        case UiState::AdjustStation:
            menuMgr.drawAdjustStation();
            break;
        case UiState::AdjustVisValue:
            menuMgr.drawAdjustVisValue();
            break;
    }
}

/* ── Vis management ───────────────────────────────── */

static void freeVis() {
    gDevicePollEnabled = false;
    if (aquarium) savedFishStates = aquarium->getFishStates();
    dna.reset();
    aquarium.reset();
    bars.reset();
    digitalClock.reset();
    rainbow.reset();
    robotFace.reset();
    sLoadedVis = (VisKind)255;
    Serial.printf("[vis] freed, heap=%u\n", ESP.getFreeHeap());
}

static void loadVis() {
    if (sLoadedVis == gVisKind) return;
    // Free any leftover (shouldn't happen but defensive)
    dna.reset(); aquarium.reset(); bars.reset();
    digitalClock.reset(); rainbow.reset(); robotFace.reset();

    Serial.printf("[vis] loading %d, heap=%u\n", (int)gVisKind, ESP.getFreeHeap());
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
        case VisKind::RobotFace:
            if (audioMgr.isPlaying()) audioMgr.requestStop();
            robotFace.reset(new RobotFace(&tft, tft.width(), tft.height()));
            gDevicePollEnabled = true;
            break;
        default: break;
    }
    sLoadedVis = gVisKind;
    Serial.printf("[vis] loaded %d, heap=%u\n", (int)gVisKind, ESP.getFreeHeap());
}

/* ── Draw current screen (called every loop) ──────── */

static void drawScreen() {
    switch (gUiState) {
        case UiState::Display: {
            // Ensure vis is loaded (handles vis-kind changes from menu)
            if (sLoadedVis != gVisKind) {
                freeVis();
                tft.fillScreen(TFT_BLACK);
                loadVis();
            }

            static float levels[kTestVisBuffer] = {0};
            static float dnaLevels[32] = {0};
            int safeNumBands = constrain(gNumBands, 1, 32);
            float idleFill = (gVisKind == VisKind::DNA) ? 1.0f : 0.0f;
            audioMgr.getLevels(levels, safeNumBands, 0.07f, idleFill);

            for (int i = 0; i < safeNumBands; ++i)
                levels[i] *= gSensitivity;

            for (int i = 0; i < 32; ++i) {
                float pos = (float)i * (safeNumBands - 1) / 31.0f;
                int idx = constrain((int)pos, 0, safeNumBands - 1);
                float frac = pos - idx;
                float v0 = levels[idx];
                float v1 = (idx < safeNumBands - 1) ? levels[idx + 1] : levels[idx];
                dnaLevels[i] = v0 + (v1 - v0) * frac;
            }

            static uint32_t lastFrame = 0;
            uint32_t nowMs = millis();
            if (nowMs - lastFrame < 33) break; // 30fps cap
            lastFrame = nowMs;

            if (gVisKind == VisKind::DNA && dna) {
                dna->run(gHelixRot, 1.4f, 1.2f, dnaLevels);
            } else if (gVisKind == VisKind::Aquarium && aquarium) {
                float avgLevel = 0.0f;
                for (int i = 0; i < safeNumBands; ++i) avgLevel += levels[i];
                avgLevel /= safeNumBands;
                aquarium->setSpeedMultiplier(gFishSpeed);
                aquarium->setAudioLevel(avgLevel);
                aquarium->run();
            } else if (gVisKind == VisKind::Clock && digitalClock) {
                digitalClock->run();
            } else if (gVisKind == VisKind::Rainbow && rainbow) {
                rainbow->run();
            } else if (gVisKind == VisKind::Bands && bars) {
                audioAnalyzer.update();
                const float* bands = audioAnalyzer.getBands();
                if (bands && audioAnalyzer.getNumBands() == (size_t)safeNumBands
                    && safeNumBands <= 32) {
                    bars->draw(levels);
                }
            } else if (gVisKind == VisKind::RobotFace && robotFace) {
                // Feed audio level to robot face for mouth animation
                float avgLevel = 0.0f;
                for (int i = 0; i < safeNumBands; ++i) avgLevel += levels[i];
                avgLevel /= safeNumBands;
                robotFace->setAudioLevel(avgLevel);
                robotFace->applySettings();
                robotFace->setLoading(audioMgr.isTTSBusy() && !audioMgr.isPlaying());
                // Trigger greeting on first load
                if (robotFace->greetingRequested() && WiFi.isConnected()
                    && !audioMgr.isPlaying() && !audioMgr.isTTSBusy()) {
                    robotFace->clearGreetingRequest();
                    audioMgr.requestChat("Say hello and introduce yourself!");
                }
                // Apply mood from last server response
                const char* mood = audioMgr.getLastMood();
                if (mood[0] != '\0') {
                    robotFace->setMoodFromString(mood);
                }
                // Polling handled by background task (devicePollTask)
                robotFace->run();
            }
            break;
        }
        // Menu and Adjust screens: drawing handled by menuMgr.drawIfDirty()
        default:
            break;
    }
}

/* ── Input handling ───────────────────────────────── */

void handleInput() {
    debSw.update();
    bool down = !debSw.read();
    uint32_t nowMs = millis();

    static uint32_t pressStart = 0;
    static bool     longDone   = false;
    bool isShort = false, isLong = false;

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
    if (det)           menuMgr.onEncoderDetents(det);
}

/* ── Setup helpers ────────────────────────────────── */

void setupDisplay() {
    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);

    // Draw octopus logo (64x64) centered
    int cx = tft.width()/2 - 32;
    int cy = tft.height()/2 - 32;
    tft.setSwapBytes(true);
    tft.pushImage(cx, cy, 64, 64, octopus_cute);
    tft.setSwapBytes(false);
    delay(1200);
    tft.fillScreen(TFT_BLACK);
    Serial.println("[boot] Display ready");
}

void setupPeripherals() {
    debSw.attach(25, INPUT_PULLUP);
    debSw.interval(15);
    encoder.attachFullQuad(26, 27);
    encoder.clearCount();
}

void setupBacklight() {
    ledcSetup(0, 5000, 8);
    ledcAttachPin(32, 0);
    ledcWrite(0, gBrightness);
}

void setupWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(kSsid, kPassword);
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
    gFishColor    = quantize565to332(&tft, hueTo565(&tft, gFishHue, 1.0f, 1.0f));
    gFishBgColor  = quantize565to332(&tft, hueTo565(&tft, gBgHue, 1.0f, 1.0f));
    gHelixRot     = prefs.getFloat("helixrot", 0.0f);
    gSensitivity  = prefs.getFloat("sens", 1.0f);
    gFishSpeed    = prefs.getFloat("fishspd", 0.5f);
    gBarsHue      = prefs.getFloat("barshue", 200.0f);
    gBandsColor   = hueTo565(&tft, gBarsHue);
    gNumBands     = prefs.getInt("numbands", 16);
    gRoboEyeSize  = prefs.getFloat("robosz",   28.0f);
    gRoboEyeSpace = prefs.getFloat("robospc",  8.0f);
    gRoboEyeRadius= prefs.getFloat("robornd",  6.0f);
    gRoboMood     = prefs.getFloat("robomood", 3.0f);
    gRoboEyeHue   = prefs.getFloat("robohue",  180.0f);
}

void pushSampleToAnalyzer(int16_t sample) {
    audioAnalyzer.pushSample(sample);
}
