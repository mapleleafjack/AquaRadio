#pragma once
#include <TFT_eSPI.h>
#include <Preferences.h>
#include "components/menu.h"
#include "types.h"    // UiState, VisKind, VisSetting
#include "AudioManager.h"

extern AudioManager audioMgr;

extern VisSetting aquariumSettings[];
extern const int kAquariumSettingsCount;
extern VisSetting robotFaceSettings[];
extern const int kRobotFaceSettingsCount;

class MenuManager {
public:
  MenuManager(TFT_eSPI& tft,
              Preferences& prefs,
              UiState& uiState,
              VisKind& visKind,
              float& volume,
              int& brightness,
              int& stationIndex,
              float& visGain,
              VisSetting*& currVisSettings,
              int& currVisSetCount);

  void begin();           // call once in setup()
  void onShortClick();    // encoder button release
  void onLongPress();     // encoder button long press
  void onEncoderDetents(int detents);  // encoder rotation

  // Called from main loop only — safe draw phase
  void saveIfDirty();
  void drawIfDirty();     // redraws menu/adjust if flagged dirty
  void drawCurrentMenu(); // full redraw of current menu
  void drawAdjustVolume(bool full = true);
  void drawAdjustBrightness(bool full = true);
  void drawAdjustStation(bool full = true);
  void drawAdjustVisValue(bool full = true);

private:
  void buildMenus();

  TFT_eSPI&      _tft;
  Preferences&   _prefs;
  UiState&       _uiState;
  VisKind&       _visKind;
  float&         _volume;
  int&           _brightness;
  int&           _stationIndex;
  float&         _visGain;
  VisSetting*&   _currVisSettings;
  int&           _currVisSetCount;

  // Pre-built menus (never cleared/rebuilt at runtime)
  Menu           _mainMenu;
  Menu           _visSettingsDna;
  Menu           _visSettingsAquarium;
  Menu           _visSettingsBars;
  Menu           _visSettingsRobot;
  Menu           _visSettingsNone;   // for vis types with no settings
  Menu           _visTypeMenu;
  Menu*          _currentMenu = nullptr;

  // Dirty flags — set by callbacks, consumed by drawIfDirty()
  bool           _nvsDirty   = false;
  uint32_t       _nvsDirtyAt = 0;      // millis() when _nvsDirty was set
  static constexpr uint32_t kNvsDebounceMs = 500;  // wait before writing
  bool           _drawDirty  = false;  // menu needs full redraw
  bool           _valueDirty = false;  // adjust value needs partial redraw
};
