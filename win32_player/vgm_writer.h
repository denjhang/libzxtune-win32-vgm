/**
 * @file vgm_writer.h
 * @brief VGM文件写入器 - 实时记录AY-3-8910芯片寄存器操作
 */

#pragma once

#include <string>
#include <vector>
#include <fstream>
#include <cstdint>

/**
 * @class VGMWriter
 * @brief VGM文件写入器，记录AY-3-8910芯片的寄存器写入序列
 *
 * VGM (Video Game Music) 格式用于精确记录芯片音乐的寄存器操作序列
 * 支持实时写入，播放时同步记录所有AY寄存器变化
 */
class VGMWriter {
public:
    /**
     * @brief 构造函数
     * @param filename 输出VGM文件路径
     * @param clockFreq AY芯片时钟频率（Hz），ZX Spectrum典型值：1773400
     * @param sampleRate 音频采样率（Hz），默认44100
     */
    VGMWriter(const std::string& filename, uint32_t clockFreq = 1773400, uint32_t sampleRate = 44100);

    ~VGMWriter();

    /**
     * @brief 开始VGM录制
     * @return 成功返回true
     */
    bool start();

    /**
     * @brief 停止VGM录制并完成文件写入
     */
    void stop();

    /**
     * @brief 写入AY-3-8910寄存器操作
     * @param reg 寄存器地址（0-13）
     * @param value 寄存器值
     */
    void writeAYRegister(uint8_t reg, uint8_t value);

    /**
     * @brief 写入延迟命令（用于时间同步）
     * @param samples 延迟的样本数
     */
    void writeDelay(uint32_t samples);

    /**
     * @brief 批量写入多个寄存器
     * @param registers 14字节的寄存器数组
     */
    void writeAYFrame(const uint8_t registers[14]);

    /**
     * @brief 检查是否正在录制
     */
    bool isRecording() const { return recording_; }

    /**
     * @brief 获取已录制的样本数
     */
    uint32_t getTotalSamples() const { return totalSamples_; }

    /**
     * @brief 获取已录制的命令数
     */
    uint32_t getCommandCount() const { return commandCount_; }

private:
    /**
     * @brief 写入VGM文件头
     */
    void writeHeader();

    /**
     * @brief 更新VGM文件头（在录制结束时）
     */
    void updateHeader();

    /**
     * @brief 写入数据结束标记
     */
    void writeEndOfData();

    /**
     * @brief 优化延迟命令（使用0x62/0x63代替0x61以节省空间）
     * @param samples 延迟样本数
     */
    void writeOptimizedDelay(uint32_t samples);

private:
    std::string filename_;          // 输出文件名
    std::ofstream file_;            // 文件流
    bool recording_;                // 是否正在录制

    uint32_t clockFreq_;            // AY芯片时钟频率
    uint32_t sampleRate_;           // 采样率

    uint32_t totalSamples_;         // 总样本数
    uint32_t commandCount_;         // 命令计数

    std::vector<uint8_t> lastRegs_; // 上一帧的寄存器状态（用于优化）
    bool firstFrame_;               // 是否是第一帧

    static const uint32_t VGM_IDENT = 0x206D6756;  // "Vgm " 标识
    static const uint32_t VGM_VERSION = 0x00000151; // VGM v1.51
};
