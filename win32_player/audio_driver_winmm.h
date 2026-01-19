/**
 * @file audio_driver_winmm.h
 * @brief WinMM音频驱动实现
 */

#pragma once

#include "audio_driver.h"
#include <windows.h>
#include <mmsystem.h>
#include <vector>
#include <atomic>
#include <thread>

class AudioDriverWinMM : public AudioDriver {
public:
    AudioDriverWinMM();
    ~AudioDriverWinMM() override;

    bool init(int sampleRate, int channels, int bitsPerSample,
             int bufferSamples, int numBuffers) override;
    bool start(AudioFillCallback callback, void* userData) override;
    void stop() override;
    void pause() override;
    void resume() override;
    void setVolume(int volume) override;
    int getVolume() const override;
    int getLatencyMs() const override;
    std::string getName() const override { return "WinMM"; }

private:
    HWAVEOUT hWaveOut_;
    std::vector<WAVEHDR> waveHeaders_;
    std::vector<std::vector<int16_t>> buffers_;

    int sampleRate_;
    int bufferSamples_;
    int numBuffers_;
    int volume_;

    AudioFillCallback callback_;
    void* userData_;

    std::atomic<bool> playing_;
    std::atomic<bool> paused_;
    std::atomic<bool> stopRequested_;
    std::thread playThread_;

    void playThreadFunc();
    bool initWaveOut();
    void cleanupWaveOut();
};
