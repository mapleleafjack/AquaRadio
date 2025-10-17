#pragma once
#include <Arduino.h>
#include "arduinoFFT.h"

class AudioAnalyzer {
public:
    AudioAnalyzer(size_t fftSamples, size_t numBands, float sampleRate, bool useWindow = true);
    ~AudioAnalyzer();
    void pushSample(int16_t sample); // Call this for each PCM sample
    void update(); // Call this at your desired rate (e.g., 30fps)
    const float* getBands() const; // Returns pointer to band array
    size_t getNumBands() const;

private:
    void computeFFT();
    void computeBands();

    size_t _fftSamples;
    size_t _numBands;
    float _sampleRate;
    int16_t* _fifo;
    size_t _fifoIdx;
    bool _fifoFilled;
    float* _vReal;
    float* _vImag;
    float* _bands;
    ArduinoFFT<float>* _fft;
    uint32_t _lastUpdateMs;
    bool _useWindow;
};
