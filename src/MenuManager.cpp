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
  _mainMenu.addItem("Volume",          [&]{ _uiState = UiState::AdjustVolume;          drawAdjustVolume(); });
  _mainMenu.addItem("Visualisation",   [&]{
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
    _currentMenu = &_visTypeMenu; 
    _visTypeMenu.draw();
  });
  _mainMenu.addItem("Brightness",      [&]{ _uiState = UiState::AdjustBrightness;      drawAdjustBrightness(); });
  _mainMenu.addItem("Radio station",   [&]{ _uiState = UiState::AdjustStation;         drawAdjustStation(); });
  _mainMenu.addItem("Close",           [&]{ _uiState = UiState::Display; _tft.fillScreen(TFT_BLACK); });

  // Animation type
  _visTypeMenu.addItem("DNA", [&]{
    _visKind = VisKind::DNA;
    _prefs.putUChar("viskind", uint8_t(_visKind));
    _currVisSettings = dnaSettings;
    _currVisSetCount = kDnaSettingsCount;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  _visTypeMenu.addItem("Aquarium", [&]{
    _visKind = VisKind::Aquarium;
    _prefs.putUChar("viskind", uint8_t(_visKind));
    aquarium->resetAll();
    _currVisSettings = aquariumSettings;
    _currVisSetCount = kAquariumSettingsCount;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  // Add Bands visualisation to menu
  _visTypeMenu.addItem("Bands", [&]{
    _visKind = VisKind::Bands;
    _prefs.putUChar("viskind", uint8_t(_visKind));
    _currVisSettings = nullptr;
    _currVisSetCount = 0;
    _currentMenu = &_mainMenu;
    _mainMenu.draw();
  });
  // Add Clock visualisation to menu
  _visTypeMenu.addItem("Clock", [&]{
    _visKind = VisKind::Clock;
    _prefs.putUChar("viskind", uint8_t(_visKind));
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
  switch (_uiState) {
    // ─── Display: play / stop toggle ─────────────────────
    case UiState::Display:
      if (audioMgr.isPlaying()) {
        audioMgr.stop();
      } else if (WiFi.isConnected()) {
        audioMgr.play(_stationIndex, _volume);
      }
      break;

    // ─── Menu navigation ─────────────────────────────────
    case UiState::Menu:
      _currentMenu->select();
      break;

    // ─── Adjust volume … brightness … station … viz value ──
    case UiState::AdjustVolume:
      _uiState = UiState::Menu;
      _currentMenu->draw();
      _prefs.putFloat("volume", _volume);
      audioMgr.setVolume(_volume);
      break;
    case UiState::AdjustBrightness:
      _uiState = UiState::Menu;
      _currentMenu->draw();
      _prefs.putInt("bright", _brightness);
      break;
    case UiState::AdjustStation:
      _uiState = UiState::Menu;
      _currentMenu->draw();
      _prefs.putInt("station", _stationIndex);
      break;
    case UiState::AdjustVisValue:
      _uiState = UiState::Menu;
      _currentMenu->draw();
      _prefs.putFloat("visgain", _visGain);
      audioMgr.setVisGain(_visGain);
      if (_visKind == VisKind::Aquarium && _currVisSettings) {
        if (strcmp(_currVisSettings[0].name, "Fish count") == 0 && aquarium) {
            aquarium->setFishCount(gFishCount);
            _prefs.putFloat("fishcount", gFishCount);
        }
        if (strcmp(_currVisSettings[0].name, "Fish color") == 0 && aquarium) {
            gFishColor = hueTo565(&_tft, gFishHue, 1.0f, 1.0f);
            aquarium->setFishBodyColor(gFishColor);
            _prefs.putFloat("fishhue", gFishHue);
        }
        if (strcmp(_currVisSettings[0].name, "Background color") == 0 && aquarium) {
            gFishBgColor = hueTo565(&_tft, gBgHue, 1.0f, 1.0f);
            aquarium->setBackgroundColor(gFishBgColor);
            _prefs.putFloat("bghue", gBgHue);
        }
      }
      // Save DNA rotation if adjusting DNA visualisation
      if (_visKind == VisKind::DNA && _currVisSettings) {
        extern float gHelixRot;
        _prefs.putFloat("helixrot", gHelixRot);
      }
      break;

    default:
      break;
  }
}



void MenuManager::onLongPress() {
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
        _prefs.putFloat("helixrot", gHelixRot); // Persist DNA rotation immediately
      } else if (audioMgr.isPlaying()) {
        _volume = constrain(_volume + detents * kVolStep, kVolMin, kVolMax);
        audioMgr.setVolume(_volume);
      }
      break;

    // ─── Menu scroll ──────────────────────────────────────
    case UiState::Menu:
      if (detents > 0) _currentMenu->next();
      else             _currentMenu->prev();
      _currentMenu->draw();
      break;

    // ─── Adjust volume ───────────────────────────────────
    case UiState::AdjustVolume:
      _volume = constrain(_volume + detents * kVolStep, kVolMin, kVolMax);
      audioMgr.setVolume(_volume);
      drawAdjustVolume();
      break;

    // ─── Adjust brightness ───────────────────────────────
    case UiState::AdjustBrightness:
      _brightness = constrain(_brightness + detents * kBrStep, 0, 255);
      ledcWrite(0, _brightness);
      drawAdjustBrightness();
      break;

    // ─── Adjust station ──────────────────────────────────
    case UiState::AdjustStation:
      _stationIndex = (_stationIndex + detents + kStationCount) % kStationCount;
      drawAdjustStation();
      break;

    // ─── Adjust visual value ─────────────────────────────
    case UiState::AdjustVisValue:
      if (_currVisSettings) {
        VisSetting& s = *_currVisSettings;
        *s.value = constrain(*s.value + detents * s.step, s.min, s.max);
        // Live update for fish count
        if (_visKind == VisKind::Aquarium && strcmp(s.name, "Fish count") == 0 && aquarium) {
            aquarium->setFishCount((uint8_t)gFishCount);
        }
        // Live update for fish color (hue)
        if (_visKind == VisKind::Aquarium && strcmp(s.name, "Fish color") == 0 && aquarium) {
            gFishColor = hueTo565(&_tft, gFishHue, 1.0f, 1.0f);
            aquarium->setFishBodyColor(gFishColor);
        }
        // Live update for background color (hue)
        if (_visKind == VisKind::Aquarium && strcmp(s.name, "Background color") == 0 && aquarium) {
            gFishBgColor = hueTo565(&_tft, gBgHue, 1.0f, 1.0f);
            aquarium->setBackgroundColor(gFishBgColor);
        }
        audioMgr.setVisGain(*s.value);
        drawAdjustVisValue();
      }
      break;

    default:
      break;
  }
}


void MenuManager::drawAdjustVolume() {
  _tft.fillScreen(TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextDatum(MC_DATUM);
  _tft.drawString("Volume", _tft.width()/2, 40);
  char buf[8]; sprintf(buf, "%d%%", int(_volume * 100 + 0.5f));
  _tft.drawString(buf, _tft.width()/2, 80);
}

void MenuManager::drawAdjustBrightness() {
  _tft.fillScreen(TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextDatum(MC_DATUM);
  _tft.drawString("Brightness", _tft.width()/2, 40);
  char buf[8]; sprintf(buf, "%d", _brightness);
  _tft.drawString(buf, _tft.width()/2, 80);
}

void MenuManager::drawAdjustStation() {
  _tft.fillScreen(TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextDatum(MC_DATUM);
  _tft.drawString("Station", _tft.width()/2, 40);
  _tft.drawString(kStationNames[_stationIndex], _tft.width()/2, 80);
}

void MenuManager::drawAdjustVisValue() {
  _tft.fillScreen(TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextDatum(MC_DATUM);
  if (!_currVisSettings) {
    _tft.drawString("N/A", _tft.width()/2, _tft.height()/2);
    return;
  }
  auto &s = _currVisSettings[0];
  _tft.drawString(s.name, _tft.width()/2, 40);
  char buf[12]; sprintf(buf, "%.1f", *s.value);
  _tft.drawString(buf, _tft.width()/2, 80);

  // Show color preview for color settings
  if (_visKind == VisKind::Aquarium) {
    if (strcmp(s.name, "Fish color") == 0) {
      uint16_t col = hueTo565(&_tft, gFishHue, 1.0f, 1.0f);
      int cx = _tft.width()/2, cy = 140;
      _tft.fillCircle(cx, cy, 24, col);
      _tft.drawRect(cx-28, cy-28, 56, 56, TFT_WHITE);
    } else if (strcmp(s.name, "Background color") == 0) {
      uint16_t col = hueTo565(&_tft, gBgHue, 1.0f, 1.0f);
      int cx = _tft.width()/2, cy = 140;
      _tft.fillRect(cx-28, cy-28, 56, 56, col);
      _tft.drawRect(cx-28, cy-28, 56, 56, TFT_WHITE);
    }
  }
}
