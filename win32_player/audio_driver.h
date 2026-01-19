/**
 * @file audio_driver.h
 * @brief 音频驱动抽象接口
 */

#pragma once

#include <cstdint>
#include <string>

/**
 * 音频驱动回调函数类型
 * @param buffer 输出缓冲区
 * @param samples 需要的样本数（立体声int16总数）
 * @return 实际渲染的样本数
 */
typedef int (*AudioFillCallback)(int16_t* buffer, int samples, void* userData);

/**
 * 音频驱动抽象基类
 */
class AudioDriver {
public:
    virtual ~AudioDriver() = default;

    /**
     * 初始化音频设备
     * @param sampleRate 采样率
     * @param channels 声道数
     * @param bitsPerSample 位深度
     * @param bufferSamples 每个缓冲区的样本数
     * @param numBuffers 缓冲区数量
     * @return 成功返回true
     */
    virtual bool init(int sampleRate, int channels, int bitsPerSample,
                     int bufferSamples, int numBuffers) = 0;

    /**
     * 启动播放
     * @param callback 音频填充回调函数
     * @param userData 用户数据指针
     * @return 成功返回true
     */
    virtual bool start(AudioFillCallback callback, void* userData) = 0;

    /**
     * 停止播放
     */
    virtual void stop() = 0;

    /**
     * 暂停播放
     */
    virtual void pause() = 0;

    /**
     * 恢复播放
     */
    virtual void resume() = 0;

    /**
     * 设置音量 (0-100)
     */
    virtual void setVolume(int volume) = 0;

    /**
     * 获取音量 (0-100)
     */
    virtual int getVolume() const = 0;

    /**
     * 获取延迟（毫秒）
     */
    virtual int getLatencyMs() const = 0;

    /**
     * 获取驱动名称
     */
    virtual std::string getName() const = 0;
};
