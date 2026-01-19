/**
 * ZXTune Win32 Console Player
 * 基于现有emscripten代码的简化版本
 * 
 * 使用方法: zxtune_player.exe <input_file> <output_file.wav> [sample_rate]
 */

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstring>
#include <windows.h>

// 直接使用现有的ZXTune包装器
#include "../libzxtune/emscripten/Spectre.h"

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
    ZxTuneWrapper* zxtune;
    SongInfo songInfo;
    int sampleRate;
    std::vector<uint8_t> fileData;
    
public:
    ZXTunePlayer() : zxtune(nullptr), sampleRate(44100) {}
    
    ~ZXTunePlayer() {
        if (zxtune) {
            delete zxtune;
            zxtune = nullptr;
        }
    }
    
    bool loadFile(const std::string& filename) {
        // 读取文件到内存
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            std::cerr << "错误: 无法打开文件 " << filename << std::endl;
            return false;
        }
        
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        
        fileData.resize(static_cast<size_t>(size));
        if (!file.read(reinterpret_cast<char*>(fileData.data()), size)) {
            std::cerr << "错误: 读取文件失败" << std::endl;
            return false;
        }
        
        try {
            // 创建ZXTune包装器
            zxtune = new ZxTuneWrapper(filename, fileData.data(), fileData.size(), sampleRate);
            zxtune->parseModules();
            
            // 初始化第一个子歌曲
            zxtune->get_song_info(1, songInfo);
            zxtune->decodeInitialize(1, songInfo);
            
            std::cout << "成功加载文件: " << filename << std::endl;
            std::cout << "标题: " << songInfo.get_title() << std::endl;
            std::cout << "作者: " << songInfo.get_author() << std::endl;
            std::cout << "格式: " << songInfo.get_codec() << std::endl;
            std::cout << "采样率: " << zxtune->getSampleRate() << " Hz" << std::endl;
            
            return true;
        } catch (const std::exception& e) {
            std::cerr << "错误: 加载文件失败 - " << e.what() << std::endl;
            return false;
        }
    }
    
    void setSampleRate(int rate) {
        sampleRate = rate;
    }
    
    bool convertToWAV(const std::string& outputFile) {
        if (!zxtune) {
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
        header.sampleRate = static_cast<uint32_t>(zxtune->getSampleRate());
        header.bitsPerSample = 16;
        header.blockAlign = header.channels * header.bitsPerSample / 8;
        header.byteRate = header.sampleRate * header.blockAlign;
        memcpy(header.data, "data", 4);
        header.dataSize = 0; // 稍后更新
        header.fileSize = 0; // 稍后更新
        
        // 先写入头部（稍后更新大小）
        wav.write(reinterpret_cast<const char*>(&header), sizeof(header));
        
        // 渲染音频数据
        const size_t bufferSize = 4096; // 每次渲染的样本数
        std::vector<uint32_t> buffer(bufferSize); // ZXTune使用uint32_t
        uint32_t totalDataSize = 0;
        
        std::cout << "开始转换..." << std::endl;
        
        int maxPosition = zxtune->get_max_position();
        int lastProgress = -1;
        
        while (true) {
            int samplesRendered = zxtune->render_sound(buffer.data(), bufferSize);
            
            if (samplesRendered <= 0) {
                break; // 渲染完成
            }
            
            // 写入音频数据
            size_t bytesToWrite = static_cast<size_t>(samplesRendered) * sizeof(uint32_t);
            wav.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(bytesToWrite));
            totalDataSize += static_cast<uint32_t>(bytesToWrite);
            
            // 显示进度
            if (maxPosition > 0) {
                int currentPos = zxtune->get_current_position();
                int progress = (currentPos * 100) / maxPosition;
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