#ifndef ROBOT_FACE_H
#define ROBOT_FACE_H
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "RoboEyesTFT_eSPI.h"

extern float gRoboEyeSize;
extern float gRoboEyeSpace;
extern float gRoboEyeRadius;
extern float gRoboMood;
extern float gRoboEyeHue;

class RobotFace {
public:
  RobotFace(TFT_eSPI* tft, int w, int h);
  ~RobotFace();
  void run();
  void setAudioLevel(float level);
  void setLoading(bool loading);
  void applySettings();
  void triggerGreeting();
  void triggerExpression();
  void setMoodFromString(const char* mood);
  bool greetingRequested() const { return _greetingRequested; }
  void clearGreetingRequest()    { _greetingRequested = false; }

private:
  TFT_eSPI* _tft;
  int _w, _h;
  TFT_RoboEyes* _eyes = nullptr;

  // Audio-reactive state
  float    _audioLevel     = 0.0f;

  // Greeting
  bool     _greetingRequested = true;

  // Loading state
  bool     _loading        = false;
  bool     _prevLoading    = false;

  // Talking animation
  bool     _wasTalking     = false;

  // Expression cycling
  uint8_t  _expressionIdx  = 0;
  static constexpr uint8_t kNumExpressions = 5;
};
#endif
