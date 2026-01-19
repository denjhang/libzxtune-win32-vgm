/**
 * @file chip_interceptor.h
 * @brief AY芯片寄存器拦截器 - 用于VGM录制
 */

#pragma once

#include <cstdint>
#include <vector>
#include <functional>

/**
 * @class ChipInterceptor
 * @brief 拦截并记录AY-3-8910芯片的寄存器操作
 *
 * 该类作为透明代理，拦截所有寄存器写入操作并转发给回调函数
 * 用于在播放音乐的同时实时记录VGM数据
 */
class ChipInterceptor {
public:
    // 寄存器写入回调函数类型：void(reg, value)
    typedef std::function<void(uint8_t, uint8_t)> RegisterWriteCallback;

    // 帧回调函数类型：void(registers[14])
    typedef std::function<void(const uint8_t*)> FrameCallback;

    // 延迟回调函数类型：void(samples)
    typedef std::function<void(uint32_t)> DelayCallback;

    /**
     * @brief 构造函数
     */
    ChipInterceptor();

    /**
     * @brief 设置寄存器写入回调
     */
    void setRegisterWriteCallback(RegisterWriteCallback callback);

    /**
     * @brief 设置帧回调
     */
    void setFrameCallback(FrameCallback callback);

    /**
     * @brief 设置延迟回调
     */
    void setDelayCallback(DelayCallback callback);

    /**
     * @brief 记录单个寄存器写入
     * @param reg 寄存器地址（0-13）
     * @param value 寄存器值
     */
    void onRegisterWrite(uint8_t reg, uint8_t value);

    /**
     * @brief 记录完整的寄存器帧
     * @param registers 14字节的寄存器数组
     * @param changedMask 标识哪些寄存器改变的位掩码（bit 0-13）
     */
    void onFrame(const uint8_t registers[14], uint16_t changedMask = 0x3FFF);

    /**
     * @brief 记录时间延迟
     * @param samples 延迟的样本数
     */
    void onDelay(uint32_t samples);

    /**
     * @brief 启用/禁用拦截
     */
    void setEnabled(bool enabled) { enabled_ = enabled; }

    /**
     * @brief 检查是否启用
     */
    bool isEnabled() const { return enabled_; }

    /**
     * @brief 重置拦截器状态
     */
    void reset();

    /**
     * @brief 获取当前寄存器状态
     */
    const uint8_t* getCurrentRegisters() const { return currentRegisters_.data(); }

private:
    bool enabled_;                          // 是否启用拦截
    std::vector<uint8_t> currentRegisters_; // 当前寄存器状态（14字节）

    RegisterWriteCallback regWriteCallback_;
    FrameCallback frameCallback_;
    DelayCallback delayCallback_;
};
