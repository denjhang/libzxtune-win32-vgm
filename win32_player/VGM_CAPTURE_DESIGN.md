# VGM抓取器设计文档

## 概述

VGM (Video Game Music) 格式是一种精确记录芯片音乐的格式，通过记录芯片寄存器写入序列来重现原始音乐。本文档描述了为ZXTune Win32播放器添加实时VGM录制功能的设计方案。

## 目标

在播放芯片音乐的同时，实时抓取AY-3-8910芯片的寄存器操作序列，并输出为标准VGM文件。

## 已实现的组件

### 1. VGMWriter - VGM文件写入器

**文件**: [vgm_writer.h](vgm_writer.h), [vgm_writer.cpp](vgm_writer.cpp)

**功能**:
- ✅ 创建标准VGM v1.51文件
- ✅ 写入VGM文件头（包含AY-3-8910时钟设置）
- ✅ 记录AY寄存器写入操作（命令0xA0）
- ✅ 记录时间延迟（优化使用0x62/0x63/0x7n命令）
- ✅ 寄存器优化（跳过未改变的寄存器）
- ✅ 正确的文件头更新（EOF偏移、总样本数）

**VGM格式特性**:
```
文件头（0x100字节，v1.51+）:
  0x00: "Vgm " 标识
  0x04: EOF偏移（相对于0x04）
  0x08: 版本号（0x151）
  0x18: 总样本数
  0x24: 录制速率（44100 Hz）
  0x74: AY8910时钟频率（1773400 Hz，ZX Spectrum）
  0x78: AY8910芯片类型（0x00 = AY-3-8910）

VGM命令:
  0xA0 aa dd  - AY8910寄存器写入（aa=地址0-13，dd=数据）
  0x61 nn nn  - 延迟nn个样本（小端）
  0x62        - 延迟735样本（60Hz）
  0x63        - 延迟882样本（50Hz）
  0x70-0x7F   - 延迟1-16样本
  0x66        - 数据结束
```

**使用示例**:
```cpp
// 创建VGM写入器
VGMWriter vgm("output.vgm", 1773400, 44100);
vgm.start();

// 记录寄存器写入
vgm.writeAYRegister(0, 0x34);   // 音调A低字节
vgm.writeAYRegister(1, 0x12);   // 音调A高字节
vgm.writeAYRegister(7, 0xFE);   // 混合器
vgm.writeAYRegister(8, 0x0F);   // 音量A

// 记录延迟（44100样本 = 1秒）
vgm.writeDelay(44100);

// 完成录制
vgm.stop();
```

### 2. ChipInterceptor - 芯片拦截器

**文件**: [chip_interceptor.h](chip_interceptor.h), [chip_interceptor.cpp](chip_interceptor.cpp)

**功能**:
- ✅ 回调机制拦截寄存器写入
- ✅ 跟踪当前寄存器状态
- ✅ 支持单寄存器和整帧记录
- ✅ 延迟回调

**使用示例**:
```cpp
ChipInterceptor interceptor;

// 设置回调
interceptor.setRegisterWriteCallback([&](uint8_t reg, uint8_t value) {
    vgmWriter.writeAYRegister(reg, value);
});

interceptor.setDelayCallback([&](uint32_t samples) {
    vgmWriter.writeDelay(samples);
});

// 启用拦截
interceptor.setEnabled(true);

// 在渲染循环中调用
interceptor.onRegisterWrite(regAddr, regValue);
interceptor.onDelay(samplesRendered);
```

## 集成挑战

### 问题：如何获取AY寄存器变化？

ZXTune的播放流程：

```
Module::Renderer::RenderFrame()
  ↓
Sound::Backend::ApplyData(DataChunk)
  ↓
Devices::AYM::Device::RenderData(DataChunk)
  ↓
PSG::SetNewData(Registers)
  ↓
AYMDevice::SetMixer/SetToneA/SetToneB/...
```

**关键点**: `DataChunk` 包含 `Registers` 数据，它记录了哪些寄存器改变及其新值。

### ZXTune内部已有的Dumper机制

ZXTune已经提供了Dumper接口用于导出PSG、FYM等格式：

**文件**: `libzxtune/src/devices/aym/dumper.h`

```cpp
class Dumper : public Device {
public:
  virtual void GetDump(Dump& result) const = 0;
};

// 现有的dumper格式
Dumper::Ptr CreatePSGDumper(DumperParameters::Ptr params);
Dumper::Ptr CreateZX50Dumper(DumperParameters::Ptr params);
Dumper::Ptr CreateFYMDumper(FYMDumperParameters::Ptr params);
```

**工作原理**:
1. Dumper作为Device代理，拦截所有`RenderData()`调用
2. 记录所有DataChunk（包含时间戳和寄存器变化）
3. 使用FramedDumpBuilder构建输出格式

## 实现方案

### 方案A：创建VGM Dumper（推荐）

参考PSGDumper的实现，创建VGMDumper：

**优势**:
- ✅ 完全集成到ZXTune架构
- ✅ 自动获取所有寄存器变化
- ✅ 精确的时间同步
- ✅ 支持优化（跳过未改变的寄存器）

**实现步骤**:

1. **创建VGMDumper类** (参考`libzxtune/src/devices/aym/dumper/fym.cpp`)

```cpp
// vgm_dumper.cpp
namespace Devices {
namespace AYM {

class VGMDumpBuilder : public FramedDumpBuilder {
public:
  VGMDumpBuilder(const std::string& filename, uint32_t clockFreq)
    : writer_(filename, clockFreq, 44100)
  {}

  virtual void Initialize() {
    writer_.start();
  }

  virtual void Finalize(Dump& result) {
    writer_.stop();
    // result可以包含文件路径信息
  }

  virtual void WriteFrame(uint_t framesPassed,
                         const Registers& state,
                         const Registers& update) {
    // 写入延迟
    if (framesPassed > 0) {
      uint32_t samples = framesPassed * samplesPerFrame_;
      writer_.writeDelay(samples);
    }

    // 写入改变的寄存器
    for (Registers::IndicesIterator it(update); it; ++it) {
      Registers::Index reg = *it;
      writer_.writeAYRegister(reg, update[reg]);
    }
  }

private:
  VGMWriter writer_;
  uint32_t samplesPerFrame_ = 882;  // 20ms @ 44.1kHz
};

Dumper::Ptr CreateVGMDumper(const std::string& filename,
                           uint32_t clockFreq = 1773400) {
  auto builder = boost::make_shared<VGMDumpBuilder>(filename, clockFreq);

  auto params = boost::make_shared<SimpleDumperParameters>();
  params->frameDuration = Time::Microseconds(20000);  // 20ms
  params->optimization = DumperParameters::NORMAL;

  return CreateDumper(params, builder);
}

}} // namespace Devices::AYM
```

2. **修改ZXTuneWin32Wrapper** 添加VGM录制支持

```cpp
// zxtune_wrapper.h
class ZXTuneWin32Wrapper {
public:
  // 启用VGM录制
  bool startVGMRecording(const std::string& filename);
  void stopVGMRecording();
  bool isRecordingVGM() const;

private:
  Devices::AYM::Dumper::Ptr vgmDumper_;
};

// zxtune_wrapper.cpp
bool ZXTuneWin32Wrapper::Impl::startVGMRecording(const std::string& filename) {
  if (!holder_) return false;

  // 创建VGM dumper
  vgmDumper_ = Devices::AYM::CreateVGMDumper(filename, 1773400);

  // 将dumper插入到渲染管道
  // 需要修改renderer的输出链
  return true;
}
```

3. **集成到播放器**

```cpp
// main_realtime_v2.cpp
RealtimePlayerV2 player(selectedAPI);
player.loadFile(filename);

// 启用VGM录制
std::string vgmFilename = filename + ".vgm";
player.startVGMRecording(vgmFilename);

player.play();
// ... 播放过程 ...
player.stop();

// VGM自动保存
```

### 方案B：外部Hook（简单但不完美）

在ZXTuneWin32Wrapper外部拦截渲染调用：

**优势**:
- ✅ 不需要修改ZXTune内部代码
- ✅ 实现简单

**劣势**:
- ❌ 无法获取精确的寄存器变化
- ❌ 只能记录时间延迟
- ❌ 需要猜测寄存器值

```cpp
// 简化方案 - 仅记录时间
class SimpleVGMRecorder {
public:
  void onRenderSamples(int samples) {
    if (recording_) {
      vgmWriter_.writeDelay(samples);

      // 问题：无法获取寄存器变化！
      // 需要从其他途径获取芯片状态
    }
  }
private:
  VGMWriter vgmWriter_;
  bool recording_;
};
```

## 当前状态

| 组件 | 状态 | 说明 |
|------|------|------|
| VGMWriter | ✅ 完成 | 可独立使用，正确生成VGM文件 |
| ChipInterceptor | ✅ 完成 | 回调框架已就绪 |
| VGMDumper | ❌ 未实现 | 需要集成到ZXTune内部 |
| Wrapper集成 | ❌ 未实现 | 需要修改zxtune_wrapper.cpp |
| 播放器UI | ❌ 未实现 | 需要添加--record-vgm选项 |

## 下一步工作

### 优先级1：创建VGMDumper

1. 在`win32_player/`目录创建`vgm_dumper.cpp`
2. 实现`VGMDumpBuilder`类（参考FYM dumper）
3. 实现`CreateVGMDumper()`工厂方法
4. 添加到CMakeLists.txt

### 优先级2：集成到Wrapper

1. 修改`ZXTuneWin32Wrapper::Impl`
2. 添加`vgmDumper_`成员
3. 实现`startVGMRecording()`和`stopVGMRecording()`
4. 在渲染管道中插入dumper

### 优先级3：用户界面

1. 在`main_realtime_v2.cpp`添加`--record-vgm`选项
2. 自动生成VGM文件名（基于输入文件名）
3. 显示录制状态

## 测试计划

### 单元测试

```cpp
// 测试VGMWriter基本功能
void testVGMWriter() {
  VGMWriter vgm("test.vgm", 1773400, 44100);
  vgm.start();

  // 写入一些寄存器
  vgm.writeAYRegister(7, 0xFE);  // 混合器
  vgm.writeAYRegister(8, 0x0F);  // 音量A
  vgm.writeDelay(44100);          // 1秒

  vgm.stop();

  // 验证文件存在且大小合理
  // 验证VGM头部正确
}
```

### 集成测试

```bash
# 播放并录制VGM
$ zxtune_realtime_v2.exe --record-vgm Mizerna-Cicha.pt3

# 验证生成的VGM文件
$ file Mizerna-Cicha.pt3.vgm
Mizerna-Cicha.pt3.vgm: VGM music file, version 1.51

# 使用VGM播放器播放（例如VGMPlay）
$ vgmplay Mizerna-Cicha.pt3.vgm
```

## 技术参考

### VGM规范
- [VGM文件格式规范 v1.71](http://www.smspower.org/uploads/Music/vgmspec171.txt)
- VGM官方网站：http://vgmrips.net/

### ZXTune相关
- AYM Dumper接口：`libzxtune/src/devices/aym/dumper.h`
- FYM Dumper实现：`libzxtune/src/devices/aym/dumper/fym.cpp`
- PSG Dumper实现：`libzxtune/src/devices/aym/dumper/psg.cpp`

### AY-3-8910芯片
- 时钟频率：1.773400 MHz (ZX Spectrum)
- 寄存器：14个（0-13）
- 帧率：50Hz (PAL) / 60Hz (NTSC)

## 局限性

1. **只支持AY-3-8910芯片**
   - ZXTune支持多种芯片，但VGM录制目前只针对AY
   - 其他芯片（SAA1099、Beeper等）需要单独实现

2. **不支持多芯片**
   - 某些格式使用双AY芯片
   - VGM支持多芯片，但需要额外实现

3. **无循环点检测**
   - VGM支持循环点标记
   - 需要Module信息来确定循环位置

## 总结

VGM抓取功能的基础组件（VGMWriter、ChipInterceptor）已经完成。要实现完整的实时VGM录制，需要：

1. **创建VGMDumper** - 集成到ZXTune的Dumper框架
2. **修改Wrapper** - 暴露VGM录制API
3. **UI集成** - 添加命令行选项和状态显示

推荐采用**方案A（VGM Dumper）**，它能完全利用ZXTune现有的架构，实现高质量的VGM录制。

---

**当前文件状态**:
- ✅ [vgm_writer.h](vgm_writer.h) - VGM写入器接口
- ✅ [vgm_writer.cpp](vgm_writer.cpp) - VGM写入器实现
- ✅ [chip_interceptor.h](chip_interceptor.h) - 芯片拦截器接口
- ✅ [chip_interceptor.cpp](chip_interceptor.cpp) - 芯片拦截器实现
- ⏳ vgm_dumper.cpp - 待实现
- ⏳ zxtune_wrapper修改 - 待实现
