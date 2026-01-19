/**
 * @file audio_driver_dsound.h
 * @brief DirectSound音频驱动实现
 */

#pragma once

#include "audio_driver.h"
#include <windows.h>
#define DIRECTSOUND_VERSION 0x0800
#include <dsound.h>
#include <vector>
#include <atomic>
#include <thread>

class AudioDriverDSound : public AudioDriver {
public:
    AudioDriverDSound();
    ~AudioDriverDSound() override;

    bool init(int sampleRate, int channels, int bitsPerSample,
             int bufferSamples, int numBuffers) override;
    bool start(AudioFillCallback callback, void* userData) override;
    void stop() override;
    void pause() override;
    void resume() override;
    void setVolume(int volume) override;
    int getVolume() const override;
    int getLatencyMs() const override;
    std::string getName() const override { return "DirectSound"; }

private:
    LPDIRECTSOUND8 pDS_;
    LPDIRECTSOUNDBUFFER pDSBuffer_;
    HWND hWnd_;

    int sampleRate_;
    int bufferSamples_;
    int numBuffers_;
    int bufSegSize_;     // 每个段的字节大小
    int bufSize_;        // 总缓冲区字节大小
    int volume_;
    DWORD writePos_;     // 当前写入位置

    AudioFillCallback callback_;
    void* userData_;

    std::atomic<bool> playing_;
    std::atomic<bool> paused_;
    std::atomic<bool> stopRequested_;
    std::thread playThread_;

    std::vector<int16_t> tempBuffer_;

    void playThreadFunc();
    DWORD getFreeBytes();
    bool writeBuffer(const void* data, DWORD dataSize);
};
