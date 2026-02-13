#include "MenuManager.h"
#include <Arduino.h>
#include <WiFi.h>
#include <memory>
#include "utils.h"
#include "animations/robot_face.h"

extern AudioManager audioMgr;
extern std::unique_ptr<RobotFace> robotFace;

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
  , _visSettingsDna(tft)
  , _visSettingsAquarium(tft)
  , _visSettingsBars(tft)
  , _visSettingsRobot(tft)
  , _visSettingsNone(tft)
  , _visTypeMenu(tft)
{}

void MenuManager::begin() {
  buildMenus();
}

/* ── Build ALL menus ONCE ─────────────────────────────
 *  Every menu is fully built here and never modified.
 *  Callbacks ONLY set state variables and dirty flags.
 *  ZERO TFT calls.  ZERO heap allocation at runtime.
 * ──────────────────────────────────────────────────── */
void MenuManager::buildMenus() {

  // ── Main menu ──────────────────────────────────────
  _mainMenu.addItem("Volume",        [&]{ _uiState = UiState::AdjustVolume; });
  _mainMenu.addItem("Visualisation", [&]{
    // Pick the right pre-built settings menu for the current vis
    switch (_visKind) {
      case VisKind::DNA:       _currentMenu = &_visSettingsDna;      break;
      case VisKind::Aquarium:  _currentMenu = &_visSettingsAquarium; break;
      case VisKind::Bands:     _currentMenu = &_visSettingsBars;     break;
      case VisKind::RobotFace: _currentMenu = &_visSettingsRobot;    break;
      default:                 _currentMenu = &_visSettingsNone;     break;
    }
    _drawDirty = true;
  });
  _mainMenu.addItem("Animation",     [&]{ _currentMenu = &_visTypeMenu; _drawDirty = true; });
  _mainMenu.addItem("Brightness",    [&]{ _uiState = UiState::AdjustBrightness; });
  _mainMenu.addItem("Radio station", [&]{ _uiState = UiState::AdjustStation; });
  _mainMenu.addItem("Close",         [&]{ _uiState = UiState::Display; });

  // ── Per-vis settings menus (pre-built, never modified) ──

  // DNA settings
  for (int i = 0; i < kDnaSettingsCount; ++i) {
    _visSettingsDna.addItem(dnaSettings[i].name, [&, i]{
      _currVisSettings = dnaSettings + i;
      _currVisSetCount = 1;
      _uiState = UiState::AdjustVisValue;
    });
  }
  _visSettingsDna.addItem("Back", [&]{ _currentMenu = &_mainMenu; _drawDirty = true; });

  // Aquarium settings
  for (int i = 0; i < kAquariumSettingsCount; ++i) {
    _visSettingsAquarium.addItem(aquariumSettings[i].name, [&, i]{
      _currVisSettings = aquariumSettings + i;
      _currVisSetCount = 1;
      _uiState = UiState::AdjustVisValue;
    });
  }
  _visSettingsAquarium.addItem("Back", [&]{ _currentMenu = &_mainMenu; _drawDirty = true; });

  // Bars settings
  for (int i = 0; i < kBarsSettingsCount; ++i) {
    _visSettingsBars.addItem(barsSettings[i].name, [&, i]{
      _currVisSettings = barsSettings + i;
      _currVisSetCount = 1;
      _uiState = UiState::AdjustVisValue;
    });
  }
  _visSettingsBars.addItem("Back", [&]{ _currentMenu = &_mainMenu; _drawDirty = true; });

  // RobotFace settings
  for (int i = 0; i < kRobotFaceSettingsCount; ++i) {
    _visSettingsRobot.addItem(robotFaceSettings[i].name, [&, i]{
      _currVisSettings = robotFaceSettings + i;
      _currVisSetCount = 1;
      _uiState = UiState::AdjustVisValue;
    });
  }
  _visSettingsRobot.addItem("Back", [&]{ _currentMenu = &_mainMenu; _drawDirty = true; });

  // No-settings fallback
  _visSettingsNone.addItem("No settings", []{});
  _visSettingsNone.addItem("Back", [&]{ _currentMenu = &_mainMenu; _drawDirty = true; });

  // ── Animation type sub-menu ────────────────────────
  _visTypeMenu.addItem("DNA", [&]{
    _visKind = VisKind::DNA;  _nvsDirty = true;
    _currVisSettings = dnaSettings;  _currVisSetCount = kDnaSettingsCount;
    _currentMenu = &_mainMenu;  _drawDirty = true;
  });
  _visTypeMenu.addItem("Aquarium", [&]{
    _visKind = VisKind::Aquarium;  _nvsDirty = true;
    _currVisSettings = aquariumSettings;  _currVisSetCount = kAquariumSettingsCount;
    _currentMenu = &_mainMenu;  _drawDirty = true;
  });
  _visTypeMenu.addItem("Bands", [&]{
    _visKind = VisKind::Bands;  _nvsDirty = true;
    _currVisSettings = barsSettings;  _currVisSetCount = kBarsSettingsCount;
    _currentMenu = &_mainMenu;  _drawDirty = true;
  });
  _visTypeMenu.addItem("Clock", [&]{
    _visKind = VisKind::Clock;  _nvsDirty = true;
    _currVisSettings = nullptr;  _currVisSetCount = 0;
    _currentMenu = &_mainMenu;  _drawDirty = true;
  });
  _visTypeMenu.addItem("Rainbow", [&]{
    _visKind = VisKind::Rainbow;  _nvsDirty = true;
    _currVisSettings = nullptr;  _currVisSetCount = 0;
    _currentMenu = &_mainMenu;  _drawDirty = true;
  });
  _visTypeMenu.addItem("Robot Face", [&]{
    _visKind = VisKind::RobotFace;  _nvsDirty = true;
    _currVisSettings = robotFaceSettings;  _currVisSetCount = kRobotFaceSettingsCount;
    _currentMenu = &_mainMenu;  _drawDirty = true;
  });
  _visTypeMenu.addItem("Back", [&]{
    _currentMenu = &_mainMenu;  _drawDirty = true;
  });
}

/* ── Input handlers ──────────────────────────────────
 *  These ONLY set state + dirty flags.
 *  The only TFT calls are the small partial redraws
 *  in onEncoderDetents for adjust screens (safe because
 *  they only write to the value area, no allocation).
 * ──────────────────────────────────────────────────── */

void MenuManager::onShortClick() {
  switch (_uiState) {
    case UiState::Display:
      if (_visKind == VisKind::RobotFace) {
        Serial.println("[btn] RobotFace short click");
        if (robotFace) robotFace->triggerExpression();
        if (WiFi.isConnected()) {
          audioMgr.requestTTS("Hello! I am your robot companion. Nice to meet you!");
        } else {
          Serial.println("[btn] WiFi not connected, skipping TTS");
        }
      } else {
        if (audioMgr.isPlaying())        audioMgr.requestStop();
        else if (WiFi.isConnected())     audioMgr.requestPlay(_stationIndex, _volume);
      }
      break;

    case UiState::Menu:
      if (_currentMenu) _currentMenu->select();
      // select() may set _uiState or _drawDirty — handled next loop
      break;

    case UiState::AdjustVolume:
      audioMgr.setVolume(_volume);
      _nvsDirty = true;  _uiState = UiState::Menu;
      break;

    case UiState::AdjustBrightness:
      _nvsDirty = true;  _uiState = UiState::Menu;
      break;

    case UiState::AdjustStation:
      if (audioMgr.isPlaying()) audioMgr.requestPlay(_stationIndex, _volume);
      _nvsDirty = true;  _uiState = UiState::Menu;
      break;

    case UiState::AdjustVisValue:
      if (_currVisSettings) {
        const char* nm = _currVisSettings[0].name;
        if (strcmp(nm, "Fish color") == 0)
          gFishColor = quantize565to332(&_tft, hueTo565(&_tft, gFishHue, 1.0f, 1.0f));
        else if (strcmp(nm, "Bg color") == 0)
          gFishBgColor = quantize565to332(&_tft, hueTo565(&_tft, gBgHue, 1.0f, 1.0f));
      }
      _nvsDirty = true;  _uiState = UiState::Menu;
      break;

    default: break;
  }
}

void MenuManager::onLongPress() {
  if (_uiState == UiState::Display) {
    _currentMenu = &_mainMenu;
    _uiState = UiState::Menu;
  } else {
    _uiState = UiState::Display;
  }
}

void MenuManager::onEncoderDetents(int detents) {
  if (detents == 0) return;
  switch (_uiState) {
    case UiState::Display:
      if (_visKind == VisKind::DNA && !audioMgr.isPlaying()) {
        extern float gHelixRot;
        gHelixRot += detents / 3.0f;
      } else if (audioMgr.isPlaying()) {
        _volume = constrain(_volume + detents * kVolStep, kVolMin, kVolMax);
        audioMgr.setVolume(_volume);
      }
      break;

    case UiState::Menu:
      if (!_currentMenu) break;
      if (detents > 0) _currentMenu->next();
      else             _currentMenu->prev();
      _drawDirty = true;  // redraw at safe point
      break;

    case UiState::AdjustVolume:
      _volume = constrain(_volume + detents * kVolStep, kVolMin, kVolMax);
      audioMgr.setVolume(_volume);
      _valueDirty = true;
      break;

    case UiState::AdjustBrightness:
      _brightness = constrain(_brightness + detents * kBrStep, 0, 255);
      ledcWrite(0, _brightness);
      _valueDirty = true;
      break;

    case UiState::AdjustStation:
      _stationIndex = (_stationIndex + detents + kStationCount) % kStationCount;
      _valueDirty = true;
      break;

    case UiState::AdjustVisValue:
      if (_currVisSettings) {
        VisSetting& s = *_currVisSettings;
        *s.value = constrain(*s.value + detents * s.step, s.min, s.max);
        _valueDirty = true;
      }
      break;

    default: break;
  }
}

/* ── Drawing (called ONLY from main loop) ─────────── */

void MenuManager::drawCurrentMenu() {
  _drawDirty = false;
  if (_currentMenu) _currentMenu->draw();
}

void MenuManager::drawIfDirty() {
  if (_uiState == UiState::Menu && _drawDirty) {
    _drawDirty = false;
    if (_currentMenu) _currentMenu->draw();
    return;
  }
  if (_valueDirty) {
    _valueDirty = false;
    switch (_uiState) {
      case UiState::AdjustVolume:     drawAdjustVolume(false);     break;
      case UiState::AdjustBrightness: drawAdjustBrightness(false); break;
      case UiState::AdjustStation:    drawAdjustStation(false);    break;
      case UiState::AdjustVisValue:   drawAdjustVisValue(false);   break;
      default: break;
    }
  }
}

void MenuManager::drawAdjustVolume(bool full) {
  int cx = _tft.width()/2, cy = _tft.height()/2;
  if (full) {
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
  int cx = _tft.width()/2, cy = _tft.height()/2;
  if (full) {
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
  int cx = _tft.width()/2, cy = _tft.height()/2;
  if (full) {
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
  int cx = _tft.width()/2, cy = _tft.height()/2;
  _tft.setTextDatum(MC_DATUM);
  if (!_currVisSettings) {
    _tft.setTextSize(1);
    _tft.drawString("N/A", cx, cy);
    return;
  }
  auto &s = _currVisSettings[0];
  if (full) {
    _tft.setTextSize(1); _tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    _tft.drawString(s.name, cx, cy - 14);
  }
  _tft.setTextDatum(MC_DATUM);
  _tft.fillRect(0, cy - 2, _tft.width(), 20, TFT_BLACK);
  _tft.setTextSize(2); _tft.setTextColor(TFT_WHITE, TFT_BLACK);
  char buf[12]; sprintf(buf, "%.1f", *s.value);
  _tft.drawString(buf, cx, cy + 6);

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

/* ── Deferred NVS save ────────────────────────────── */

void MenuManager::saveIfDirty() {
  if (!_nvsDirty) return;
  // Debounce: record when dirty was first set, wait before writing
  if (_nvsDirtyAt == 0) { _nvsDirtyAt = millis(); return; }
  if (millis() - _nvsDirtyAt < kNvsDebounceMs) return;
  _nvsDirty = false;
  _nvsDirtyAt = 0;
  Serial.printf("[nvs] saving, heap=%u\n", ESP.getFreeHeap());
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
  _prefs.putFloat("robosz",    gRoboEyeSize);
  _prefs.putFloat("robospc",   gRoboEyeSpace);
  _prefs.putFloat("robornd",   gRoboEyeRadius);
  _prefs.putFloat("robomood",  gRoboMood);
  _prefs.putFloat("robohue",   gRoboEyeHue);
}
