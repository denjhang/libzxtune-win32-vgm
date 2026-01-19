/**
 * ZXTune Win32 Console Player
 * 将音乐文件转换为WAV格式的控制台播放器
 *
 * 使用方法: zxtune_player.exe <input_file> <output_file.wav> [sample_rate]
 *
 * Copyright (C) 2024
 */

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstring>
#include <windows.h>

// 使用我们的ZXTune包装器
#include "zxtune_wrapper.h"

// WAV文件头结构
#pragma pack(push, 1)
struct WAVHeader {
    char riff[4];           // "RIFF"
    uint32_t fileSize;      // 文件大小 - 8
    char wave[4];           // "WAVE"
    char fmt[4];            // "fmt "
    uint32_t fmtSize;       // fmt块大小 (16)
    uint16_t audioFormat;   // 音频格式 (1 = PCM)
    uint16_t channels;      // 声道数
    uint32_t sampleRate;    // 采样率
    uint32_t byteRate;      // 字节率
    uint16_t blockAlign;    // 块对齐
    uint16_t bitsPerSample; // 位深度
    char data[4];           // "data"
    uint32_t dataSize;      // 数据大小
};
#pragma pack(pop)

class ZXTunePlayer {
private:
    ZXTuneWin32Wrapper wrapper;
    
public:
    ZXTunePlayer() = default;
    
    bool loadFile(const std::string& filename) {
        if (!wrapper.loadFile(filename)) {
            std::cerr << "错误: 无法加载文件 " << filename << std::endl;
            return false;
        }
        
        std::cout << "成功加载文件: " << filename << std::endl;
        std::cout << "标题: " << wrapper.getTitle() << std::endl;
        std::cout << "作者: " << wrapper.getAuthor() << std::endl;
        std::cout << "格式: " << wrapper.getFormat() << std::endl;
        std::cout << "采样率: " << wrapper.getSampleRate() << " Hz" << std::endl;
        std::cout << "时长: " << (wrapper.getDurationMs() / 1000) << " 秒" << std::endl;
        
        return true;
    }
    
    void setSampleRate(int rate) {
        wrapper.setSampleRate(rate);
    }
    
    bool convertToWAV(const std::string& outputFile) {
        if (!wrapper.isLoaded()) {
            std::cerr << "错误: 未加载音乐文件" << std::endl;
            return false;
        }
        
        std::ofstream wav(outputFile, std::ios::binary);
        if (!wav.is_open()) {
            std::cerr << "错误: 无法创建输出文件 " << outputFile << std::endl;
            return false;
        }
        
        // 准备WAV头
        WAVHeader header;
        memcpy(header.riff, "RIFF", 4);
        memcpy(header.wave, "WAVE", 4);
        memcpy(header.fmt, "fmt ", 4);
        header.fmtSize = 16;
        header.audioFormat = 1; // PCM
        header.channels = 2;    // 立体声
        header.sampleRate = wrapper.getSampleRate();
        header.bitsPerSample = 16;
        header.blockAlign = header.channels * header.bitsPerSample / 8;
        header.byteRate = header.sampleRate * header.blockAlign;
        memcpy(header.data, "data", 4);
        
        // 先写入头部（稍后更新大小）
        wav.write(reinterpret_cast<const char*>(&header), sizeof(header));
        
        // 渲染音频数据
        const size_t bufferSize = 4096; // 每次渲染的样本数
        std::vector<int16_t> buffer(bufferSize * 2); // 立体声
        uint32_t totalDataSize = 0;
        
        std::cout << "开始转换..." << std::endl;
        
        int maxDuration = wrapper.getDurationMs();
        int lastProgress = -1;
        
        while (true) {
            int samplesRendered = wrapper.renderSamples(buffer.data(), bufferSize * 2);
            
            if (samplesRendered <= 0) {
                break; // 渲染完成
            }
            
            // 写入音频数据
            size_t bytesToWrite = samplesRendered * sizeof(int16_t);
            wav.write(reinterpret_cast<const char*>(buffer.data()), bytesToWrite);
            totalDataSize += bytesToWrite;
            
            // 显示进度
            if (maxDuration > 0) {
                int currentPos = wrapper.getCurrentPositionMs();
                int progress = (currentPos * 100) / maxDuration;
                if (progress != lastProgress && progress % 10 == 0) {
                    std::cout << "进度: " << progress << "%" << std::endl;
                    lastProgress = progress;
                }
            }
        }
        
        // 更新WAV头中的文件大小
        header.dataSize = totalDataSize;
        header.fileSize = sizeof(header) + totalDataSize - 8;
        
        wav.seekp(0);
        wav.write(reinterpret_cast<const char*>(&header), sizeof(header));
        wav.close();
        
        std::cout << "转换完成!" << std::endl;
        std::cout << "输出文件: " << outputFile << std::endl;
        std::cout << "文件大小: " << (header.fileSize + 8) << " 字节" << std::endl;
        std::cout << "音频长度: " << (totalDataSize / header.byteRate) << " 秒" << std::endl;
        
        return true;
    }
};

void printUsage(const char* programName) {
    std::cout << "ZXTune Win32 控制台播放器" << std::endl;
    std::cout << "用法: " << programName << " <输入文件> <输出文件.wav> [采样率]" << std::endl;
    std::cout << std::endl;
    std::cout << "参数:" << std::endl;
    std::cout << "  输入文件    - 支持的音乐文件格式 (如 .mod, .s3m, .xm, .it 等)" << std::endl;
    std::cout << "  输出文件    - 输出的WAV文件路径" << std::endl;
    std::cout << "  采样率      - 可选，默认44100Hz" << std::endl;
    std::cout << std::endl;
    std::cout << "示例:" << std::endl;
    std::cout << "  " << programName << " music.mod output.wav" << std::endl;
    std::cout << "  " << programName << " music.s3m output.wav 48000" << std::endl;
}

int main(int argc, char* argv[]) {
    // 设置控制台输出为UTF-8
    SetConsoleOutputCP(CP_UTF8);
    
    if (argc < 3) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string inputFile = argv[1];
    std::string outputFile = argv[2];
    int sampleRate = 44100;
    
    if (argc >= 4) {
        sampleRate = std::atoi(argv[3]);
        if (sampleRate <= 0) {
            std::cerr << "错误: 无效的采样率" << std::endl;
            return 1;
        }
    }
    
    ZXTunePlayer player;
    player.setSampleRate(sampleRate);
    
    if (!player.loadFile(inputFile)) {
        return 1;
    }
    
    if (!player.convertToWAV(outputFile)) {
        return 1;
    }
    
    return 0;
}