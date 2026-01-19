/**
 * ZXTune Win32 包装器头文件
 * 简化的ZXTune接口，适用于Win32控制台应用
 */

#pragma once

#include <string>
#include <vector>
#include <memory>
#include <cstdint>

// 前向声明
namespace Module {
    class Holder;
    class Renderer;
    class Information;
}

namespace Parameters {
    class Container;
    class Accessor;
}

namespace Binary {
    class Container;
}

namespace Sound {
    struct Sample;
    struct Chunk;
}

class ZXTuneWin32Wrapper {
public:
    ZXTuneWin32Wrapper();
    ~ZXTuneWin32Wrapper();
    
    // 加载音乐文件
    bool loadFile(const std::string& filename);
    bool loadFromMemory(const void* data, size_t size, const std::string& filename = "");
    
    // 设置参数
    void setSampleRate(int sampleRate);
    void setLoopMode(bool loop);
    
    // 获取信息
    int getSampleRate() const;
    std::string getTitle() const;
    std::string getAuthor() const;
    std::string getComment() const;
    std::string getFormat() const;
    int getDurationMs() const;
    int getCurrentPositionMs() const;
    
    // 音频渲染
    int renderSamples(int16_t* buffer, int maxSamples);
    void seekToPosition(int positionMs);
    void reset();

    // VGM录制功能
    bool startVGMRecording(const std::string& filename, bool silentMode = false);
    void stopVGMRecording();
    bool isRecordingVGM() const;
    bool saveVGMDump(const std::string& filename);

    // 检查是否已加载
    bool isLoaded() const;

private:
    class Impl;
    std::unique_ptr<Impl> pImpl;
};

// 音频信息结构
struct AudioInfo {
    std::string title;
    std::string author;
    std::string comment;
    std::string format;
    int sampleRate;
    int channels;
    int durationMs;
};