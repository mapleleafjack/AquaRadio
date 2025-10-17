#include "audio_analyzer.h"
#include <math.h>
#include <string.h>

AudioAnalyzer::AudioAnalyzer(size_t fftSamples, size_t numBands, float sampleRate, bool useWindow)
    : _fftSamples(fftSamples), _numBands(numBands), _sampleRate(sampleRate),
      _fifoIdx(0), _fifoFilled(false), _lastUpdateMs(0), _useWindow(useWindow)
{
    _fifo = new int16_t[_fftSamples]();
    _vReal = new float[_fftSamples]();
    _vImag = new float[_fftSamples]();
    _bands = new float[_numBands]();
    _fft = new ArduinoFFT<float>(_vReal, _vImag, _fftSamples, _sampleRate);
}

AudioAnalyzer::~AudioAnalyzer() {
    delete[] _fifo;
    delete[] _vReal;
    delete[] _vImag;
    delete[] _bands;
    delete _fft;
}

void AudioAnalyzer::pushSample(int16_t sample) {
    _fifo[_fifoIdx] = sample;
    _fifoIdx = (_fifoIdx + 1) % _fftSamples;
    if (_fifoIdx == 0) _fifoFilled = true;
}

void AudioAnalyzer::update() {
    // Throttle to 30fps (every 33ms)
    uint32_t now = millis();
    if (now - _lastUpdateMs < 33) return;
    _lastUpdateMs = now;
    // Only update if buffer is filled
    if (!_fifoFilled) return;
    // Copy FIFO to vReal in correct order
    for (size_t i = 0; i < _fftSamples; ++i) {
        size_t idx = (_fifoIdx + i) % _fftSamples;
        _vReal[i] = (float)_fifo[idx];
        _vImag[i] = 0;
    }
    computeFFT();
    computeBands();
}

void AudioAnalyzer::computeFFT() {
    if (_useWindow)
        _fft->windowing(FFTWindow::Hamming, FFTDirection::Forward);
    _fft->compute(FFTDirection::Forward);
    _fft->complexToMagnitude();
}

void AudioAnalyzer::computeBands() {
    // Logarithmic band mapping
    int minBin = 3;
    int maxBin = _fftSamples / 2 - 1;
    float maxVal = 1.0f;
    for (size_t i = 0; i < _numBands; ++i) {
        float logStart = log10f((float)minBin + 1);
        float logEnd = log10f((float)maxBin + 1);
        float logBinStart = logStart + (logEnd - logStart) * (float(i) / _numBands);
        float logBinEnd   = logStart + (logEnd - logStart) * (float(i+1) / _numBands);
        int binStart = (int)powf(10, logBinStart) - 1;
        int binEnd   = (int)powf(10, logBinEnd)   - 1;
        if (binStart < minBin) binStart = minBin;
        if (binEnd > maxBin) binEnd = maxBin;
        if (i == _numBands - 1) binEnd = maxBin;
        // Defensive: clamp to valid range
        if (binStart > maxBin) binStart = maxBin;
        if (binEnd < minBin) binEnd = minBin;
        if (binEnd < binStart) binEnd = binStart;
        float sum = 0;
        int count = 0;
        for (int bin = binStart; bin <= binEnd; ++bin) {
            if (bin >= minBin && bin <= maxBin) {
                sum += _vReal[bin];
                count++;
            }
        }
        _bands[i] = (count > 0) ? (sum / count) : 0;
        if (_bands[i] > maxVal) maxVal = _bands[i];
    }
    // Normalize
    if (maxVal > 0) {
        for (size_t i = 0; i < _numBands; ++i) {
            _bands[i] /= maxVal;
            if (_bands[i] > 1.0f) _bands[i] = 1.0f;
            if (_bands[i] < 0.0f) _bands[i] = 0.0f;
        }
    }
}

const float* AudioAnalyzer::getBands() const {
    return _bands;
}

size_t AudioAnalyzer::getNumBands() const {
    return _numBands;
}
