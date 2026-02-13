#include "AudioManager.h"
#include <cmath>
#include <algorithm>
#include <HTTPClient.h>
#include "AudioFileSourcePROGMEM.h"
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
    _stationIndex = constrain(stationIndex, 0, kStationCount - 1);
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
    _pendingStationIndex = constrain(stationIndex, 0, kStationCount - 1);
    _pendingVolume = volume;
    _pendingPlay = true;
    _retryCount = 0;       // explicit user request resets retry state
    _retryAfterMs = 0;
    if (_isPlaying) {
        _stopFlag = true;  // signal current stream to stop
    }
}

void AudioManager::requestTTS(const char* text) {
    if (!text || strlen(text) == 0) return;
    if (_pendingTTS) return;  // already queued
    Serial.printf("[tts] requestTTS called, isPlaying=%d, ttsPlaying=%d\n",
                  (int)_isPlaying, (int)_ttsPlaying);
    strncpy(_ttsText, text, sizeof(_ttsText) - 1);
    _ttsText[sizeof(_ttsText) - 1] = '\0';
    _isChatRequest = false;
    _pendingTTS = true;
    if (_isPlaying) {
        _stopFlag = true;
    }
}

void AudioManager::requestChat(const char* message) {
    if (!message || strlen(message) == 0) return;
    if (_pendingTTS) return;
    Serial.printf("[chat] requestChat called, isPlaying=%d, ttsPlaying=%d\n",
                  (int)_isPlaying, (int)_ttsPlaying);
    strncpy(_ttsText, message, sizeof(_ttsText) - 1);
    _ttsText[sizeof(_ttsText) - 1] = '\0';
    _isChatRequest = true;
    _isFetchRequest = false;
    _pendingTTS = true;
    if (_isPlaying) {
        _stopFlag = true;
    }
}

void AudioManager::requestFetchDevice() {
    if (_pendingTTS || _ttsPlaying || _isPlaying) return;
    _ttsText[0] = '\0';
    _isChatRequest = false;
    _isFetchRequest = true;
    _pendingTTS = true;
}

void AudioManager::poll() {
    // TTS takes priority over radio play
    if (_pendingTTS && !_isPlaying && !_ttsPlaying) {
        _pendingTTS = false;
        _ttsPlaying = true;
        xTaskCreatePinnedToCore(ttsTask, "tts", 16384, this, 1, nullptr, 0);
        return;
    }
    if (_pendingPlay && !_isPlaying && !_ttsPlaying) {
        if (_retryAfterMs && millis() < _retryAfterMs) return;  // waiting for backoff
        _pendingPlay = false;
        _retryAfterMs = 0;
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
    _retryCount = 0;  // successful playback session, reset retries
cleanup:
    Serial.println("[streamLoop] Cleaning up and exiting");
    gAudioOut = nullptr;
    _audioOut = nullptr;
    _rmsOut = nullptr;
    _isPlaying = false;
    // If mp3.begin() failed and not a user-initiated stop, schedule retry
    if (!mp3Ok && !_stopFlag && _retryCount < kMaxRetries) {
        uint32_t backoff = kRetryBaseMs << _retryCount;  // 2s, 4s, 8s
        _retryCount++;
        Serial.printf("[streamLoop] Retry %d/%d in %ums\n", _retryCount, kMaxRetries, backoff);
        _pendingStationIndex = _stationIndex;
        _pendingVolume = _volume;
        _retryAfterMs = millis() + backoff;
        _pendingPlay = true;
    }
    _stopFlag  = false;
    _streamTaskHandle = nullptr;
    Serial.printf("[streamLoop] Free heap after cleanup: %u\n", ESP.getFreeHeap());
    vTaskDelete(nullptr);
}

void AudioManager::ttsTask(void* param) {
    static_cast<AudioManager*>(param)->ttsLoop();
}

void AudioManager::ttsLoop() {
    Serial.printf("[tts] Starting request, fetch=%d chat=%d\n", (int)_isFetchRequest, (int)_isChatRequest);
    Serial.printf("[tts] Free heap: %u\n", ESP.getFreeHeap());

    String url = String("http://") + kTtsServerHost + ":" + kTtsServerPort;
    if (_isFetchRequest) {
        url += "/device/fetch";
    } else if (_isChatRequest) {
        url += "/chat/esp?message=";
    } else {
        url += "/tts?text=";
    }
    if (!_isFetchRequest) {
        for (const char* p = _ttsText; *p; ++p) {
            if (isalnum(*p) || *p == '-' || *p == '_' || *p == '.' || *p == '~') {
                url += *p;
            } else {
                char hex[4];
                snprintf(hex, sizeof(hex), "%%%02X", (uint8_t)*p);
                url += hex;
            }
        }
    }
    Serial.printf("[tts] URL: %s\n", url.c_str());

    HTTPClient http;
    http.begin(url);
    http.setTimeout(_isFetchRequest ? 5000 : 20000);
    const char* hdrKeys[] = {"X-Mood", "X-Msg-Id"};
    http.collectHeaders(hdrKeys, 2);

    int httpCode = http.GET();
    Serial.printf("[tts] HTTP response code: %d\n", httpCode);

    // For fetch requests, 204 means nothing queued — exit quietly
    if (_isFetchRequest && httpCode == 204) {
        http.end();
        _ttsPlaying = false;
        _isFetchRequest = false;
        vTaskDelete(nullptr);
        return;
    }

    if (httpCode != 200) {
        Serial.printf("[tts] Error: HTTP %d\n", httpCode);
        http.end();
        _ttsPlaying = false;
        _isFetchRequest = false;
        vTaskDelete(nullptr);
        return;
    }

    // Extract mood and msg ID from headers
    if (http.hasHeader("X-Mood")) {
        String mood = http.header("X-Mood");
        strncpy(_lastMood, mood.c_str(), sizeof(_lastMood) - 1);
        _lastMood[sizeof(_lastMood) - 1] = '\0';
        Serial.printf("[tts] Mood: %s\n", _lastMood);
    }
    if (http.hasHeader("X-Msg-Id")) {
        String msgId = http.header("X-Msg-Id");
        strncpy(_lastMsgId, msgId.c_str(), sizeof(_lastMsgId) - 1);
        _lastMsgId[sizeof(_lastMsgId) - 1] = '\0';
    }
    bool wasFetch = _isFetchRequest;
    _isFetchRequest = false;

    int contentLen = http.getSize();
    Serial.printf("[tts] Content length: %d\n", contentLen);
    WiFiClient* stream = http.getStreamPtr();

    if (!stream) {
        Serial.println("[tts] Failed to get stream pointer");
        http.end();
        _ttsPlaying = false;
        vTaskDelete(nullptr);
        return;
    }

    // Read MP3 into buffer
    size_t bufSize = (contentLen > 0) ? (size_t)contentLen : 32768;
    if (bufSize > 60000) bufSize = 60000;
    Serial.printf("[tts] Allocating %u bytes, heap: %u\n", bufSize, ESP.getFreeHeap());
    uint8_t* mp3Buf = (uint8_t*)malloc(bufSize);
    if (!mp3Buf) {
        Serial.println("[tts] Failed to allocate MP3 buffer");
        http.end();
        _ttsPlaying = false;
        vTaskDelete(nullptr);
        return;
    }

    size_t totalRead = 0;
    uint32_t timeout = millis() + 20000;
    while (totalRead < bufSize && millis() < timeout) {
        if (stream->available()) {
            int n = stream->read(mp3Buf + totalRead, bufSize - totalRead);
            if (n > 0) totalRead += n;
        } else if (!stream->connected()) {
            break;
        } else {
            vTaskDelay(1);
        }
    }
    http.end();
    Serial.printf("[tts] Downloaded %u bytes of MP3\n", totalRead);

    if (totalRead == 0) {
        Serial.println("[tts] No data received");
        free(mp3Buf);
        _ttsPlaying = false;
        vTaskDelete(nullptr);
        return;
    }

    // Play the buffered MP3
    AudioFileSourcePROGMEM src(mp3Buf, totalRead);
    AudioGeneratorMP3 mp3;
    AudioOutputI2SRms localOut(_ampQ, _visGain);
    localOut.SetPinout(14, 12, 22);
    float ttsGain = constrain(_volume * 3.0f, 0.0f, 1.0f);  // boost TTS 3x vs radio
    localOut.SetGain(ttsGain);
    _audioOut = &localOut;
    _rmsOut = &localOut;
    gAudioOut = &localOut;
    localOut.begin();

    _isPlaying = true;
    bool ok = mp3.begin(&src, &localOut);
    Serial.printf("[tts] mp3.begin() = %s\n", ok ? "true" : "false");

    if (ok) {
        while (mp3.isRunning()) {
            if (_stopFlag) { mp3.stop(); break; }
            mp3.loop();
            vTaskDelay(1);
        }
    }

    Serial.println("[tts] Playback finished, cleaning up");
    gAudioOut = nullptr;
    _audioOut = nullptr;
    _rmsOut = nullptr;
    _isPlaying = false;
    _stopFlag = false;
    free(mp3Buf);

    // Confirm playback to server if this was a device fetch
    if (wasFetch && _lastMsgId[0] != '\0') {
        HTTPClient confirmHttp;
        String confirmUrl = String("http://") + kTtsServerHost + ":" + kTtsServerPort
                          + "/device/played/" + _lastMsgId;
        confirmHttp.begin(confirmUrl);
        confirmHttp.setTimeout(3000);
        int rc = confirmHttp.GET();
        Serial.printf("[tts] Confirmed playback %s, rc=%d\n", _lastMsgId, rc);
        confirmHttp.end();
        _lastMsgId[0] = '\0';
    }

    _ttsPlaying = false;
    Serial.printf("[tts] Free heap after cleanup: %u\n", ESP.getFreeHeap());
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