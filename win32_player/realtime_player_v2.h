/**
 * @file realtime_player_v2.h
 * @brief 实时音频播放器（支持多音频API）
 */

#pragma once

#include "zxtune_wrapper.h"
#include "audio_driver.h"
#include <string>
#include <memory>

enum class AudioAPI {
    WinMM,
    DirectSound
};

/**
 * 实时音频播放器
 * 支持WinMM和DirectSound音频API
 */
class RealtimePlayerV2 {
public:
    RealtimePlayerV2(AudioAPI api = AudioAPI::DirectSound);
    ~RealtimePlayerV2();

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

    // 获取音频API名称
    std::string getAudioAPIName() const;

    // 获取延迟（毫秒）
    int getLatencyMs() const;

    // VGM录制功能
    bool startVGMRecording(const std::string& filename, bool silentMode = false);
    void stopVGMRecording();
    bool isRecordingVGM() const;

    // 直接渲染样本（用于静默模式快速录制）
    int renderSamplesDirect(int16_t* buffer, int maxSamples);

private:
    ZXTuneWin32Wrapper wrapper_;
    std::unique_ptr<AudioDriver> audioDriver_;
    int sampleRate_;
    AudioAPI audioAPI_;

    // 音频回调函数（静态）
    static int audioCallback(int16_t* buffer, int samples, void* userData);

    // 实例音频回调
    int fillBuffer(int16_t* buffer, int samples);
};
