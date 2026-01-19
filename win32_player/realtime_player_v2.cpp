/**
 * @file realtime_player_v2.cpp
 * @brief 实时音频播放器实现（支持多音频API）
 */

#include "realtime_player_v2.h"
#include "audio_driver_winmm.h"
#include "audio_driver_dsound.h"
#include <iostream>

RealtimePlayerV2::RealtimePlayerV2(AudioAPI api)
    : sampleRate_(44100)
    , audioAPI_(api)
{
    // 创建对应的音频驱动
    switch (api) {
        case AudioAPI::WinMM:
            audioDriver_ = std::make_unique<AudioDriverWinMM>();
            break;
        case AudioAPI::DirectSound:
            audioDriver_ = std::make_unique<AudioDriverDSound>();
            break;
        default:
            audioDriver_ = std::make_unique<AudioDriverWinMM>();
            break;
    }
}

RealtimePlayerV2::~RealtimePlayerV2() {
    stop();
}

bool RealtimePlayerV2::loadFile(const std::string& filename) {
    return wrapper_.loadFile(filename);
}

void RealtimePlayerV2::setSampleRate(int sampleRate) {
    sampleRate_ = sampleRate;
    wrapper_.setSampleRate(sampleRate);
}

bool RealtimePlayerV2::play() {
    if (!wrapper_.isLoaded()) {
        return false;
    }

    // 获取每帧样本数（立体声int16）
    int frameDurationMs = 20;  // PT3等格式通常是20ms/帧
    int samplesPerFrame = (sampleRate_ * frameDurationMs / 1000) * 2;  // 立体声

    // 计算缓冲区配置
    // 对于WinMM: 使用大缓冲区(5帧)以保证流畅
    // 对于DirectSound: 使用小缓冲区(1帧)以降低延迟
    int bufferSamples, numBuffers;
    if (audioAPI_ == AudioAPI::WinMM) {
        bufferSamples = samplesPerFrame * 5 / 2;  // 5帧的样本数除以2（单声道计数）
        numBuffers = 10;
    } else {
        bufferSamples = samplesPerFrame / 2;      // 1帧的样本数除以2
        numBuffers = 10;
    }

    // 初始化音频驱动
    if (!audioDriver_->init(sampleRate_, 2, 16, bufferSamples, numBuffers)) {
        std::cerr << "错误: 无法初始化音频驱动" << std::endl;
        return false;
    }

    // 启动播放
    if (!audioDriver_->start(&RealtimePlayerV2::audioCallback, this)) {
        std::cerr << "错误: 无法启动音频播放" << std::endl;
        return false;
    }

    return true;
}

void RealtimePlayerV2::pause() {
    audioDriver_->pause();
}

void RealtimePlayerV2::resume() {
    audioDriver_->resume();
}

void RealtimePlayerV2::stop() {
    audioDriver_->stop();
}

void RealtimePlayerV2::seek(int positionMs) {
    wrapper_.seekToPosition(positionMs);
}

int RealtimePlayerV2::getCurrentPositionMs() const {
    return wrapper_.getCurrentPositionMs();
}

int RealtimePlayerV2::getDurationMs() const {
    return wrapper_.getDurationMs();
}

bool RealtimePlayerV2::isPlaying() const {
    // 这里需要添加状态检查
    return wrapper_.isLoaded();
}

bool RealtimePlayerV2::isPaused() const {
    // 这里需要添加状态检查
    return false;
}

bool RealtimePlayerV2::isLoaded() const {
    return wrapper_.isLoaded();
}

void RealtimePlayerV2::setVolume(int volume) {
    audioDriver_->setVolume(volume);
}

int RealtimePlayerV2::getVolume() const {
    return audioDriver_->getVolume();
}

std::string RealtimePlayerV2::getTitle() const {
    return wrapper_.getTitle();
}

std::string RealtimePlayerV2::getAuthor() const {
    return wrapper_.getAuthor();
}

std::string RealtimePlayerV2::getFormat() const {
    return wrapper_.getFormat();
}

std::string RealtimePlayerV2::getAudioAPIName() const {
    return audioDriver_->getName();
}

int RealtimePlayerV2::getLatencyMs() const {
    return audioDriver_->getLatencyMs();
}

// 静态回调函数
int RealtimePlayerV2::audioCallback(int16_t* buffer, int samples, void* userData) {
    RealtimePlayerV2* player = static_cast<RealtimePlayerV2*>(userData);
    return player->fillBuffer(buffer, samples);
}

// 实例回调函数
int RealtimePlayerV2::fillBuffer(int16_t* buffer, int samples) {
    return wrapper_.renderSamples(buffer, samples);
}

// VGM录制功能
bool RealtimePlayerV2::startVGMRecording(const std::string& filename, bool silentMode) {
    return wrapper_.startVGMRecording(filename, silentMode);
}

void RealtimePlayerV2::stopVGMRecording() {
    wrapper_.stopVGMRecording();
}

bool RealtimePlayerV2::isRecordingVGM() const {
    return wrapper_.isRecordingVGM();
}

// 直接渲染样本（用于静默模式快速录制）
int RealtimePlayerV2::renderSamplesDirect(int16_t* buffer, int maxSamples) {
    return wrapper_.renderSamples(buffer, maxSamples);
}
