#pragma once
#include <TFT_eSPI.h>
#include <Preferences.h>
#include "components/menu.h"
#include "types.h"    // UiState, VisKind, VisSetting
#include "AudioManager.h"

extern AudioManager audioMgr;

extern VisSetting aquariumSettings[];
extern const int kAquariumSettingsCount;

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

  /// call once in setup()
  void begin();

  /// on encoder‐button release
  void onShortClick();

  /// on encoder‐button long press
  void onLongPress();

  /// call every loop when encoder moved
  void onEncoderDetents(int detents);

  /// call from loop() to flush deferred NVS writes
  void saveIfDirty();

private:
  void buildMenus();
  void drawAdjustVolume(bool full = true);
  void drawAdjustBrightness(bool full = true);
  void drawAdjustStation(bool full = true);
  void drawAdjustVisValue(bool full = true);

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

  Menu           _mainMenu;
  Menu           _visMenu;
  Menu           _visTypeMenu;
  Menu*          _currentMenu = nullptr;
  bool            _nvsDirty = false;
};
