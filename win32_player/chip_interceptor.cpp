/**
 * @file chip_interceptor.cpp
 * @brief AY芯片寄存器拦截器实现
 */

#include "chip_interceptor.h"
#include <algorithm>

ChipInterceptor::ChipInterceptor()
    : enabled_(false)
    , currentRegisters_(14, 0)
{
}

void ChipInterceptor::setRegisterWriteCallback(RegisterWriteCallback callback) {
    regWriteCallback_ = callback;
}

void ChipInterceptor::setFrameCallback(FrameCallback callback) {
    frameCallback_ = callback;
}

void ChipInterceptor::setDelayCallback(DelayCallback callback) {
    delayCallback_ = callback;
}

void ChipInterceptor::onRegisterWrite(uint8_t reg, uint8_t value) {
    if (!enabled_ || reg > 13) {
        return;
    }

    // 更新当前状态
    currentRegisters_[reg] = value;

    // 调用回调
    if (regWriteCallback_) {
        regWriteCallback_(reg, value);
    }
}

void ChipInterceptor::onFrame(const uint8_t registers[14], uint16_t changedMask) {
    if (!enabled_) {
        return;
    }

    // 更新当前状态
    std::copy(registers, registers + 14, currentRegisters_.begin());

    // 如果有帧回调，调用它
    if (frameCallback_) {
        frameCallback_(registers);
    }

    // 如果没有帧回调但有寄存器回调，逐个调用
    if (!frameCallback_ && regWriteCallback_) {
        for (uint8_t reg = 0; reg < 14; reg++) {
            if (changedMask & (1 << reg)) {
                regWriteCallback_(reg, registers[reg]);
            }
        }
    }
}

void ChipInterceptor::onDelay(uint32_t samples) {
    if (!enabled_ || samples == 0) {
        return;
    }

    if (delayCallback_) {
        delayCallback_(samples);
    }
}

void ChipInterceptor::reset() {
    std::fill(currentRegisters_.begin(), currentRegisters_.end(), 0);
}
