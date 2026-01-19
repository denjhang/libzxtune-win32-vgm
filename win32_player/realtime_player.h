/**
 * @file realtime_player.h
 * @brief 实时音频播放器（基于WinMM waveOut）
 */

#pragma once

#include <windows.h>
#include <mmsystem.h>
#include <vector>
#include <atomic>
#include <thread>
#include "zxtune_wrapper.h"

/**
 * 基于WinMM的实时音频播放器
 * 使用waveOut API实现低延迟音频输出
 */
class RealtimePlayer {
public:
    RealtimePlayer();
    ~RealtimePlayer();

    // 加载音乐文件
    bool loadFile(const std::string& filename);

    // 设置采样率
    void setSampleRate(int sampleRate);

    // 播放控制
    bool play();
    void pause();
    void resume();
    void stop();

    // 位置控制
    void seek(int positionMs);
    int getCurrentPositionMs() const;
    int getDurationMs() const;

    // 状态查询
    bool isPlaying() const;
    bool isPaused() const;
    bool isLoaded() const;

    // 音量控制（0-100）
    void setVolume(int volume);
    int getVolume() const;

    // 获取音乐信息
    std::string getTitle() const;
    std::string getAuthor() const;
    std::string getFormat() const;

private:
    // 音频缓冲区数量
    static const int NUM_BUFFERS = 10;
    // 每个缓冲区的样本数（8820 = 1764*5 = 5帧，约100ms @ 44.1kHz）
    // 必须是每帧样本数(1764)的整数倍，避免浪费样本
    static const int BUFFER_SAMPLES = 8820;

    // WinMM相关
    HWAVEOUT hWaveOut_;
    WAVEHDR waveHeaders_[NUM_BUFFERS];
    std::vector<int16_t> buffers_[NUM_BUFFERS];

    // ZXTune包装器
    ZXTuneWin32Wrapper wrapper_;

    // 播放状态
    std::atomic<bool> playing_;
    std::atomic<bool> paused_;
    std::atomic<bool> stopRequested_;

    // 音量（0-100）
    int volume_;

    // 播放线程
    std::thread playThread_;

    // 初始化和清理
    bool initWaveOut();
    void cleanupWaveOut();

    // 播放线程函数
    void playThreadFunc();

    // 填充缓冲区
    bool fillBuffer(int16_t* buffer, int samples);

    // waveOut回调（静态）
    static void CALLBACK waveOutCallback(
        HWAVEOUT hwo,
        UINT uMsg,
        DWORD_PTR dwInstance,
        DWORD_PTR dwParam1,
        DWORD_PTR dwParam2
    );
};
