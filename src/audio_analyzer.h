#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "arduinoFFT.h"

class AudioAnalyzer {
public:
    AudioAnalyzer(size_t fftSamples, size_t numBands, float sampleRate, bool useWindow = true);
    ~AudioAnalyzer();

    // Prevent shallow copies (which cause use-after-free)
    AudioAnalyzer(const AudioAnalyzer&) = delete;
    AudioAnalyzer& operator=(const AudioAnalyzer&) = delete;

    void reinit(size_t fftSamples, size_t numBands, float sampleRate, bool useWindow = true);
    void pushSample(int16_t sample); // Call this for each PCM sample (thread-safe)
    void update(); // Call this at your desired rate (e.g., 30fps)
    const float* getBands() const; // Returns pointer to band array
    size_t getNumBands() const;

private:
    void allocate();
    void deallocate();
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
    volatile bool _ready;
    portMUX_TYPE _spinlock = portMUX_INITIALIZER_UNLOCKED;
};
