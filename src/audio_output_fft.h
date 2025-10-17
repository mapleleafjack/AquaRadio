#pragma once
#include <AudioOutputI2S.h>

// Forward declaration
typedef void (*FFTCallback)(int16_t sample);

class AudioOutputFFT : public AudioOutputI2S {
public:
    AudioOutputFFT(FFTCallback cb) : AudioOutputI2S(), _cb(cb) {}
    virtual bool ConsumeSample(int16_t s[2]) override {
        if (_cb) _cb(s[0]); // left channel only
        return AudioOutputI2S::ConsumeSample(s);
    }
private:
    FFTCallback _cb;
};
