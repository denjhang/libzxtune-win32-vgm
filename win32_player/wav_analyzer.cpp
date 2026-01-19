/**
 * WAV文件音量和幅度分析工具
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include <iomanip>

#pragma pack(push, 1)
struct WAVHeader {
    char riff[4];
    uint32_t fileSize;
    char wave[4];
    char fmt[4];
    uint32_t fmtSize;
    uint16_t audioFormat;
    uint16_t channels;
    uint32_t sampleRate;
    uint32_t byteRate;
    uint16_t blockAlign;
    uint16_t bitsPerSample;
    char data[4];
    uint32_t dataSize;
};
#pragma pack(pop)

struct AudioStats {
    int16_t peakLeft = 0;
    int16_t peakRight = 0;
    double rmsLeft = 0.0;
    double rmsRight = 0.0;
    uint64_t totalSamples = 0;
    int16_t minLeft = 32767;
    int16_t maxLeft = -32768;
    int16_t minRight = 32767;
    int16_t maxRight = -32768;

    // 动态范围分析
    std::vector<int> leftHistogram;
    std::vector<int> rightHistogram;

    AudioStats() {
        leftHistogram.resize(32768, 0);   // 0-32767
        rightHistogram.resize(32768, 0);
    }
};

void analyzeWAV(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "无法打开文件: " << filename << std::endl;
        return;
    }

    // 读取WAV头
    WAVHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(header));

    if (std::memcmp(header.riff, "RIFF", 4) != 0 ||
        std::memcmp(header.wave, "WAVE", 4) != 0) {
        std::cerr << "不是有效的WAV文件" << std::endl;
        return;
    }

    std::cout << "\n=== WAV文件信息 ===" << std::endl;
    std::cout << "文件名: " << filename << std::endl;
    std::cout << "采样率: " << header.sampleRate << " Hz" << std::endl;
    std::cout << "声道数: " << header.channels << std::endl;
    std::cout << "位深度: " << header.bitsPerSample << " bit" << std::endl;
    std::cout << "数据大小: " << header.dataSize << " 字节" << std::endl;

    uint32_t numFrames = header.dataSize / (header.channels * header.bitsPerSample / 8);
    double duration = static_cast<double>(numFrames) / header.sampleRate;
    std::cout << "时长: " << std::fixed << std::setprecision(2) << duration << " 秒" << std::endl;

    // 分析音频数据
    AudioStats stats;
    stats.totalSamples = numFrames;

    std::vector<int16_t> buffer(4096 * 2);
    uint64_t sumSqLeft = 0;
    uint64_t sumSqRight = 0;

    while (file.good() && !file.eof()) {
        file.read(reinterpret_cast<char*>(buffer.data()), buffer.size() * sizeof(int16_t));
        std::streamsize bytesRead = file.gcount();
        int samplesRead = bytesRead / sizeof(int16_t);

        for (int i = 0; i < samplesRead; i += 2) {
            int16_t left = buffer[i];
            int16_t right = (i + 1 < samplesRead) ? buffer[i + 1] : 0;

            // 更新峰值
            int16_t absLeft = std::abs(left);
            int16_t absRight = std::abs(right);
            if (absLeft > std::abs(stats.peakLeft)) stats.peakLeft = left;
            if (absRight > std::abs(stats.peakRight)) stats.peakRight = right;

            // 更新最小最大值
            stats.minLeft = std::min(stats.minLeft, left);
            stats.maxLeft = std::max(stats.maxLeft, left);
            stats.minRight = std::min(stats.minRight, right);
            stats.maxRight = std::max(stats.maxRight, right);

            // 累计RMS
            sumSqLeft += static_cast<uint64_t>(left) * left;
            sumSqRight += static_cast<uint64_t>(right) * right;

            // 更新直方图
            stats.leftHistogram[absLeft]++;
            stats.rightHistogram[absRight]++;
        }
    }

    // 计算RMS
    stats.rmsLeft = std::sqrt(static_cast<double>(sumSqLeft) / stats.totalSamples);
    stats.rmsRight = std::sqrt(static_cast<double>(sumSqRight) / stats.totalSamples);

    // 显示结果
    std::cout << "\n=== 幅度分析 ===" << std::endl;
    std::cout << "左声道峰值: " << stats.peakLeft << " ("
              << std::fixed << std::setprecision(2)
              << (100.0 * std::abs(stats.peakLeft) / 32768.0) << "%)" << std::endl;
    std::cout << "右声道峰值: " << stats.peakRight << " ("
              << (100.0 * std::abs(stats.peakRight) / 32768.0) << "%)" << std::endl;

    std::cout << "左声道范围: [" << stats.minLeft << ", " << stats.maxLeft << "]" << std::endl;
    std::cout << "右声道范围: [" << stats.minRight << ", " << stats.maxRight << "]" << std::endl;

    std::cout << "\n=== 音量分析 (RMS) ===" << std::endl;
    std::cout << "左声道RMS: " << std::fixed << std::setprecision(2) << stats.rmsLeft
              << " (" << (100.0 * stats.rmsLeft / 32768.0) << "%)" << std::endl;
    std::cout << "右声道RMS: " << stats.rmsRight
              << " (" << (100.0 * stats.rmsRight / 32768.0) << "%)" << std::endl;

    // 计算动态范围
    double peakDb = 20.0 * std::log10(std::max(std::abs(stats.peakLeft), std::abs(stats.peakRight)) / 32768.0);
    double rmsDb = 20.0 * std::log10(std::max(stats.rmsLeft, stats.rmsRight) / 32768.0);

    std::cout << "\n=== 动态范围 ===" << std::endl;
    std::cout << "峰值电平: " << std::fixed << std::setprecision(2) << peakDb << " dB" << std::endl;
    std::cout << "RMS电平: " << rmsDb << " dB" << std::endl;
    std::cout << "峰值-RMS比: " << (peakDb - rmsDb) << " dB" << std::endl;

    // 分析幅度分布
    std::cout << "\n=== 幅度分布 (左声道) ===" << std::endl;
    int ranges[] = {0, 1024, 2048, 4096, 8192, 16384, 32768};
    const char* labels[] = {"0-3%", "3-6%", "6-12%", "12-25%", "25-50%", "50-100%"};

    for (int i = 0; i < 6; i++) {
        int count = 0;
        for (int j = ranges[i]; j < ranges[i + 1]; j++) {
            count += stats.leftHistogram[j];
        }
        double percentage = 100.0 * count / stats.totalSamples;
        std::cout << labels[i] << ": " << std::fixed << std::setprecision(2)
                  << percentage << "% (" << count << " 样本)" << std::endl;
    }

    std::cout << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "用法: " << argv[0] << " <wav文件1> [wav文件2] ..." << std::endl;
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        analyzeWAV(argv[i]);
    }

    return 0;
}
