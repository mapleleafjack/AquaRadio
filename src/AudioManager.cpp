#include "AudioManager.h"
#include <cmath>
#include <algorithm>
#include "types.h"

extern AudioOutputI2S* gAudioOut;

AudioManager::AudioManager() {}
AudioManager::~AudioManager() { stop(); if (_ampQ) vQueueDelete(_ampQ); }

void AudioManager::begin() {
    _ampQ = xQueueCreate(kVisBuffer, sizeof(float));
}

void AudioManager::play(int stationIndex, float volume) {
    Serial.printf("AudioManager::play() called: stationIndex=%d, volume=%.2f\n", stationIndex, volume);
    if (_isPlaying) {
        // Don't block — queue it via requestPlay and let poll() handle it
        requestPlay(stationIndex, volume);
        return;
    }
    _stationIndex = stationIndex;
    _volume = volume;
    _stopFlag = false;
    xTaskCreatePinnedToCore(streamTask, "stream", 8192, this, 1, &_streamTaskHandle, 0);
}

void AudioManager::stop() {
    Serial.println("AudioManager::stop() called");
    _stopFlag = true;
    // Non-blocking: the stream task will see _stopFlag and exit on its own.
    // poll() will handle any pending play request once _isPlaying becomes false.
}

void AudioManager::requestStop() {
    if (_isPlaying) {
        _stopFlag = true;
    }
}

void AudioManager::requestPlay(int stationIndex, float volume) {
    _pendingStationIndex = stationIndex;
    _pendingVolume = volume;
    _pendingPlay = true;
    if (_isPlaying) {
        _stopFlag = true;  // signal current stream to stop
    }
}

void AudioManager::poll() {
    if (_pendingPlay && !_isPlaying) {
        _pendingPlay = false;
        play(_pendingStationIndex, _pendingVolume);
    }
}

void AudioManager::setVolume(float volume) {
    _volume = volume;
    if (_audioOut) _audioOut->SetGain(_volume);
}

bool AudioManager::isPlaying() const { return _isPlaying; }

bool AudioManager::getLevel(float& outLevel) {
    return xQueueReceive(_ampQ, &outLevel, 0) == pdTRUE;
}

void AudioManager::setVisGain(float gain) {
    _visGain = gain;
    if (_rmsOut) _rmsOut->setVisGain(gain);
}

float AudioManager::getVisGain() const { return _visGain; }

void AudioManager::streamTask(void* param) {
    static_cast<AudioManager*>(param)->streamLoop();
}

void AudioManager::streamLoop() {
    Serial.printf("[streamLoop] Entered. Station index: %d\n", _stationIndex);
    Serial.printf("[streamLoop] URL: %s\n", kStationURLs[_stationIndex]);
    Serial.printf("[streamLoop] Free heap before I2S: %u\n", ESP.getFreeHeap());
    AudioFileSourceICYStream file(kStationURLs[_stationIndex]);
    AudioGeneratorMP3        mp3;
    AudioOutputI2SRms        localOut(_ampQ, _visGain);
    localOut.SetPinout(14, 12, 22);
    localOut.SetGain(_volume); // Always set gain from _volume
    Serial.printf("[streamLoop] Free heap after I2S: %u\n", ESP.getFreeHeap());
    _audioOut = &localOut;     // Assign before playback starts
    _rmsOut = &localOut;       // For setVisGain()
    gAudioOut = &localOut;     // Set global pointer for duration of playback
    localOut.begin();
    _isPlaying = true;
    bool mp3Ok = mp3.begin(&file, &localOut);
    Serial.printf("[streamLoop] mp3.begin() returned: %s\n", mp3Ok ? "true" : "false");
    if (!mp3Ok) {
        Serial.println("[streamLoop] mp3.begin() failed, cleaning up");
        goto cleanup;
    }
    while (mp3.isRunning()) {
        if (_stopFlag) mp3.stop();
        mp3.loop();
        vTaskDelay(1);
    }
cleanup:
    Serial.println("[streamLoop] Cleaning up and exiting");
    gAudioOut = nullptr;
    _audioOut = nullptr;
    _rmsOut = nullptr;
    _isPlaying = false;
    _stopFlag  = false;
    Serial.printf("[streamLoop] Free heap after cleanup: %u\n", ESP.getFreeHeap());
    vTaskDelete(nullptr);
}

int AudioManager::getLevels(float* outLevels, int maxLen, float decay, float fillValue) {
    if (!_ampQ || maxLen <= 0 || !outLevels) return 0;
    static float sLevels[128]; // Large enough for most visualisers
    static int sLen = 0;
    static uint32_t sLastAudioMs = 0;
    float qv;
    int visLen = std::min(maxLen, 128);
    if (sLen != visLen) {
        for (int i = 0; i < visLen; ++i) sLevels[i] = fillValue;
        sLen = visLen;
    }
    int n = 0;
    while (xQueueReceive(_ampQ, &qv, 0) == pdTRUE && n < visLen) {
        memmove(sLevels + 1, sLevels, (visLen - 1) * sizeof(float));
        sLevels[0] = qv;
        sLastAudioMs = millis();
        ++n;
    }
    if (millis() - sLastAudioMs > 100) {
        for (int i = 0; i < visLen; ++i) sLevels[i] += (fillValue - sLevels[i]) * decay;
    }
    memcpy(outLevels, sLevels, visLen * sizeof(float));
    return visLen;
}