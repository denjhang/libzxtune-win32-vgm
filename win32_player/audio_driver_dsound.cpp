/**
 * @file audio_driver_dsound.cpp
 * @brief DirectSound音频驱动实现（参考libvgm）
 */

#include "audio_driver_dsound.h"
#include <iostream>
#include <cstring>

// 需要链接dsound.lib和uuid.lib

AudioDriverDSound::AudioDriverDSound()
    : pDS_(nullptr)
    , pDSBuffer_(nullptr)
    , hWnd_(nullptr)
    , sampleRate_(44100)
    , bufferSamples_(0)
    , numBuffers_(0)
    , bufSegSize_(0)
    , bufSize_(0)
    , volume_(75)
    , writePos_(0)
    , callback_(nullptr)
    , userData_(nullptr)
    , playing_(false)
    , paused_(false)
    , stopRequested_(false)
{
    // 获取控制台窗口句柄
    hWnd_ = GetConsoleWindow();
    if (!hWnd_) {
        hWnd_ = GetDesktopWindow();
    }
}

AudioDriverDSound::~AudioDriverDSound() {
    stop();
}

bool AudioDriverDSound::init(int sampleRate, int channels, int bitsPerSample,
                            int bufferSamples, int numBuffers) {
    sampleRate_ = sampleRate;
    bufferSamples_ = bufferSamples;
    numBuffers_ = numBuffers;

    // 计算缓冲区大小
    bufSegSize_ = bufferSamples * channels * (bitsPerSample / 8);
    bufSize_ = bufSegSize_ * numBuffers;

    // 分配临时缓冲区
    tempBuffer_.resize(bufferSamples * 2);  // 立体声

    // 初始化COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        std::cerr << "错误: 无法初始化COM" << std::endl;
        return false;
    }

    // 创建DirectSound对象
    hr = DirectSoundCreate8(nullptr, &pDS_, nullptr);
    if (FAILED(hr)) {
        std::cerr << "错误: 无法创建DirectSound对象" << std::endl;
        return false;
    }

    // 设置协作级别
    hr = pDS_->SetCooperativeLevel(hWnd_, DSSCL_PRIORITY);
    if (FAILED(hr)) {
        std::cerr << "错误: 无法设置DirectSound协作级别" << std::endl;
        pDS_->Release();
        pDS_ = nullptr;
        return false;
    }

    // 设置波形格式
    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = channels;
    wfx.nSamplesPerSec = sampleRate;
    wfx.wBitsPerSample = bitsPerSample;
    wfx.nBlockAlign = wfx.nChannels * wfx.wBitsPerSample / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
    wfx.cbSize = 0;

    // 创建次级缓冲区
    DSBUFFERDESC bufferDesc = {};
    bufferDesc.dwSize = sizeof(DSBUFFERDESC);
    bufferDesc.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2;
    bufferDesc.dwBufferBytes = bufSize_;
    bufferDesc.lpwfxFormat = &wfx;

    hr = pDS_->CreateSoundBuffer(&bufferDesc, &pDSBuffer_, nullptr);
    if (FAILED(hr)) {
        std::cerr << "错误: 无法创建DirectSound缓冲区" << std::endl;
        pDS_->Release();
        pDS_ = nullptr;
        return false;
    }

    return true;
}

bool AudioDriverDSound::start(AudioFillCallback callback, void* userData) {
    if (playing_ || !pDSBuffer_) {
        return false;
    }

    callback_ = callback;
    userData_ = userData;

    // 清空缓冲区
    void* ptr1 = nullptr;
    void* ptr2 = nullptr;
    DWORD size1 = 0, size2 = 0;
    HRESULT hr = pDSBuffer_->Lock(0, bufSize_, &ptr1, &size1, &ptr2, &size2, 0);
    if (SUCCEEDED(hr)) {
        if (ptr1) memset(ptr1, 0, size1);
        if (ptr2) memset(ptr2, 0, size2);
        pDSBuffer_->Unlock(ptr1, size1, ptr2, size2);
    }

    writePos_ = 0;

    // 开始播放（循环模式）
    hr = pDSBuffer_->Play(0, 0, DSBPLAY_LOOPING);
    if (FAILED(hr)) {
        std::cerr << "错误: 无法开始DirectSound播放" << std::endl;
        return false;
    }

    playing_ = true;
    stopRequested_ = false;
    playThread_ = std::thread(&AudioDriverDSound::playThreadFunc, this);

    return true;
}

void AudioDriverDSound::stop() {
    if (!playing_) {
        return;
    }

    stopRequested_ = true;
    if (playThread_.joinable()) {
        playThread_.join();
    }

    if (pDSBuffer_) {
        pDSBuffer_->Stop();
        pDSBuffer_->Release();
        pDSBuffer_ = nullptr;
    }

    if (pDS_) {
        pDS_->Release();
        pDS_ = nullptr;
    }

    playing_ = false;
}

void AudioDriverDSound::pause() {
    if (playing_ && !paused_ && pDSBuffer_) {
        pDSBuffer_->Stop();
        paused_ = true;
    }
}

void AudioDriverDSound::resume() {
    if (playing_ && paused_ && pDSBuffer_) {
        pDSBuffer_->Play(0, 0, DSBPLAY_LOOPING);
        paused_ = false;
    }
}

void AudioDriverDSound::setVolume(int volume) {
    volume_ = std::max(0, std::min(100, volume));
    if (pDSBuffer_) {
        // DirectSound音量范围是DSBVOLUME_MIN (-10000) 到 DSBVOLUME_MAX (0)
        // 0% = -10000, 100% = 0
        LONG dsVolume = (volume_ == 0) ? DSBVOLUME_MIN :
                        (LONG)((volume_ - 100) * 100);
        pDSBuffer_->SetVolume(dsVolume);
    }
}

int AudioDriverDSound::getVolume() const {
    return volume_;
}

int AudioDriverDSound::getLatencyMs() const {
    return (bufferSamples_ * 1000 / sampleRate_) * numBuffers_;
}

DWORD AudioDriverDSound::getFreeBytes() {
    if (!pDSBuffer_) {
        return 0;
    }

    DWORD playPos = 0;
    HRESULT hr = pDSBuffer_->GetCurrentPosition(&playPos, nullptr);
    if (FAILED(hr)) {
        return 0;
    }

    DWORD freeBytes;
    if (writePos_ <= playPos) {
        freeBytes = (bufSize_ - playPos) + writePos_;
    } else {
        freeBytes = writePos_ - playPos;
    }

    // 返回可用空间，但保留一个段的空间避免追上播放位置
    if (freeBytes > bufSegSize_) {
        return bufSize_ - freeBytes;
    }
    return 0;
}

bool AudioDriverDSound::writeBuffer(const void* data, DWORD dataSize) {
    if (!pDSBuffer_) {
        return false;
    }

    void* ptr1 = nullptr;
    void* ptr2 = nullptr;
    DWORD size1 = 0, size2 = 0;

    HRESULT hr = pDSBuffer_->Lock(writePos_, dataSize, &ptr1, &size1, &ptr2, &size2, 0);
    if (FAILED(hr)) {
        return false;
    }

    // 复制数据
    if (ptr1) {
        memcpy(ptr1, data, size1);
        writePos_ += size1;
        if (writePos_ >= (DWORD)bufSize_) {
            writePos_ -= bufSize_;
        }
    }
    if (ptr2) {
        memcpy(ptr2, (const char*)data + size1, size2);
        writePos_ += size2;
    }

    pDSBuffer_->Unlock(ptr1, size1, ptr2, size2);
    return true;
}

void AudioDriverDSound::playThreadFunc() {
    // 设置线程优先级
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    while (playing_ && !stopRequested_) {
        int processedBuffers = 0;

        // 如果有足够的空间，填充缓冲区
        while (getFreeBytes() >= (DWORD)bufSegSize_ && !stopRequested_) {
            if (paused_) {
                break;
            }

            // 调用回调函数填充临时缓冲区
            int rendered = callback_(tempBuffer_.data(), bufferSamples_ * 2, userData_);
            if (rendered <= 0) {
                playing_ = false;
                break;
            }

            // 写入DirectSound缓冲区
            if (!writeBuffer(tempBuffer_.data(), bufSegSize_)) {
                std::cerr << "错误: DirectSound无法写入音频数据" << std::endl;
                playing_ = false;
                break;
            }

            processedBuffers++;
        }

        // 如果没有处理任何缓冲区，短暂休眠
        if (processedBuffers == 0) {
            Sleep(1);
        }
    }

    playing_ = false;
}
