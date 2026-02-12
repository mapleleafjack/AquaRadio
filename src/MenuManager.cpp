#include "MenuManager.h"
#include <functional>
#include <Arduino.h>           // for constrain()
#include <WiFi.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "AudioOutputI2S.h"
#include "AudioManager.h"
#include "utils.h"

// forward-declared in main.cpp
extern AudioManager audioMgr;

// Also need access to the aquarium instance
#include "animations/aquarium.h"
extern std::unique_ptr<Aquarium> aquarium;

extern VisSetting dnaSettings[];
extern const int kDnaSettingsCount;
extern VisSetting aquariumSettings[];
extern const int kAquariumSettingsCount;
extern VisSetting barsSettings[];
extern const int kBarsSettingsCount;

extern float gFishCount;
extern float gFishHue;
extern float gBgHue;
extern uint16_t gFishColor;
extern uint16_t gFishBgColor;

// constructor binds all your globals by reference
MenuManager::MenuManager(TFT_eSPI& tft,
                         Preferences& prefs,
                         UiState& uiState,
                         VisKind& visKind,
                         float& volume,
                         int& brightness,
                         int& stationIndex,
                         float& visGain,
                         VisSetting*& currVisSettings,
                         int& currVisSetCount)
  : _tft(tft)
  , _prefs(prefs)
  , _uiState(uiState)
  , _visKind(visKind)
  , _volume(volume)
  , _brightness(brightness)
  , _stationIndex(stationIndex)
  , _visGain(visGain)
  , _currVisSettings(currVisSettings)
  , _currVisSetCount(currVisSetCount)
  , _mainMenu(tft)
  , _visMenu(tft)
  , _visTypeMenu(tft)
{}

void MenuManager::begin() {
  buildMenus();
}

void MenuManager::buildMenus() {
  // Main
  _mainMenu.addItem("Volume",          [&]{ Serial.printf("[menu] -> Volume, heap=%u\n", ESP.getFreeHeap()); _uiState = UiState::AdjustVolume;          drawAdjustVolume(); });
  _mainMenu.addItem("Visualisation",   [&]{
    Serial.printf("[menu] -> Visualisation, heap=%u\n", ESP.getFreeHeap());
    _visMenu.clear();
    // Show settings for current visualisation
    if (_visKind == VisKind::DNA) {
      for (int i = 0; i < kDnaSettingsCount; ++i) {
        _visMenu.addItem(dnaSettings[i].name, [&, i]{
          _currVisSettings = dnaSettings + i;
          _currVisSetCount = 1;
          _uiState = UiState::AdjustVisValue;
          drawAdjustVisValue();
        });
      }
    } else if (_visKind == VisKind::Aquarium) {
      for (int i = 0; i < kAquariumSettingsCount; ++i) {
        _visMenu.addItem(aquariumSettings[i].name, [&, i]{
          _currVisSettings = aquariumSettings + i;
          _currVisSetCount = 1;
          _uiState = UiState::AdjustVisValue;
          drawAdjustVisValue();
        });
      }
    } else if (_visKind == VisKind::Bands) {
      for (int i = 0; i < kBarsSettingsCount; ++i) {
        _visMenu.addItem(barsSettings[i].name, [&, i]{
          _currVisSettings = barsSettings + i;
          _currVisSetCount = 1;
          _uiState = UiState::AdjustVisValue;
          drawAdjustVisValue();
        });
      }
    } else {
      _visMenu.addItem("No settings", []{});
    }
    _visMenu.addItem("Back", [&]{ 
      _currentMenu = &_mainMenu; 
      _mainMenu.draw(); 
    });
    _currentMenu = &_visMenu;
    _visMenu.draw();
  });
  _mainMenu.addItem("Animation", [&]{
    Serial.printf("[menu] -> Animation, heap=%u\n", ESP.getFreeHeap());
    _currentMenu = &_visTypeMenu; 
    _visTypeMenu.draw();
  });
  _mainMenu.addItem("Brightness",      [&]{ Serial.printf("[menu] -> Brightness, heap=%u\n", ESP.getFreeHeap()); _uiState = UiState::AdjustBrightness;      drawAdjustBrightness(); });
  _mainMenu.addItem("Radio station",   [&]{ Serial.printf("[menu] -> Station, heap=%u\n", ESP.getFreeHeap()); _uiState = UiState::AdjustStation;         drawAdjustStation(); });
  _mainMenu.addItem("Close",           [&]{ Serial.printf("[menu] -> Close, heap=%u\n", ESP.getFreeHeap()); _uiState = UiState::Display; _tft.fillScreen(TFT_BLACK); });

  // Animation type
  _visTypeMenu.addItem("DNA", [&]{
    _visKind = VisKind::DNA;
    _nvsDirty = true;
    _currVisSettings = dnaSettings;
    _currVisSetCount = kDnaSettingsCount;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  _visTypeMenu.addItem("Aquarium", [&]{
    _visKind = VisKind::Aquarium;
    _nvsDirty = true;
    _currVisSettings = aquariumSettings;
    _currVisSetCount = kAquariumSettingsCount;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  // Add Bands visualisation to menu
  _visTypeMenu.addItem("Bands", [&]{
    _visKind = VisKind::Bands;
    _nvsDirty = true;
    _currVisSettings = barsSettings;
    _currVisSetCount = kBarsSettingsCount;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  // Add Clock visualisation to menu
  _visTypeMenu.addItem("Clock", [&]{
    _visKind = VisKind::Clock;
    _nvsDirty = true;
    _currVisSettings = nullptr;
    _currVisSetCount = 0;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  _visTypeMenu.addItem("Rainbow", [&]{
    _visKind = VisKind::Rainbow;
    _nvsDirty = true;
    _currVisSettings = nullptr;
    _currVisSetCount = 0;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  _visTypeMenu.addItem("Back", [&]{
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
}


void MenuManager::onShortClick() {
  Serial.printf("[menu] onShortClick uiState=%d heap=%u\n", (int)_uiState, ESP.getFreeHeap());
  switch (_uiState) {
    // ─── Display: play / stop toggle ─────────────────────
    case UiState::Display:
      if (audioMgr.isPlaying()) {
        audioMgr.requestStop();
      } else if (WiFi.isConnected()) {
        audioMgr.requestPlay(_stationIndex, _volume);
      }
      break;

    // ─── Menu navigation ─────────────────────────────────
    case UiState::Menu:
      if (_currentMenu) _currentMenu->select();
      break;

    // ─── Adjust volume … brightness … station … viz value ──
    case UiState::AdjustVolume:
      _uiState = UiState::Menu;
      if (_currentMenu) _currentMenu->draw();
      audioMgr.setVolume(_volume);
      _nvsDirty = true;
      break;
    case UiState::AdjustBrightness:
      _uiState = UiState::Menu;
      if (_currentMenu) _currentMenu->draw();
      _nvsDirty = true;
      break;
    case UiState::AdjustStation:
      _uiState = UiState::Menu;
      if (_currentMenu) _currentMenu->draw();
      _nvsDirty = true;
      break;
    case UiState::AdjustVisValue:
      _uiState = UiState::Menu;
      if (_currentMenu) _currentMenu->draw();
      if (_currVisSettings) {
        const char* nm = _currVisSettings[0].name;
        if (strcmp(nm, "Fish color") == 0) {
          gFishColor = quantize565to332(&_tft, hueTo565(&_tft, gFishHue, 1.0f, 1.0f));
        } else if (strcmp(nm, "Bg color") == 0) {
          gFishBgColor = quantize565to332(&_tft, hueTo565(&_tft, gBgHue, 1.0f, 1.0f));
        }
      }
      _nvsDirty = true;
      break;

    default:
      break;
  }
}



void MenuManager::onLongPress() {
  Serial.printf("[menu] onLongPress uiState=%d heap=%u\n", (int)_uiState, ESP.getFreeHeap());
  if (_uiState == UiState::Display) {
    _uiState = UiState::Menu;
    _currentMenu = &_mainMenu;
    _currentMenu->draw();
  } else {
    _uiState = UiState::Display;
    _tft.fillScreen(TFT_BLACK);
  }
}
void MenuManager::onEncoderDetents(int detents) {
  if (detents == 0) return;
  switch (_uiState) {
    // ─── Display: helix / volume ─────────────────────────
    case UiState::Display:
      if (_visKind == VisKind::DNA && !audioMgr.isPlaying()) {
        extern float gHelixRot;
        gHelixRot += detents / 3.0f;
      } else if (audioMgr.isPlaying()) {
        _volume = constrain(_volume + detents * kVolStep, kVolMin, kVolMax);
        audioMgr.setVolume(_volume);
      }
      break;

    // ─── Menu scroll ──────────────────────────────────────
    case UiState::Menu:
      if (!_currentMenu) break;
      if (detents > 0) _currentMenu->next();
      else             _currentMenu->prev();
      _currentMenu->draw(false);
      break;

    // ─── Adjust volume ───────────────────────────────────
    case UiState::AdjustVolume:
      _volume = constrain(_volume + detents * kVolStep, kVolMin, kVolMax);
      audioMgr.setVolume(_volume);
      drawAdjustVolume(false);
      break;

    // ─── Adjust brightness ───────────────────────────────
    case UiState::AdjustBrightness:
      _brightness = constrain(_brightness + detents * kBrStep, 0, 255);
      ledcWrite(0, _brightness);
      drawAdjustBrightness(false);
      break;

    // ─── Adjust station ──────────────────────────────────
    case UiState::AdjustStation:
      _stationIndex = (_stationIndex + detents + kStationCount) % kStationCount;
      drawAdjustStation(false);
      break;

    // ─── Adjust visual value ─────────────────────────────
    case UiState::AdjustVisValue:
      if (_currVisSettings) {
        VisSetting& s = *_currVisSettings;
        *s.value = constrain(*s.value + detents * s.step, s.min, s.max);
        // Live updates skipped while in menu (vis is freed)
        drawAdjustVisValue(false);
      }
      break;

    default:
      break;
  }
}


void MenuManager::drawAdjustVolume(bool full) {
  int cx = _tft.width()/2;
  int cy = _tft.height()/2;
  if (full) {
    _tft.fillScreen(TFT_BLACK);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextSize(1); _tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    _tft.drawString("Volume", cx, cy - 14);
  }
  _tft.setTextDatum(MC_DATUM);
  _tft.fillRect(0, cy - 2, _tft.width(), 20, TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextColor(TFT_WHITE, TFT_BLACK);
  char buf[8]; sprintf(buf, "%d%%", int(_volume * 100 + 0.5f));
  _tft.drawString(buf, cx, cy + 6);
}

void MenuManager::drawAdjustBrightness(bool full) {
  int cx = _tft.width()/2;
  int cy = _tft.height()/2;
  if (full) {
    _tft.fillScreen(TFT_BLACK);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextSize(1); _tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    _tft.drawString("Brightness", cx, cy - 14);
  }
  _tft.setTextDatum(MC_DATUM);
  _tft.fillRect(0, cy - 2, _tft.width(), 20, TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextColor(TFT_WHITE, TFT_BLACK);
  char buf[8]; sprintf(buf, "%d", _brightness);
  _tft.drawString(buf, cx, cy + 6);
}

void MenuManager::drawAdjustStation(bool full) {
  int cx = _tft.width()/2;
  int cy = _tft.height()/2;
  if (full) {
    _tft.fillScreen(TFT_BLACK);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextSize(1); _tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    _tft.drawString("Station", cx, cy - 14);
  }
  _tft.setTextDatum(MC_DATUM);
  _tft.fillRect(0, cy - 2, _tft.width(), 20, TFT_BLACK);
  _tft.setTextSize(1); _tft.setTextColor(TFT_WHITE, TFT_BLACK);
  _tft.drawString(kStationNames[_stationIndex], cx, cy + 6);
}

void MenuManager::drawAdjustVisValue(bool full) {
  _tft.setTextDatum(MC_DATUM);
  int cx = _tft.width()/2;
  int cy = _tft.height()/2;
  if (!_currVisSettings) {
    if (full) _tft.fillScreen(TFT_BLACK);
    _tft.setTextSize(1);
    _tft.drawString("N/A", cx, cy);
    return;
  }
  auto &s = _currVisSettings[0];
  if (full) {
    _tft.fillScreen(TFT_BLACK);
    _tft.setTextSize(1); _tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    _tft.drawString(s.name, cx, cy - 14);
  }
  _tft.setTextDatum(MC_DATUM);
  _tft.fillRect(0, cy - 2, _tft.width(), 20, TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextColor(TFT_WHITE, TFT_BLACK);
  char buf[12]; sprintf(buf, "%.1f", *s.value);
  _tft.drawString(buf, cx, cy + 6);

  // Show color preview for color settings
  if (_visKind == VisKind::Aquarium) {
    int py = cy + 34;
    if (strcmp(s.name, "Fish color") == 0) {
      uint16_t col = quantize565to332(&_tft, hueTo565(&_tft, gFishHue, 1.0f, 1.0f));
      _tft.fillCircle(cx, py, 12, col);
      _tft.drawCircle(cx, py, 13, TFT_WHITE);
    } else if (strcmp(s.name, "Bg color") == 0) {
      uint16_t col = quantize565to332(&_tft, hueTo565(&_tft, gBgHue, 1.0f, 1.0f));
      _tft.fillRect(cx-12, py-12, 24, 24, col);
      _tft.drawRect(cx-13, py-13, 26, 26, TFT_WHITE);
    }
  }
}

void MenuManager::saveIfDirty() {
  if (!_nvsDirty) return;
  _nvsDirty = false;
  Serial.printf("[nvs] saving all settings, heap=%u\n", ESP.getFreeHeap());
  _prefs.putFloat("volume",    _volume);
  _prefs.putInt("bright",      _brightness);
  _prefs.putInt("station",     _stationIndex);
  _prefs.putUChar("viskind",   uint8_t(_visKind));
  extern float gSensitivity, gFishSpeed, gHelixRot, gBarsHue;
  _prefs.putFloat("sens",      gSensitivity);
  _prefs.putFloat("fishspd",   gFishSpeed);
  _prefs.putFloat("fishcount", gFishCount);
  _prefs.putFloat("fishhue",   gFishHue);
  _prefs.putFloat("bghue",     gBgHue);
  _prefs.putFloat("helixrot",  gHelixRot);
  _prefs.putFloat("barshue",   gBarsHue);
}
