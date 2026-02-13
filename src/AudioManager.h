#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <memory>
#include "AudioFileSourceICYStream.h"
#include "AudioGeneratorMP3.h"
#include "AudioOutputI2S.h"
#include "types.h"

// TTS server configuration (local Python proxy)
extern const char* kTtsServerHost;  // e.g. "192.168.1.100"
extern const int   kTtsServerPort;  // e.g. 5123

extern void pushSampleToAnalyzer(int16_t sample);

class AudioOutputI2SRms : public AudioOutputI2S {
public:
    explicit AudioOutputI2SRms(QueueHandle_t ampQ, float visGain, size_t window = 512)
      : _ampQ(ampQ), _visGain(visGain), _win(window), _acc(0), _cnt(0) {}
    void setVisGain(float gain) { _visGain = gain; }
    bool ConsumeSample(int16_t s[2]) override {
        // Feed only the average of left and right channels to analyzer for reduced CPU load
        int16_t avg = (int32_t(s[0]) + s[1]) >> 1;
        pushSampleToAnalyzer(avg);
        int32_t m = avg;
        _acc += int64_t(m) * m;
        if (++_cnt >= _win) {
            float rms  = sqrtf(float(_acc)/_cnt) / 32768.0f;
            float lvl  = std::min(rms * 6.0f, 1.0f);
            lvl *= _visGain;
            xQueueSend(_ampQ, &lvl, 0);
            _acc = _cnt = 0;
        }
        return AudioOutputI2S::ConsumeSample(s);
    }
private:
    QueueHandle_t _ampQ;
    float _visGain;
    const size_t _win; int64_t _acc; size_t _cnt;
};

class AudioManager {
public:
    AudioManager();
    ~AudioManager();

    void begin();
    void play(int stationIndex, float volume);
    void stop();
    void requestStop();                     // non-blocking: just sets flag
    void requestPlay(int stationIndex, float volume); // non-blocking: queues a play
    void requestTTS(const char* text);                 // non-blocking: queues a TTS play
    void requestChat(const char* message);              // non-blocking: queues a chat + TTS play
    void requestFetchDevice();                            // fetch queued audio from /device/fetch
    void poll();                            // call from loop() to process pending requests
    const char* getLastMood() const { return _lastMood; }
    void setVolume(float volume);
    bool isPlaying() const;
    bool isTTSBusy() const { return _pendingTTS || _ttsPlaying; }
    bool getLevel(float& outLevel);
    void setVisGain(float gain);
    float getVisGain() const;
    QueueHandle_t getAmpQ() { return _ampQ; }

public:
    static void streamTask(void* param);
    static void ttsTask(void* param);

private:
    void streamLoop();
    void ttsLoop();

    QueueHandle_t _ampQ = nullptr;
    volatile uint32_t _lastAudioMs = 0;
    volatile bool _isPlaying = false;
    volatile bool _stopFlag = false;
    AudioOutputI2S* _audioOut = nullptr;
    TaskHandle_t _streamTaskHandle = nullptr;
    float _volume = 0.25f;
    int _stationIndex = 0;
    float _visGain = 2.5f;
    AudioOutputI2SRms* _rmsOut = nullptr;

    // Non-blocking play/stop request state
    volatile bool _pendingPlay = false;
    volatile bool _pendingStop = false;
    volatile int   _pendingStationIndex = 0;
    volatile float _pendingVolume = 0.25f;

    // TTS request state
    volatile bool _pendingTTS = false;
    volatile bool _ttsPlaying = false;
    char _ttsText[256] = {0};
    volatile bool _isChatRequest = false;
    char _lastMood[16] = {0};
    char _lastMsgId[16] = {0};
    volatile bool _isFetchRequest = false;

    // Retry state
    static constexpr int kMaxRetries = 3;
    static constexpr uint32_t kRetryBaseMs = 2000;  // 2s, 4s, 8s backoff
    int _retryCount = 0;
    uint32_t _retryAfterMs = 0;   // millis() timestamp to retry at

public:
    // Returns the number of values written to outLevels (up to maxLen)
    int getLevels(float* outLevels, int maxLen, float decay = 0.07f, float fillValue = 1.0f);
};
