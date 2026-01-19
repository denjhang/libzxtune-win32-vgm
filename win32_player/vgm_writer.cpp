/**
 * @file vgm_writer.cpp
 * @brief VGM文件写入器实现
 */

#include "vgm_writer.h"
#include <iostream>
#include <cstring>
#include <algorithm>

// VGM文件头大小（v1.51+）
static const size_t VGM_HEADER_SIZE = 0x100;

// VGM命令定义
static const uint8_t VGM_CMD_AY8910_REG = 0xA0;  // AY8910寄存器写入
static const uint8_t VGM_CMD_DELAY_WORD = 0x61;  // 延迟 n 样本（2字节参数）
static const uint8_t VGM_CMD_DELAY_60HZ = 0x62;  // 延迟 735 样本（60Hz帧）
static const uint8_t VGM_CMD_DELAY_50HZ = 0x63;  // 延迟 882 样本（50Hz帧）
static const uint8_t VGM_CMD_END = 0x66;         // 数据结束

// 标准延迟值
static const uint32_t DELAY_60HZ = 735;   // 44100/60
static const uint32_t DELAY_50HZ = 882;   // 44100/50

VGMWriter::VGMWriter(const std::string& filename, uint32_t clockFreq, uint32_t sampleRate)
    : filename_(filename)
    , recording_(false)
    , clockFreq_(clockFreq)
    , sampleRate_(sampleRate)
    , totalSamples_(0)
    , commandCount_(0)
    , lastRegs_(14, 0)
    , firstFrame_(true)
{
}

VGMWriter::~VGMWriter() {
    if (recording_) {
        stop();
    }
}

bool VGMWriter::start() {
    if (recording_) {
        return false;
    }

    // 以二进制模式打开文件
    file_.open(filename_, std::ios::binary | std::ios::out | std::ios::trunc);
    if (!file_.is_open()) {
        std::cerr << "错误: 无法创建VGM文件: " << filename_ << std::endl;
        return false;
    }

    // 写入VGM文件头（先写入占位符，录制结束时更新）
    writeHeader();

    recording_ = true;
    totalSamples_ = 0;
    commandCount_ = 0;
    firstFrame_ = true;
    std::fill(lastRegs_.begin(), lastRegs_.end(), 0);

    std::cout << "VGM录制已开始: " << filename_ << std::endl;
    std::cout << "  时钟频率: " << clockFreq_ << " Hz" << std::endl;
    std::cout << "  采样率: " << sampleRate_ << " Hz" << std::endl;

    return true;
}

void VGMWriter::stop() {
    if (!recording_) {
        return;
    }

    // 写入数据结束标记
    writeEndOfData();

    // 更新文件头
    updateHeader();

    file_.close();
    recording_ = false;

    std::cout << "VGM录制已完成: " << filename_ << std::endl;
    std::cout << "  总样本数: " << totalSamples_ << " (" << (totalSamples_ / static_cast<float>(sampleRate_)) << " 秒)" << std::endl;
    std::cout << "  总命令数: " << commandCount_ << std::endl;
    std::cout << "  文件大小: " << file_.tellp() << " 字节" << std::endl;
}

void VGMWriter::writeHeader() {
    // 创建VGM v1.51文件头
    std::vector<uint8_t> header(VGM_HEADER_SIZE, 0);

    // 写入小端值的辅助宏
    auto writeLE32 = [&header](size_t offset, uint32_t value) {
        header[offset + 0] = (value >> 0) & 0xFF;
        header[offset + 1] = (value >> 8) & 0xFF;
        header[offset + 2] = (value >> 16) & 0xFF;
        header[offset + 3] = (value >> 24) & 0xFF;
    };

    auto writeLE16 = [&header](size_t offset, uint16_t value) {
        header[offset + 0] = (value >> 0) & 0xFF;
        header[offset + 1] = (value >> 8) & 0xFF;
    };

    // 0x00: "Vgm " 标识
    header[0x00] = 'V';
    header[0x01] = 'g';
    header[0x02] = 'm';
    header[0x03] = ' ';

    // 0x04: EOF偏移（相对于0x04，稍后更新）
    writeLE32(0x04, 0);

    // 0x08: 版本号（v1.51 = 0x00000151）
    writeLE32(0x08, VGM_VERSION);

    // 0x0C-0x73: 其他芯片时钟（全部设为0，表示不使用）
    // 已由memset初始化为0

    // 0x74: AY8910时钟频率
    writeLE32(0x74, clockFreq_);

    // 0x78: AY8910芯片类型（0=AY-3-8910, 0x10=YM2149）
    header[0x78] = 0x00;  // AY-3-8910

    // 0x79: AY8910标志（bit 0-1: 芯片类型, bit 2-3: 立体声标志）
    header[0x79] = 0x00;  // 标准AY-3-8910

    // 0x18: 总样本数（稍后更新）
    writeLE32(0x18, 0);

    // 0x1C: 循环偏移（不循环）
    writeLE32(0x1C, 0);

    // 0x20: 循环样本数（不循环）
    writeLE32(0x20, 0);

    // 0x24: 录制速率（采样率）
    writeLE32(0x24, sampleRate_);

    // 0x34: VGM数据偏移（相对于0x34）
    // VGM v1.50+数据从0x100开始，所以偏移 = 0x100 - 0x34 = 0xCC
    writeLE32(0x34, VGM_HEADER_SIZE - 0x34);

    // 写入文件头
    file_.write(reinterpret_cast<const char*>(header.data()), header.size());
}

void VGMWriter::updateHeader() {
    if (!file_.is_open()) {
        return;
    }

    // 保存当前文件位置
    std::streampos currentPos = file_.tellp();

    // 写入小端值的辅助函数
    auto writeLE32At = [this](size_t offset, uint32_t value) {
        file_.seekp(offset);
        uint8_t bytes[4] = {
            static_cast<uint8_t>((value >> 0) & 0xFF),
            static_cast<uint8_t>((value >> 8) & 0xFF),
            static_cast<uint8_t>((value >> 16) & 0xFF),
            static_cast<uint8_t>((value >> 24) & 0xFF)
        };
        file_.write(reinterpret_cast<const char*>(bytes), 4);
    };

    // 计算EOF偏移（相对于0x04）
    uint32_t eofOffset = static_cast<uint32_t>(currentPos) - 0x04;
    writeLE32At(0x04, eofOffset);

    // 更新总样本数
    writeLE32At(0x18, totalSamples_);

    // 恢复文件位置
    file_.seekp(currentPos);
}

void VGMWriter::writeEndOfData() {
    if (!recording_ || !file_.is_open()) {
        return;
    }

    // 写入数据结束命令
    uint8_t cmd = VGM_CMD_END;
    file_.write(reinterpret_cast<const char*>(&cmd), 1);
    commandCount_++;
}

void VGMWriter::writeAYRegister(uint8_t reg, uint8_t value) {
    if (!recording_ || !file_.is_open()) {
        return;
    }

    // AY-3-8910只有14个寄存器（0-13）
    if (reg > 13) {
        return;
    }

    // 优化：跳过没有变化的寄存器写入（除了包络寄存器13，它需要重新触发）
    if (!firstFrame_ && reg != 13 && lastRegs_[reg] == value) {
        return;
    }

    // 写入AY8910寄存器命令：0xA0 aa dd
    uint8_t cmd[3] = {
        VGM_CMD_AY8910_REG,
        reg,
        value
    };

    file_.write(reinterpret_cast<const char*>(cmd), 3);
    commandCount_++;

    // 更新寄存器状态
    lastRegs_[reg] = value;
}

void VGMWriter::writeDelay(uint32_t samples) {
    if (!recording_ || !file_.is_open() || samples == 0) {
        return;
    }

    writeOptimizedDelay(samples);
    totalSamples_ += samples;
}

void VGMWriter::writeOptimizedDelay(uint32_t samples) {
    // 优化：使用特殊的延迟命令以节省空间
    while (samples > 0) {
        if (samples == DELAY_60HZ) {
            // 使用60Hz延迟命令（1字节）
            uint8_t cmd = VGM_CMD_DELAY_60HZ;
            file_.write(reinterpret_cast<const char*>(&cmd), 1);
            samples = 0;
            commandCount_++;
        } else if (samples == DELAY_50HZ) {
            // 使用50Hz延迟命令（1字节）
            uint8_t cmd = VGM_CMD_DELAY_50HZ;
            file_.write(reinterpret_cast<const char*>(&cmd), 1);
            samples = 0;
            commandCount_++;
        } else if (samples <= 16) {
            // 对于小延迟（1-16样本），使用0x7n命令（1字节）
            uint8_t cmd = 0x70 + (samples - 1);
            file_.write(reinterpret_cast<const char*>(&cmd), 1);
            samples = 0;
            commandCount_++;
        } else {
            // 使用通用延迟命令（3字节）
            // 如果延迟很大，分批处理（最大65535样本每次）
            uint16_t delayAmount = (samples > 0xFFFF) ? 0xFFFF : static_cast<uint16_t>(samples);

            uint8_t cmd[3] = {
                VGM_CMD_DELAY_WORD,
                static_cast<uint8_t>((delayAmount >> 0) & 0xFF),
                static_cast<uint8_t>((delayAmount >> 8) & 0xFF)
            };

            file_.write(reinterpret_cast<const char*>(cmd), 3);
            samples -= delayAmount;
            commandCount_++;
        }
    }
}

void VGMWriter::writeAYFrame(const uint8_t registers[14]) {
    if (!recording_ || !file_.is_open()) {
        return;
    }

    // 写入所有改变的寄存器
    for (uint8_t reg = 0; reg < 14; reg++) {
        writeAYRegister(reg, registers[reg]);
    }

    firstFrame_ = false;
}
