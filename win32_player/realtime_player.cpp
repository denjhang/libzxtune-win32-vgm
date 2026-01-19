/**
 * @file realtime_player.cpp
 * @brief 实时音频播放器实现（基于WinMM waveOut）
 */

#include "realtime_player.h"
#include <iostream>
#include <cstring>

RealtimePlayer::RealtimePlayer()
    : hWaveOut_(nullptr)
    , playing_(false)
    , paused_(false)
    , stopRequested_(false)
    , volume_(75)
{
    std::memset(waveHeaders_, 0, sizeof(waveHeaders_));

    // 预分配缓冲区
    for (int i = 0; i < NUM_BUFFERS; i++) {
        buffers_[i].resize(BUFFER_SAMPLES * 2); // 立体声
    }
}

RealtimePlayer::~RealtimePlayer() {
    stop();
    cleanupWaveOut();
}

bool RealtimePlayer::loadFile(const std::string& filename) {
    // 停止当前播放
    stop();

    // 加载文件
    if (!wrapper_.loadFile(filename)) {
        return false;
    }

    std::cout << "成功加载文件: " << filename << std::endl;
    std::cout << "标题: " << wrapper_.getTitle() << std::endl;
    std::cout << "作者: " << wrapper_.getAuthor() << std::endl;
    std::cout << "格式: " << wrapper_.getFormat() << std::endl;
    std::cout << "时长: " << (wrapper_.getDurationMs() / 1000) << " 秒" << std::endl;

    return true;
}

void RealtimePlayer::setSampleRate(int sampleRate) {
    wrapper_.setSampleRate(sampleRate);
}

bool RealtimePlayer::initWaveOut() {
    // 设置波形格式
    WAVEFORMATEX wfx;
    std::memset(&wfx, 0, sizeof(WAVEFORMATEX));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;  // 立体声
    wfx.nSamplesPerSec = wrapper_.getSampleRate();
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = wfx.nChannels * wfx.wBitsPerSample / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
    wfx.cbSize = 0;

    // 打开waveOut设备
    MMRESULT result = waveOutOpen(
        &hWaveOut_,
        WAVE_MAPPER,  // 使用默认设备
        &wfx,
        0,            // 不使用回调
        0,            // 不使用用户数据
        CALLBACK_NULL // 让系统自动管理缓冲区状态
    );

    if (result != MMSYSERR_NOERROR) {
        std::cerr << "错误: 无法打开音频设备 (错误码: " << result << ")" << std::endl;
        return false;
    }

    // 准备缓冲区
    for (int i = 0; i < NUM_BUFFERS; i++) {
        waveHeaders_[i].lpData = (LPSTR)buffers_[i].data();
        waveHeaders_[i].dwBufferLength = BUFFER_SAMPLES * 2 * sizeof(int16_t);
        waveHeaders_[i].dwFlags = 0;
        waveHeaders_[i].dwLoops = 0;

        result = waveOutPrepareHeader(hWaveOut_, &waveHeaders_[i], sizeof(WAVEHDR));
        if (result != MMSYSERR_NOERROR) {
            std::cerr << "错误: 无法准备音频缓冲区 " << i << std::endl;
            cleanupWaveOut();
            return false;
        }

        // 参考libvgm: 初始化时标记为DONE，表示缓冲区可用
        waveHeaders_[i].dwFlags |= WHDR_DONE;
    }

    // 设置音量
    DWORD vol = (volume_ * 0xFFFF / 100);
    DWORD stereoVol = (vol << 16) | vol;
    waveOutSetVolume(hWaveOut_, stereoVol);

    return true;
}

void RealtimePlayer::cleanupWaveOut() {
    if (!hWaveOut_) {
        return;
    }

    // 重置设备
    waveOutReset(hWaveOut_);

    // 取消准备缓冲区
    for (int i = 0; i < NUM_BUFFERS; i++) {
        if (waveHeaders_[i].dwFlags & WHDR_PREPARED) {
            waveOutUnprepareHeader(hWaveOut_, &waveHeaders_[i], sizeof(WAVEHDR));
        }
    }

    // 关闭设备
    waveOutClose(hWaveOut_);
    hWaveOut_ = nullptr;
}

bool RealtimePlayer::play() {
    if (!wrapper_.isLoaded()) {
        std::cerr << "错误: 未加载音乐文件" << std::endl;
        return false;
    }

    if (playing_) {
        return true;  // 已在播放
    }

    // 初始化音频设备
    if (!initWaveOut()) {
        return false;
    }

    // 重置状态
    playing_ = true;
    paused_ = false;
    stopRequested_ = false;

    // 启动播放线程
    playThread_ = std::thread(&RealtimePlayer::playThreadFunc, this);

    return true;
}

void RealtimePlayer::playThreadFunc() {
    // 参考libvgm: 设置线程优先级为TIME_CRITICAL以减少音频卡顿
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    // 主循环：参考libvgm的实现
    while (playing_ && !stopRequested_) {
        int processedBuffers = 0;

        // 扫描所有缓冲区，填充标记为DONE的
        for (int i = 0; i < NUM_BUFFERS; i++) {
            if (waveHeaders_[i].dwFlags & WHDR_DONE) {
                // 暂停处理
                if (paused_) {
                    break;
                }

                if (stopRequested_) {
                    break;
                }

                // 填充缓冲区
                if (!fillBuffer(buffers_[i].data(), BUFFER_SAMPLES * 2)) {
                    // 播放结束
                    playing_ = false;
                    break;
                }

                // 提交缓冲区
                MMRESULT result = waveOutWrite(hWaveOut_, &waveHeaders_[i], sizeof(WAVEHDR));
                if (result != MMSYSERR_NOERROR) {
                    std::cerr << "错误: 无法写入音频数据 (错误码: " << result << ")" << std::endl;
                    playing_ = false;
                    break;
                }

                processedBuffers++;
            }
        }

        // 如果没有处理任何缓冲区，短暂休眠以避免CPU占用过高
        // 参考libvgm: Sleep(1) 而不是 Sleep(10)
        if (processedBuffers == 0) {
            Sleep(1);
        }
    }

    // 等待所有缓冲区播放完成
    for (int i = 0; i < NUM_BUFFERS; i++) {
        while ((waveHeaders_[i].dwFlags & WHDR_DONE) == 0) {
            Sleep(1);
        }
    }

    playing_ = false;
    std::cout << "\n播放完成" << std::endl;
}

bool RealtimePlayer::fillBuffer(int16_t* buffer, int samples) {
    int rendered = wrapper_.renderSamples(buffer, samples);

    if (rendered <= 0) {
        return false;  // 播放结束
    }

    // 如果渲染的样本数少于请求的，用静音填充剩余部分
    if (rendered < samples) {
        std::memset(buffer + rendered, 0, (samples - rendered) * sizeof(int16_t));
    }

    return true;
}

void RealtimePlayer::pause() {
    if (playing_ && !paused_) {
        paused_ = true;
        waveOutPause(hWaveOut_);
        std::cout << "播放已暂停" << std::endl;
    }
}

void RealtimePlayer::resume() {
    if (playing_ && paused_) {
        paused_ = false;
        waveOutRestart(hWaveOut_);
        std::cout << "继续播放" << std::endl;
    }
}

void RealtimePlayer::stop() {
    if (!playing_) {
        return;
    }

    std::cout << "停止播放..." << std::endl;

    // 设置停止标志
    stopRequested_ = true;
    paused_ = false;

    // 等待播放线程结束
    if (playThread_.joinable()) {
        playThread_.join();
    }

    // 清理音频设备
    cleanupWaveOut();

    // 重置包装器
    wrapper_.reset();

    playing_ = false;
    stopRequested_ = false;

    std::cout << "已停止" << std::endl;
}

void RealtimePlayer::seek(int positionMs) {
    wrapper_.seekToPosition(positionMs);
}

int RealtimePlayer::getCurrentPositionMs() const {
    return wrapper_.getCurrentPositionMs();
}

int RealtimePlayer::getDurationMs() const {
    return wrapper_.getDurationMs();
}

bool RealtimePlayer::isPlaying() const {
    return playing_ && !paused_;
}

bool RealtimePlayer::isPaused() const {
    return paused_;
}

bool RealtimePlayer::isLoaded() const {
    return wrapper_.isLoaded();
}

void RealtimePlayer::setVolume(int volume) {
    volume_ = std::max(0, std::min(100, volume));

    if (hWaveOut_) {
        DWORD vol = (volume_ * 0xFFFF / 100);
        DWORD stereoVol = (vol << 16) | vol;
        waveOutSetVolume(hWaveOut_, stereoVol);
    }
}

int RealtimePlayer::getVolume() const {
    return volume_;
}

std::string RealtimePlayer::getTitle() const {
    return wrapper_.getTitle();
}

std::string RealtimePlayer::getAuthor() const {
    return wrapper_.getAuthor();
}

std::string RealtimePlayer::getFormat() const {
    return wrapper_.getFormat();
}

void CALLBACK RealtimePlayer::waveOutCallback(
    HWAVEOUT hwo,
    UINT uMsg,
    DWORD_PTR dwInstance,
    DWORD_PTR dwParam1,
    DWORD_PTR dwParam2)
{
    // 当前实现不需要回调处理
    // 使用轮询方式检查缓冲区状态
}
