#include "audio_analyzer.h"
#include <math.h>
#include <string.h>

AudioAnalyzer::AudioAnalyzer(size_t fftSamples, size_t numBands, float sampleRate, bool useWindow)
    : _fftSamples(fftSamples), _numBands(numBands), _sampleRate(sampleRate),
      _fifo(nullptr), _fifoIdx(0), _fifoFilled(false),
      _vReal(nullptr), _vImag(nullptr), _bands(nullptr), _fft(nullptr),
      _lastUpdateMs(0), _useWindow(useWindow), _ready(false)
{
    allocate();
    _ready = true;
}

AudioAnalyzer::~AudioAnalyzer() {
    _ready = false;
    deallocate();
}

void AudioAnalyzer::allocate() {
    _fifo = new int16_t[_fftSamples]();
    _vReal = new float[_fftSamples]();
    _vImag = new float[_fftSamples]();
    _bands = new float[_numBands]();
    _fft = new ArduinoFFT<float>(_vReal, _vImag, _fftSamples, _sampleRate);
}

void AudioAnalyzer::deallocate() {
    delete[] _fifo;  _fifo = nullptr;
    delete[] _vReal; _vReal = nullptr;
    delete[] _vImag; _vImag = nullptr;
    delete[] _bands; _bands = nullptr;
    delete _fft;     _fft = nullptr;
}

void AudioAnalyzer::reinit(size_t fftSamples, size_t numBands, float sampleRate, bool useWindow) {
    // 1. Allocate new buffers OUTSIDE the lock (heap ops can't be in critical section)
    int16_t* newFifo   = new int16_t[fftSamples]();
    float*   newVReal  = new float[fftSamples]();
    float*   newVImag  = new float[fftSamples]();
    float*   newBands  = new float[numBands]();
    ArduinoFFT<float>* newFft = new ArduinoFFT<float>(newVReal, newVImag, fftSamples, sampleRate);

    // 2. Swap pointers under the lock so pushSample() on core 0 is safe
    portENTER_CRITICAL(&_spinlock);
    _ready = false;

    int16_t* oldFifo   = _fifo;
    float*   oldVReal  = _vReal;
    float*   oldVImag  = _vImag;
    float*   oldBands  = _bands;
    ArduinoFFT<float>* oldFft = _fft;

    _fifo = newFifo;
    _vReal = newVReal;
    _vImag = newVImag;
    _bands = newBands;
    _fft = newFft;
    _fftSamples = fftSamples;
    _numBands = numBands;
    _sampleRate = sampleRate;
    _useWindow = useWindow;
    _fifoIdx = 0;
    _fifoFilled = false;
    _lastUpdateMs = 0;

    _ready = true;
    portEXIT_CRITICAL(&_spinlock);

    // 3. Free old buffers OUTSIDE the lock
    delete[] oldFifo;
    delete[] oldVReal;
    delete[] oldVImag;
    delete[] oldBands;
    delete oldFft;
}

void AudioAnalyzer::pushSample(int16_t sample) {
    portENTER_CRITICAL(&_spinlock);
    if (!_ready || !_fifo) {
        portEXIT_CRITICAL(&_spinlock);
        return;
    }
    _fifo[_fifoIdx] = sample;
    _fifoIdx = (_fifoIdx + 1) % _fftSamples;
    if (_fifoIdx == 0) _fifoFilled = true;
    portEXIT_CRITICAL(&_spinlock);
}

void AudioAnalyzer::update() {
    uint32_t now = millis();
    if (now - _lastUpdateMs < 33) return;
    _lastUpdateMs = now;
    if (!_fifoFilled || !_ready) return;

    // Snapshot the FIFO under the spinlock so pushSample() can't
    // modify it while we're copying.
    portENTER_CRITICAL(&_spinlock);
    if (!_ready || !_fifo) {
        portEXIT_CRITICAL(&_spinlock);
        return;
    }
    size_t idx = _fifoIdx;
    for (size_t i = 0; i < _fftSamples; ++i) {
        _vReal[i] = (float)_fifo[(idx + i) % _fftSamples];
        _vImag[i] = 0;
    }
    portEXIT_CRITICAL(&_spinlock);

    // FFT + band computation runs outside the lock (no shared data)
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
