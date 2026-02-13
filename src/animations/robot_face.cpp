#include "robot_face.h"
#include "utils.h"

RobotFace::RobotFace(TFT_eSPI* d, int w, int h)
    : _tft(d), _w(w), _h(h) {
  _eyes = new TFT_RoboEyes(*d, true, 0);
  // Set dimensions BEFORE begin() so constructor defaults are overridden,
  // but DON'T call setScreenSize() yet (it touches sprite which is null).
  _eyes->screenWidth  = w;
  _eyes->screenHeight = h;
  _eyes->begin(30);
  // Now sprite exists — safe to call setScreenSize for position recalc
  _eyes->setScreenSize(w, h);
  _eyes->setWidth(28, 28);
  _eyes->setHeight(28, 28);
  _eyes->setBorderradius(6, 6);
  _eyes->setSpacebetween(8);
  _eyes->setColors(TFT_CYAN, TFT_BLACK);
  _eyes->setAutoblinker(true, 2, 3);
  _eyes->setIdleMode(true, 2, 3);
  _eyes->setCuriosity(true);
  _eyes->setMood(HAPPY);
}

RobotFace::~RobotFace() {
  if (_eyes) {
    if (_eyes->sprite) {
      _eyes->sprite->deleteSprite();
      delete _eyes->sprite;
      _eyes->sprite = nullptr;
    }
    delete _eyes;
    _eyes = nullptr;
  }
}

void RobotFace::setAudioLevel(float level) {
  _audioLevel = level;
}

void RobotFace::setLoading(bool loading) {
  _loading = loading;
}

void RobotFace::triggerGreeting() {
  _greetingRequested = true;
}

void RobotFace::applySettings() {
  if (!_eyes) return;
  int sz = (int)gRoboEyeSize;
  _eyes->setWidth(sz, sz);
  _eyes->setHeight(sz, sz);
  _eyes->setBorderradius((int)gRoboEyeRadius, (int)gRoboEyeRadius);
  _eyes->setSpacebetween((int)gRoboEyeSpace);
  _eyes->setMood((uint8_t)gRoboMood);
  uint16_t eyeCol = hueTo565(_tft, gRoboEyeHue, 1.0f, 1.0f);
  _eyes->setColors(eyeCol, TFT_BLACK);
}

void RobotFace::setMoodFromString(const char* mood) {
  if (!_eyes || !mood) return;
  if (strcmp(mood, "happy") == 0)        _eyes->setMood(HAPPY);
  else if (strcmp(mood, "angry") == 0)   _eyes->setMood(ANGRY);
  else if (strcmp(mood, "tired") == 0)   _eyes->setMood(TIRED);
  else if (strcmp(mood, "laugh") == 0)   _eyes->anim_laugh();
  else if (strcmp(mood, "confused") == 0) _eyes->anim_confused();
  else                                    _eyes->setMood(DEFAULT);
}

void RobotFace::triggerExpression() {
  if (!_eyes) return;
  _expressionIdx = (_expressionIdx + 1) % kNumExpressions;
  switch (_expressionIdx) {
    case 0: _eyes->setMood(HAPPY);   break;
    case 1: _eyes->setMood(ANGRY);   break;
    case 2: _eyes->setMood(TIRED);   break;
    case 3: _eyes->anim_laugh();     break;
    case 4: _eyes->anim_confused();  break;
  }
}

/* ── Main draw loop ──────────────────────────────── */
void RobotFace::run() {
  if (!_eyes) return;

  // React to audio: when talking, make eyes happy and add vertical flicker
  bool talking = _audioLevel > 0.05f;
  if (talking && !_wasTalking) {
    _eyes->setMood(HAPPY);
    _eyes->setVFlicker(true, 2);
  } else if (!talking && _wasTalking) {
    _eyes->setMood(HAPPY);
    _eyes->setVFlicker(false, 0);
  }
  _wasTalking = talking;

  // Let the library handle all drawing (eyes, blink, idle, moods)
  _eyes->update();

  // ── Loading indicator (draw on top of sprite) ──
  if (_loading != _prevLoading) {
    // The sprite covers the whole screen, so draw directly on TFT after pushSprite
    if (_loading) {
      _tft->setTextDatum(MC_DATUM);
      _tft->setTextSize(1);
      _tft->setTextColor(TFT_YELLOW, TFT_BLACK);
      _tft->drawString("Loading...", _w / 2, _h - 12);
    }
    _prevLoading = _loading;
  } else if (_loading) {
    // Redraw every frame since sprite overwrites it
    _tft->setTextDatum(MC_DATUM);
    _tft->setTextSize(1);
    _tft->setTextColor(TFT_YELLOW, TFT_BLACK);
    _tft->drawString("Loading...", _w / 2, _h - 12);
  }
}
