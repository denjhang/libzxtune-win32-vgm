/**
 * ZXTune Win32 包装器实现
 * 基于原始ZXTune库的简化接口
 */

#include "zxtune_wrapper.h"

// ZXTune核心头文件
#include <contract.h>
#include <pointers.h>
#include <types.h>
#include <boost/make_shared.hpp>

// ZXTune库头文件
#include <binary/container.h>
#include <binary/container_factories.h>
#include <core/core_parameters.h>
#include <core/data_location.h>
#include <core/module_attrs.h>
#include <core/module_detect.h>
#include <core/module_open.h>
#include <core/module_holder.h>
#include <core/module_player.h>
#include <core/module_types.h>
#include <core/plugins/players/ay/aym_base.h>
#include <core/plugins/players/ay/ts_base.h>
#include <parameters/container.h>
#include <sound/sound_parameters.h>
#include <sound/service.h>
#include <sound/render_params.h>
#include <sound/receiver.h>
#include <sound/chunk.h>
#include <sound/sample.h>
#include <devices/aym.h>
#include <devices/aym/chip.h>
#include <devices/turbosound.h>

// AYM dumper for VGM recording
#include <devices/aym/dumper.h>

#include <iostream>
#include <fstream>
#include <stdexcept>
#include <locale>
#include <codecvt>
#include <windows.h>

// 辅助函数：将wstring转换为string
static std::string WStringToString(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();

    // 使用Windows API进行转换
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.length(), NULL, 0, NULL, NULL);
    std::string strTo(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.length(), &strTo[0], size_needed, NULL, NULL);
    return strTo;
}

// 简单的音频接收器
class SimpleAudioReceiver : public Sound::Receiver {
public:
    SimpleAudioReceiver() : samples_() {}
    
    virtual void ApplyData(const Sound::Chunk::Ptr& data) override {
        const Sound::Sample* begin = data->begin();
        const Sound::Sample* end = data->end();
        samples_.insert(samples_.end(), begin, end);
    }
    
    virtual void Flush() override {
        // 不需要特殊处理
    }
    
    std::vector<Sound::Sample> samples_;
};

// 复合AYM设备：同时支持音频输出和VGM录制
// 将AYM寄存器数据同时转发到音频芯片和VGM dumper
class CompositeAYMDevice : public Devices::AYM::Device {
public:
    CompositeAYMDevice(Devices::AYM::Device::Ptr primary, Devices::AYM::Device::Ptr secondary = Devices::AYM::Device::Ptr())
        : primary_(primary)
        , secondary_(secondary)
    {}

    void setSecondary(Devices::AYM::Device::Ptr secondary) {
        secondary_ = secondary;
    }

    void clearSecondary() {
        secondary_.reset();
    }

    virtual void RenderData(const Devices::AYM::DataChunk& src) override {
        if (primary_) {
            primary_->RenderData(src);
        }
        if (secondary_) {
            secondary_->RenderData(src);
        }
    }

    virtual void RenderData(const std::vector<Devices::AYM::DataChunk>& src) override {
        if (primary_) {
            primary_->RenderData(src);
        }
        if (secondary_) {
            secondary_->RenderData(src);
        }
    }

    virtual void Reset() override {
        if (primary_) {
            primary_->Reset();
        }
        if (secondary_) {
            secondary_->Reset();
        }
    }

private:
    Devices::AYM::Device::Ptr primary_;    // 音频芯片（用于音频合成）
    Devices::AYM::Device::Ptr secondary_;  // VGM dumper（可选，用于录制）
};

// TurboSound VGM Dumper：支持双AY芯片的VGM录制
// 实现Devices::TurboSound::Device接口
class TurboSoundVGMDumper : public Devices::TurboSound::Device {
public:
    TurboSoundVGMDumper(uint32_t clockFreq, uint32_t sampleRate,
                        const String& title, const String& author, uint_t loopFrame,
                        const String& format, const String& date)
        : clockFreq_(clockFreq)
        , sampleRate_(sampleRate)
        , totalSamples_(0)
        , loopSamples_(0)
        , samplesPerFrame_(sampleRate / 50)  // 50Hz frame rate (PAL)
        , title_(title)
        , author_(author)
        , loopFrame_(loopFrame)
        , format_(format)
        , date_(date)
        , currentFrame_(0)
        , loopOffsetPosition_(0)
    {
        InitializeVGMHeader();
    }

    virtual void RenderData(const Devices::TurboSound::DataChunk& src) override {
        // 检查循环点
        if (loopFrame_ > 0 && currentFrame_ <= loopFrame_ && (currentFrame_ + 1) > loopFrame_) {
            loopOffsetPosition_ = data_.size() + 0x100;
            loopSamples_ = totalSamples_;
        }

        // 写入两个芯片的寄存器数据（只写已设置的寄存器）
        // chip 0: register 0-13 (0x00-0x0D)
        // chip 1: register 128-141 (0x80-0x8D) - bit 7 = 1 表示第二个芯片
        for (size_t chipIndex = 0; chipIndex < 2; ++chipIndex) {
            const Devices::AYM::Registers& regs = src.Data[chipIndex];

            // 使用IndicesIterator只迭代已设置的寄存器
            for (Devices::AYM::Registers::IndicesIterator it(regs); it; ++it) {
                Devices::AYM::Registers::Index reg = *it;
                uint8_t regNum = static_cast<uint8_t>(reg);
                if (chipIndex == 1) {
                    regNum |= 0x80;  // 设置bit 7表示第二个芯片
                }
                uint8_t value = regs[reg];

                // VGM command: 0xA0 rr dd
                data_.push_back(0xA0);
                data_.push_back(regNum);
                data_.push_back(value);
            }
        }

        // 添加延迟（frame delay）
        uint32_t delaySamples = samplesPerFrame_;
        totalSamples_ += delaySamples;
        WriteOptimizedDelay(data_, delaySamples);

        currentFrame_++;
    }

    virtual void Reset() override {
        data_.clear();
        totalSamples_ = 0;
        loopSamples_ = 0;
        currentFrame_ = 0;
        loopOffsetPosition_ = 0;
        InitializeVGMHeader();
    }

    void GetDump(Dump& result) {
        // 创建完整的VGM文件
        Dump vgmData;

        // 1. VGM Header (0x100 bytes)
        vgmData.resize(0x100, 0);
        std::copy(header_.begin(), header_.end(), vgmData.begin());

        // 2. VGM Commands
        vgmData.insert(vgmData.end(), data_.begin(), data_.end());

        // 3. End of sound data marker
        vgmData.push_back(0x66);

        // 4. 更新header中的数据
        UpdateHeader(vgmData);

        // 5. 添加GD3标签
        AppendGD3Tag(vgmData);

        result = vgmData;
    }

private:
    void InitializeVGMHeader() {
        header_.resize(0x100, 0);

        // 0x00: "Vgm " identifier
        header_[0x00] = 'V';
        header_[0x01] = 'g';
        header_[0x02] = 'm';
        header_[0x03] = ' ';

        // 0x08: Version (v1.61 = 0x00000161 - 支持dual chip)
        header_[0x08] = 0x61;
        header_[0x09] = 0x01;
        header_[0x0A] = 0x00;
        header_[0x0B] = 0x00;

        // 0x24: Recording rate (sample rate)
        WriteLE32(header_, 0x24, sampleRate_);

        // 0x74: AY8910 clock frequency with dual-chip bit (bit 30)
        // Set bit 30 (0x40000000) to enable dual chip
        uint32_t clockWithDualBit = clockFreq_ | 0x40000000;
        WriteLE32(header_, 0x74, clockWithDualBit);

        // 0x78: AY8910 chip type (0x00 = AY-3-8910)
        header_[0x78] = 0x00;

        // 0x79: AY8910 flags
        header_[0x79] = 0x00;

        // 0x34: VGM data offset (relative to 0x34)
        // Data starts at 0x100, so offset = 0x100 - 0x34 = 0xCC
        WriteLE32(header_, 0x34, 0xCC);
    }

    void UpdateHeader(Dump& vgm) {
        // 0x04: EOF offset (relative to 0x04)
        uint32_t eofOffset = vgm.size() - 0x04;
        WriteLE32(vgm, 0x04, eofOffset);

        // 0x18: Total samples
        WriteLE32(vgm, 0x18, totalSamples_);

        // 0x1C: Loop offset (relative to 0x1C) - only if loop exists
        if (loopOffsetPosition_ > 0 && loopFrame_ > 0) {
            uint32_t loopOffset = loopOffsetPosition_ - 0x1C;
            WriteLE32(vgm, 0x1C, loopOffset);

            // 0x20: Loop samples
            WriteLE32(vgm, 0x20, loopSamples_);
        }
    }

    void AppendGD3Tag(Dump& vgm) {
        if (title_.empty() && author_.empty()) {
            return;
        }

        // 记录GD3标签的偏移位置
        uint32_t gd3Offset = vgm.size();

        // GD3 header
        vgm.push_back('G');
        vgm.push_back('d');
        vgm.push_back('3');
        vgm.push_back(' ');

        // Version 1.00 (push bytes directly instead of WriteLE32)
        vgm.push_back(0x00);
        vgm.push_back(0x01);
        vgm.push_back(0x00);
        vgm.push_back(0x00);

        // Reserve space for length (will update later)
        size_t lengthPos = vgm.size();
        vgm.resize(vgm.size() + 4, 0);

        size_t gd3DataStart = vgm.size();

        // Determine system name based on format
        String systemName;
        if (!format_.empty()) {
            String formatLower = format_;
            std::transform(formatLower.begin(), formatLower.end(), formatLower.begin(), ::tolower);
            if (formatLower.find(FromStdString("sam")) != String::npos) {
                systemName = FromStdString("SAM Coupe");
            } else {
                systemName = FromStdString("ZX Spectrum");
            }
        } else {
            systemName = FromStdString("ZX Spectrum");
        }

        // Write 11 GD3 fields (UTF-16LE strings)
        WriteUTF16LE(vgm, title_);                                                    // Track name (EN)
        WriteUTF16LE(vgm, String());                                                  // Track name (JP)
        WriteUTF16LE(vgm, FromStdString("ZXTune"));                                   // Game name (EN)
        WriteUTF16LE(vgm, String());                                                  // Game name (JP)
        WriteUTF16LE(vgm, systemName);                                                // System (EN)
        WriteUTF16LE(vgm, String());                                                  // System (JP)
        WriteUTF16LE(vgm, author_);                                                   // Author (EN)
        WriteUTF16LE(vgm, String());                                                  // Author (JP)
        WriteUTF16LE(vgm, date_);                                                     // Release date
        WriteUTF16LE(vgm, FromStdString("Denjhang"));                                 // Converter
        WriteUTF16LE(vgm, FromStdString("libzxtune vgm mod by Claude & Denjhang 20260118"));  // Notes

        // Update GD3 length
        uint32_t gd3Length = vgm.size() - gd3DataStart;
        WriteLE32(vgm, lengthPos, gd3Length);

        // Update VGM header's GD3 offset (relative to 0x14)
        uint32_t gd3OffsetRel = gd3Offset - 0x14;
        WriteLE32(vgm, 0x14, gd3OffsetRel);
    }

    static void WriteUTF16LE(Dump& data, const String& str) {
        for (String::const_iterator it = str.begin(); it != str.end(); ++it) {
            data.push_back(static_cast<uint8_t>(*it));
            data.push_back(0x00);
        }
        // Null terminator
        data.push_back(0x00);
        data.push_back(0x00);
    }

    static void WriteLE32(Dump& data, size_t offset, uint32_t value) {
        data[offset + 0] = (value >> 0) & 0xFF;
        data[offset + 1] = (value >> 8) & 0xFF;
        data[offset + 2] = (value >> 16) & 0xFF;
        data[offset + 3] = (value >> 24) & 0xFF;
    }

    void WriteOptimizedDelay(Dump& data, uint32_t samples) {
        const uint32_t DELAY_60HZ = 735;
        const uint32_t DELAY_50HZ = 882;

        while (samples > 0) {
            if (samples == DELAY_60HZ) {
                data.push_back(0x62);
                samples = 0;
            } else if (samples == DELAY_50HZ) {
                data.push_back(0x63);
                samples = 0;
            } else if (samples <= 16) {
                data.push_back(0x70 + (samples - 1));
                samples = 0;
            } else {
                uint16_t delayAmount = (samples > 0xFFFF) ? 0xFFFF : static_cast<uint16_t>(samples);
                data.push_back(0x61);
                data.push_back((delayAmount >> 0) & 0xFF);
                data.push_back((delayAmount >> 8) & 0xFF);
                samples -= delayAmount;
            }
        }
    }

    Dump header_;
    Dump data_;
    uint32_t clockFreq_;
    uint32_t sampleRate_;
    uint32_t totalSamples_;
    uint32_t loopSamples_;
    uint32_t samplesPerFrame_;
    String title_;
    String author_;
    uint_t loopFrame_;
    String format_;
    String date_;
    uint_t currentFrame_;
    uint32_t loopOffsetPosition_;
};

class ZXTuneWin32Wrapper::Impl {
public:
    Impl() : sampleRate_(44100), isLoaded_(false), currentFrame_(0), totalFrames_(0), frameDurationMs_(0), isRecordingVGM_(false), silentMode_(false) {}

    ~Impl() {
        reset();
    }

    bool loadFile(const std::string& filename) {
        try {
            // 读取文件
            std::ifstream file(filename, std::ios::binary | std::ios::ate);
            if (!file.is_open()) {
                return false;
            }

            std::streamsize size = file.tellg();
            file.seekg(0, std::ios::beg);

            std::vector<uint8_t> buffer(size);
            if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
                return false;
            }

            // 在reset()之前保存文件时间戳
            std::string tempDate;
            getFileCreationDate(filename, tempDate);

            bool result = loadFromMemory(buffer.data(), buffer.size(), filename);

            // 恢复文件信息（因为loadFromMemory会调用reset()清空它们）
            if (result) {
                loadedFilename_ = filename;
                fileCreationDate_ = tempDate;
            }

            return result;
        } catch (const std::exception&) {
            return false;
        }
    }
    
    bool loadFromMemory(const void* data, size_t size, const std::string& filename) {
        try {
            reset();
            
            // 创建二进制容器
            container_ = Binary::CreateContainer(data, size);
            if (!container_) {
                return false;
            }
            
            // 检测模块
            struct ModuleDetector : public Module::DetectCallback {
                ModuleDetector(Module::Holder::Ptr& holder) : holder_(holder) {}
                
                virtual void ProcessModule(ZXTune::DataLocation::Ptr location, 
                                         ZXTune::Plugin::Ptr plugin, 
                                         Module::Holder::Ptr holder) const override {
                    if (!holder_) {
                        holder_ = holder;
                    }
                }
                
                virtual Log::ProgressCallback* GetProgress() const override { 
                    return nullptr; 
                }
                
                virtual Parameters::Accessor::Ptr GetPluginsParameters() const override { 
                    return Parameters::Container::Create(); 
                }
                
                Module::Holder::Ptr& holder_;
            };
            
            ModuleDetector detector(moduleHolder_);
            Module::Detect(ZXTune::CreateLocation(container_), detector);
            
            if (!moduleHolder_) {
                return false;
            }
            
            // 获取模块信息
            moduleInfo_ = moduleHolder_->GetModuleInformation();
            moduleProps_ = moduleHolder_->GetModuleProperties();
            
            if (!moduleInfo_) {
                return false;
            }
            
            // 创建参数容器
            params_ = Parameters::Container::Create();
            moduleHolder_->GetModuleProperties()->Process(*params_);
            params_->SetValue(Parameters::ZXTune::Sound::FREQUENCY, sampleRate_);

            // 尝试将模块转换为AYM模块（大多数ZX Spectrum格式都是AYM）
            aymHolder_ = boost::dynamic_pointer_cast<const Module::AYM::Holder>(moduleHolder_);

            if (aymHolder_) {
                // AYM模块：使用设备方式创建renderer（支持VGM录制）
                std::cout << "检测到AYM模块，启用VGM录制支持" << std::endl;

                // 创建音频接收器
                simpleReceiver_ = boost::make_shared<SimpleAudioReceiver>();
                receiver_ = simpleReceiver_;

                // 创建AYM芯片（用于音频合成）
                aymChip_ = Module::AYM::CreateChip(params_, receiver_);

                // 创建复合设备（稍后可以注入VGM dumper）
                compositeDevice_ = boost::make_shared<CompositeAYMDevice>(aymChip_);

                // 使用AYM-specific的renderer创建方法
                renderer_ = aymHolder_->CreateRenderer(params_, compositeDevice_);
            } else {
                // Try to convert to TurboSound module (dual AY chip)
                tsHolder_ = boost::dynamic_pointer_cast<const Module::TurboSound::Holder>(moduleHolder_);

                if (tsHolder_) {
                    std::cout << "检测到TurboSound模块（双AY芯片），VGM录制将支持双芯片格式" << std::endl;
                }

                // Use standard renderer for both single-chip and TurboSound playback
                std::cout << "使用标准音频渲染模式" << std::endl;
                simpleReceiver_ = boost::make_shared<SimpleAudioReceiver>();
                receiver_ = simpleReceiver_;
                renderer_ = moduleHolder_->CreateRenderer(params_, receiver_);
            }
            
            if (!renderer_) {
                return false;
            }
            
            // 获取时间信息
            totalFrames_ = moduleInfo_->FramesCount();
            const Sound::RenderParameters::Ptr soundParams = Sound::RenderParameters::Create(params_);
            frameDurationMs_ = soundParams->FrameDuration().Get() / 1000; // 转换为毫秒

            // 提取元数据
            extractMetadata();
            
            isLoaded_ = true;
            currentFrame_ = 0;
            
            return true;
        } catch (const std::exception&) {
            reset();
            return false;
        }
    }
    
    void setSampleRate(int sampleRate) {
        sampleRate_ = sampleRate;
        if (params_) {
            params_->SetValue(Parameters::ZXTune::Sound::FREQUENCY, sampleRate_);
        }
    }
    
    void setLoopMode(bool loop) {
        if (params_) {
            params_->SetValue(Parameters::ZXTune::Sound::LOOPED, loop ? 1 : 0);
        }
    }
    
    int getSampleRate() const {
        return sampleRate_;
    }
    
    std::string getTitle() const {
        return title_;
    }
    
    std::string getAuthor() const {
        return author_;
    }
    
    std::string getComment() const {
        return comment_;
    }
    
    std::string getFormat() const {
        return format_;
    }
    
    int getDurationMs() const {
        return totalFrames_ * frameDurationMs_;
    }
    
    int getCurrentPositionMs() const {
        return currentFrame_ * frameDurationMs_;
    }
    
    int renderSamples(int16_t* buffer, int maxSamples) {
        if (!isLoaded_ || !renderer_) {
            return 0;
        }

        try {
            // 在静默模式下，直接渲染帧而不生成音频样本
            if (silentMode_ && isRecordingVGM_) {
                // 计算需要渲染的帧数
                int samplesPerFrame = (sampleRate_ * frameDurationMs_ / 1000) * 2;  // 立体声
                int framesToRender = (maxSamples + samplesPerFrame - 1) / samplesPerFrame;

                int actualSamples = 0;
                for (int i = 0; i < framesToRender; ++i) {
                    if (!renderer_->RenderFrame()) {
                        // 播放结束
                        break;
                    }
                    currentFrame_++;
                    actualSamples += samplesPerFrame;
                }

                // 在静默模式下，填充静音数据到缓冲区
                int samplesToFill = std::min(actualSamples, maxSamples);
                std::memset(buffer, 0, samplesToFill * sizeof(int16_t));
                return samplesToFill;
            }

            // 正常模式：渲染音频样本
            if (!simpleReceiver_) {
                return 0;
            }

            int totalRendered = 0;

            // 循环渲染帧，直到累积够请求的样本数
            while (totalRendered < maxSamples) {
                // 清空接收器缓冲区
                simpleReceiver_->samples_.clear();

                // 渲染一帧
                if (!renderer_->RenderFrame()) {
                    // 播放结束，返回已渲染的样本数
                    return totalRendered;
                }

                currentFrame_++;

                // 复制样本到输出缓冲区
                for (size_t i = 0; i < simpleReceiver_->samples_.size() && totalRendered < maxSamples; ++i) {
                    const Sound::Sample& sample = simpleReceiver_->samples_[i];
                    buffer[totalRendered++] = static_cast<int16_t>(sample.Left());
                    if (totalRendered < maxSamples) {
                        buffer[totalRendered++] = static_cast<int16_t>(sample.Right());
                    }
                }
            }

            return totalRendered;
        } catch (const std::exception&) {
            return 0;
        }
    }
    
    void seekToPosition(int positionMs) {
        if (!isLoaded_ || !renderer_) {
            return;
        }
        
        try {
            int targetFrame = positionMs / frameDurationMs_;
            renderer_->SetPosition(targetFrame);
            currentFrame_ = targetFrame;
        } catch (const std::exception&) {
            // 忽略错误
        }
    }
    
    void reset() {
        // 停止VGM录制
        if (isRecordingVGM_) {
            stopVGMRecording();
        }

        if (renderer_) {
            renderer_->Reset();
            currentFrame_ = 0;
        }

        renderer_.reset();
        receiver_.reset();
        simpleReceiver_.reset();
        aymHolder_.reset();
        aymChip_.reset();
        compositeDevice_.reset();
        tsHolder_.reset();
        tsVgmDumper_.reset();
        moduleHolder_.reset();
        moduleInfo_.reset();
        moduleProps_.reset();
        params_.reset();
        container_.reset();
        vgmDumper_.reset();

        isLoaded_ = false;
        title_.clear();
        author_.clear();
        comment_.clear();
        format_.clear();
        loadedFilename_.clear();
        fileCreationDate_.clear();
        vgmFilename_.clear();
        isRecordingVGM_ = false;
    }
    
    bool isLoaded() const {
        return isLoaded_;
    }

    // VGM录制功能实现
    bool startVGMRecording(const std::string& filename, bool silentMode = false) {
        if (!isLoaded_ || isRecordingVGM_) {
            return false;
        }

        // 检查是否支持VGM录制（需要AYM或TurboSound模块）
        if (!aymHolder_ && !tsHolder_) {
            std::cerr << "VGM录制仅支持AYM/TurboSound模块（大多数ZX Spectrum格式）" << std::endl;
            return false;
        }

        try {
            // 获取循环帧信息
            uint_t loopFrame = 0;
            if (moduleInfo_) {
                loopFrame = moduleInfo_->LoopFrame();
            }

            // 准备GD3标签的字符串
            String vgmTitle = FromStdString(title_.empty() ? "Untitled" : title_);
            String vgmAuthor = FromStdString(author_.empty() ? "Unknown" : author_);
            String vgmFormat = FromStdString(format_);

            // 提取日期信息
            String vgmDate;
            if (moduleProps_) {
                String dateValue;
                if (moduleProps_->FindValue(Module::ATTR_DATE, dateValue)) {
                    vgmDate = dateValue;
                }
            }

            // 如果模块没有内置日期，使用文件修改日期
            if (vgmDate.empty() && !fileCreationDate_.empty()) {
                vgmDate = FromStdString(fileCreationDate_);
            }

            // 设置静默模式标志
            silentMode_ = silentMode;

            if (tsHolder_) {
                // TurboSound模块：创建双芯片VGM dumper
                std::cout << "检测到TurboSound模块，启用双芯片VGM录制支持" << std::endl;

                // 创建TurboSound VGM dumper（包含GD3标签和循环点）
                // AY-3-8910时钟：1773400 Hz（ZX Spectrum标准）
                tsVgmDumper_ = boost::make_shared<TurboSoundVGMDumper>(
                    1773400, sampleRate_, vgmTitle, vgmAuthor, loopFrame, vgmFormat, vgmDate);

                if (!tsVgmDumper_) {
                    return false;
                }

                // 初始化dumper
                tsVgmDumper_->Reset();

                if (silentMode_) {
                    // 静默模式：只使用VGM dumper，不输出音频
                    std::cout << "VGM录制已开始（静默模式 - 快速录制）: " << filename << std::endl;

                    // 重新创建renderer，使用TurboSound holder的device-based CreateRenderer
                    renderer_ = tsHolder_->CreateRenderer(params_, tsVgmDumper_);

                    // 清空音频接收器的缓冲区，避免内存浪费
                    if (simpleReceiver_) {
                        simpleReceiver_->samples_.clear();
                    }
                } else {
                    // 正常模式：需要创建CompositeTurboSoundDevice（TODO）
                    std::cerr << "TurboSound模块暂不支持同时播放和录制（仅支持静默模式）" << std::endl;
                    tsVgmDumper_.reset();
                    return false;
                }
            } else if (aymHolder_) {
                // AYM模块：创建单芯片VGM dumper
                // 创建VGM dumper（包含GD3标签和循环点）
                // AY-3-8910时钟：1773400 Hz（ZX Spectrum标准）
                vgmDumper_ = Devices::AYM::CreateVGMDumper(1773400, sampleRate_,
                                                           vgmTitle, vgmAuthor, loopFrame,
                                                           vgmFormat, vgmDate);
                if (!vgmDumper_) {
                    return false;
                }

                // 初始化dumper
                vgmDumper_->Reset();

                if (silentMode_) {
                    // 静默模式：只使用VGM dumper，不输出音频
                    std::cout << "VGM录制已开始（静默模式 - 快速录制）: " << filename << std::endl;

                    // 重新创建renderer，直接使用VGM dumper作为设备
                    renderer_ = aymHolder_->CreateRenderer(params_, vgmDumper_);

                    // 清空音频接收器的缓冲区，避免内存浪费
                    if (simpleReceiver_) {
                        simpleReceiver_->samples_.clear();
                    }
                } else {
                    // 正常模式：同时输出音频和录制VGM
                    if (!compositeDevice_) {
                        std::cerr << "复合设备未初始化" << std::endl;
                        return false;
                    }

                    std::cout << "VGM录制已开始（同时输出音频）: " << filename << std::endl;
                    compositeDevice_->setSecondary(vgmDumper_);
                }
            }

            vgmFilename_ = filename;
            isRecordingVGM_ = true;

            return true;
        } catch (const std::exception& e) {
            std::cerr << "启动VGM录制失败: " << e.what() << std::endl;
            vgmDumper_.reset();
            tsVgmDumper_.reset();
            isRecordingVGM_ = false;
            silentMode_ = false;
            return false;
        }
    }

    void stopVGMRecording() {
        if (!isRecordingVGM_) {
            return;
        }

        if (!(vgmDumper_ || tsVgmDumper_)) {
            return;
        }

        if (silentMode_) {
            // 静默模式：恢复正常的音频渲染
            if (tsHolder_) {
                // TurboSound: 重新创建标准renderer
                renderer_ = moduleHolder_->CreateRenderer(params_, receiver_);
            } else if (aymHolder_ && compositeDevice_) {
                renderer_ = aymHolder_->CreateRenderer(params_, compositeDevice_);
            }
        } else {
            // 正常模式：从复合设备中移除dumper
            if (compositeDevice_) {
                compositeDevice_->clearSecondary();
            }
        }

        // 保存VGM dump
        saveVGMDump(vgmFilename_);

        vgmDumper_.reset();
        tsVgmDumper_.reset();
        isRecordingVGM_ = false;
        silentMode_ = false;
        vgmFilename_.clear();

        std::cout << "VGM录制已停止" << std::endl;
    }

    bool isRecordingVGM() const {
        return isRecordingVGM_;
    }

    bool saveVGMDump(const std::string& filename) {
        if (!vgmDumper_ && !tsVgmDumper_) {
            return false;
        }

        try {
            // 获取VGM数据
            Dump vgmData;
            if (tsVgmDumper_) {
                // TurboSound (dual-chip) VGM
                tsVgmDumper_->GetDump(vgmData);
            } else if (vgmDumper_) {
                // Single-chip AYM VGM
                vgmDumper_->GetDump(vgmData);
            }

            // 写入文件
            std::ofstream file(filename, std::ios::binary);
            if (!file.is_open()) {
                std::cerr << "无法创建VGM文件: " << filename << std::endl;
                return false;
            }

            file.write(reinterpret_cast<const char*>(vgmData.data()), vgmData.size());
            file.close();

            std::cout << "VGM文件已保存: " << filename << " (" << vgmData.size() << " 字节)" << std::endl;
            return true;
        } catch (const std::exception& e) {
            std::cerr << "保存VGM文件失败: " << e.what() << std::endl;
            return false;
        }
    }

private:
    // 获取文件修改日期（更准确反映文件的实际制作时间）
    static void getFileCreationDate(const std::string& filename, std::string& dateStr) {
        WIN32_FILE_ATTRIBUTE_DATA fileInfo;
        if (GetFileAttributesExA(filename.c_str(), GetFileExInfoStandard, &fileInfo)) {
            FILETIME ft = fileInfo.ftLastWriteTime;  // 使用修改时间而不是创建时间
            SYSTEMTIME st;
            FileTimeToSystemTime(&ft, &st);

            // 格式化为 YYYY-MM-DD
            char buffer[32];
            snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d",
                     st.wYear, st.wMonth, st.wDay);
            dateStr = buffer;
        } else {
            dateStr.clear();
        }
    }

    void extractMetadata() {
        if (!moduleProps_) {
            return;
        }

        String value;

        // 提取标题
        if (moduleProps_->FindValue(Module::ATTR_TITLE, value)) {
            title_ = ToStdString(value);
        }

        // 提取作者
        if (moduleProps_->FindValue(Module::ATTR_AUTHOR, value)) {
            author_ = ToStdString(value);
        }

        // 提取注释
        if (moduleProps_->FindValue(Module::ATTR_COMMENT, value)) {
            comment_ = ToStdString(value);
        }

        // 提取格式
        if (moduleProps_->FindValue(Module::ATTR_TYPE, value)) {
            format_ = ToStdString(value);
        }
    }

private:
    int sampleRate_;
    bool isLoaded_;
    int currentFrame_;
    int totalFrames_;
    int frameDurationMs_;
    
    std::string title_;
    std::string author_;
    std::string comment_;
    std::string format_;
    std::string loadedFilename_;       // 加载的文件路径
    std::string fileCreationDate_;     // 文件创建日期（YYYY-MM-DD格式）

    Binary::Container::Ptr container_;
    Module::Holder::Ptr moduleHolder_;
    Module::Information::Ptr moduleInfo_;
    Parameters::Accessor::Ptr moduleProps_;
    Parameters::Container::Ptr params_;
    Module::Renderer::Ptr renderer_;
    Sound::Receiver::Ptr receiver_;
    boost::shared_ptr<SimpleAudioReceiver> simpleReceiver_;  // 保留对具体接收器的引用

    // AYM模块特定支持（用于VGM录制）
    Module::AYM::Holder::Ptr aymHolder_;  // AYM模块holder (const)
    Devices::AYM::Chip::Ptr aymChip_;     // AYM芯片（用于音频合成）
    boost::shared_ptr<CompositeAYMDevice> compositeDevice_;  // 复合设备（支持VGM录制）

    // TurboSound模块特定支持（用于双芯片VGM录制）
    Module::TurboSound::Holder::Ptr tsHolder_;           // TurboSound模块holder
    boost::shared_ptr<TurboSoundVGMDumper> tsVgmDumper_;  // TurboSound VGM dumper

    // VGM录制相关
    Devices::AYM::Dumper::Ptr vgmDumper_;
    std::string vgmFilename_;
    bool isRecordingVGM_;
    bool silentMode_;  // 静默模式（快速录制，不输出音频）
};

// ZXTuneWin32Wrapper 实现
ZXTuneWin32Wrapper::ZXTuneWin32Wrapper() : pImpl(new Impl()) {}

ZXTuneWin32Wrapper::~ZXTuneWin32Wrapper() = default;

bool ZXTuneWin32Wrapper::loadFile(const std::string& filename) {
    return pImpl->loadFile(filename);
}

bool ZXTuneWin32Wrapper::loadFromMemory(const void* data, size_t size, const std::string& filename) {
    return pImpl->loadFromMemory(data, size, filename);
}

void ZXTuneWin32Wrapper::setSampleRate(int sampleRate) {
    pImpl->setSampleRate(sampleRate);
}

void ZXTuneWin32Wrapper::setLoopMode(bool loop) {
    pImpl->setLoopMode(loop);
}

int ZXTuneWin32Wrapper::getSampleRate() const {
    return pImpl->getSampleRate();
}

std::string ZXTuneWin32Wrapper::getTitle() const {
    return pImpl->getTitle();
}

std::string ZXTuneWin32Wrapper::getAuthor() const {
    return pImpl->getAuthor();
}

std::string ZXTuneWin32Wrapper::getComment() const {
    return pImpl->getComment();
}

std::string ZXTuneWin32Wrapper::getFormat() const {
    return pImpl->getFormat();
}

int ZXTuneWin32Wrapper::getDurationMs() const {
    return pImpl->getDurationMs();
}

int ZXTuneWin32Wrapper::getCurrentPositionMs() const {
    return pImpl->getCurrentPositionMs();
}

int ZXTuneWin32Wrapper::renderSamples(int16_t* buffer, int maxSamples) {
    return pImpl->renderSamples(buffer, maxSamples);
}

void ZXTuneWin32Wrapper::seekToPosition(int positionMs) {
    pImpl->seekToPosition(positionMs);
}

void ZXTuneWin32Wrapper::reset() {
    pImpl->reset();
}

bool ZXTuneWin32Wrapper::isLoaded() const {
    return pImpl->isLoaded();
}

// VGM录制功能
bool ZXTuneWin32Wrapper::startVGMRecording(const std::string& filename, bool silentMode) {
    return pImpl->startVGMRecording(filename, silentMode);
}

void ZXTuneWin32Wrapper::stopVGMRecording() {
    pImpl->stopVGMRecording();
}

bool ZXTuneWin32Wrapper::isRecordingVGM() const {
    return pImpl->isRecordingVGM();
}

bool ZXTuneWin32Wrapper::saveVGMDump(const std::string& filename) {
    return pImpl->saveVGMDump(filename);
}