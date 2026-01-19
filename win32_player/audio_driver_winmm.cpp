/**
 * @file audio_driver_winmm.cpp
 * @brief WinMM音频驱动实现
 */

#include "audio_driver_winmm.h"
#include <iostream>
#include <cstring>

AudioDriverWinMM::AudioDriverWinMM()
    : hWaveOut_(nullptr)
    , sampleRate_(44100)
    , bufferSamples_(0)
    , numBuffers_(0)
    , volume_(75)
    , callback_(nullptr)
    , userData_(nullptr)
    , playing_(false)
    , paused_(false)
    , stopRequested_(false)
{
}

AudioDriverWinMM::~AudioDriverWinMM() {
    stop();
}

bool AudioDriverWinMM::init(int sampleRate, int channels, int bitsPerSample,
                           int bufferSamples, int numBuffers) {
    sampleRate_ = sampleRate;
    bufferSamples_ = bufferSamples;
    numBuffers_ = numBuffers;

    // 分配缓冲区
    buffers_.resize(numBuffers);
    waveHeaders_.resize(numBuffers);
    for (int i = 0; i < numBuffers; i++) {
        buffers_[i].resize(bufferSamples * 2);  // 立体声
    }

    return true;
}

bool AudioDriverWinMM::start(AudioFillCallback callback, void* userData) {
    if (playing_) {
        return false;
    }

    callback_ = callback;
    userData_ = userData;

    if (!initWaveOut()) {
        return false;
    }

    playing_ = true;
    stopRequested_ = false;
    playThread_ = std::thread(&AudioDriverWinMM::playThreadFunc, this);

    return true;
}

void AudioDriverWinMM::stop() {
    if (!playing_) {
        return;
    }

    stopRequested_ = true;
    if (playThread_.joinable()) {
        playThread_.join();
    }

    cleanupWaveOut();
    playing_ = false;
}

void AudioDriverWinMM::pause() {
    if (playing_ && !paused_) {
        paused_ = true;
        if (hWaveOut_) {
            waveOutPause(hWaveOut_);
        }
    }
}

void AudioDriverWinMM::resume() {
    if (playing_ && paused_) {
        paused_ = false;
        if (hWaveOut_) {
            waveOutRestart(hWaveOut_);
        }
    }
}

void AudioDriverWinMM::setVolume(int volume) {
    volume_ = std::max(0, std::min(100, volume));
    if (hWaveOut_) {
        DWORD vol = (volume_ * 0xFFFF / 100);
        DWORD stereoVol = (vol << 16) | vol;
        waveOutSetVolume(hWaveOut_, stereoVol);
    }
}

int AudioDriverWinMM::getVolume() const {
    return volume_;
}

int AudioDriverWinMM::getLatencyMs() const {
    // 单缓冲时长 * 缓冲区数量
    return (bufferSamples_ * 1000 / sampleRate_) * numBuffers_;
}

bool AudioDriverWinMM::initWaveOut() {
    WAVEFORMATEX wfx;
    std::memset(&wfx, 0, sizeof(WAVEFORMATEX));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = sampleRate_;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = wfx.nChannels * wfx.wBitsPerSample / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
    wfx.cbSize = 0;

    MMRESULT result = waveOutOpen(
        &hWaveOut_,
        WAVE_MAPPER,
        &wfx,
        0,
        0,
        CALLBACK_NULL
    );

    if (result != MMSYSERR_NOERROR) {
        std::cerr << "错误: 无法打开WinMM音频设备 (错误码: " << result << ")" << std::endl;
        return false;
    }

    // 准备缓冲区
    for (int i = 0; i < numBuffers_; i++) {
        std::memset(&waveHeaders_[i], 0, sizeof(WAVEHDR));
        waveHeaders_[i].lpData = (LPSTR)buffers_[i].data();
        waveHeaders_[i].dwBufferLength = bufferSamples_ * 2 * sizeof(int16_t);
        waveHeaders_[i].dwFlags = 0;
        waveHeaders_[i].dwLoops = 0;

        result = waveOutPrepareHeader(hWaveOut_, &waveHeaders_[i], sizeof(WAVEHDR));
        if (result != MMSYSERR_NOERROR) {
            std::cerr << "错误: 无法准备WinMM缓冲区 " << i << std::endl;
            cleanupWaveOut();
            return false;
        }

        // 初始化时标记为DONE
        waveHeaders_[i].dwFlags |= WHDR_DONE;
    }

    // 设置音量
    setVolume(volume_);

    return true;
}

void AudioDriverWinMM::cleanupWaveOut() {
    if (!hWaveOut_) {
        return;
    }

    waveOutReset(hWaveOut_);

    for (int i = 0; i < numBuffers_; i++) {
        waveOutUnprepareHeader(hWaveOut_, &waveHeaders_[i], sizeof(WAVEHDR));
    }

    waveOutClose(hWaveOut_);
    hWaveOut_ = nullptr;
}

void AudioDriverWinMM::playThreadFunc() {
    // 设置线程优先级为TIME_CRITICAL
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    // 主循环
    while (playing_ && !stopRequested_) {
        int processedBuffers = 0;

        // 扫描所有缓冲区，填充标记为DONE的
        for (int i = 0; i < numBuffers_; i++) {
            if (waveHeaders_[i].dwFlags & WHDR_DONE) {
                if (paused_ || stopRequested_) {
                    break;
                }

                // 调用回调函数填充缓冲区
                int rendered = callback_(buffers_[i].data(), bufferSamples_ * 2, userData_);
                if (rendered <= 0) {
                    playing_ = false;
                    break;
                }

                // 提交缓冲区
                MMRESULT result = waveOutWrite(hWaveOut_, &waveHeaders_[i], sizeof(WAVEHDR));
                if (result != MMSYSERR_NOERROR) {
                    std::cerr << "错误: WinMM无法写入音频数据" << std::endl;
                    playing_ = false;
                    break;
                }

                processedBuffers++;
            }
        }

        // 如果没有处理任何缓冲区，短暂休眠
        if (processedBuffers == 0) {
            Sleep(1);
        }
    }

    // 等待所有缓冲区播放完成
    for (int i = 0; i < numBuffers_; i++) {
        while ((waveHeaders_[i].dwFlags & WHDR_DONE) == 0) {
            Sleep(1);
        }
    }

    playing_ = false;
}
