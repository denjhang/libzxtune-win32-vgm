# ZXTune Win32 控制台播放器

一个基于libzxtune的纯Win32控制台音乐播放器，用于将复古芯片音乐格式转换为WAV文件。

## 项目概述

本项目将libzxtune移植为独立的Windows控制台应用程序，专注于音乐文件到WAV格式的转换功能。通过排除不必要的依赖和复杂的文件系统操作，实现了轻量级的芯片音乐转换工具。

### 主要特性

- **纯Win32实现**: 不依赖外部GUI框架
- **静态链接**: 生成单一可执行文件（约25MB）
- **高质量输出**: 支持自定义采样率的16-bit立体声WAV输出
- **广泛格式支持**: 支持30+种复古芯片音乐格式
- **详细元数据**: 显示标题、作者、格式和时长信息
- **进度显示**: 实时显示转换进度

## 构建说明

### 环境要求

- **编译器**: MinGW-w64 GCC 15.2.0 或更高版本
- **CMake**: 4.1.2 或更高版本
- **系统**: Windows 10/11 (MSYS2/MinGW64环境)
- **依赖库**: zlib (系统库)

### 构建步骤

```bash
cd win32_player
mkdir build
cd build
cmake ..
make -j4
```

构建成功后，可执行文件位于 `build/bin/zxtune_player.exe`

### 编译选项

项目使用以下关键编译定义：

- `MODIZER`: 排除RAR、LHA等需要外部库的格式
- `UNICODE` / `_UNICODE`: 支持Unicode文件路径
- `BOOST_ALL_NO_LIB`: 使用嵌入的boost头文件
- `WORDS_LITTLE_ENDIAN`: 小端字节序

## 使用方法

### 基本用法

```bash
zxtune_player.exe <输入文件> <输出文件.wav> [采样率]
```

### 参数说明

- **输入文件**: 支持的音乐文件路径（必需）
- **输出文件**: 输出WAV文件路径（必需）
- **采样率**: 可选，默认44100Hz（支持8000-192000Hz）

### 使用示例

```bash
# 使用默认采样率(44100Hz)转换
zxtune_player.exe music.pt3 output.wav

# 指定48000Hz采样率
zxtune_player.exe music.mod output.wav 48000

# 转换AY格式
zxtune_player.exe track.ay music.wav
```

### 输出信息

程序会显示以下信息：

```
成功加载文件: music.pt3
标题: Song Title
作者: Artist Name
格式: PT3
采样率: 44100 Hz
时长: 138 秒
开始转换...
进度: 0%
进度: 10%
...
转换完成!
输出文件: output.wav
文件大小: 24382052 字节
音频长度: 138 秒
```

## 支持的音乐格式

### AY芯片音乐格式 (30种)

#### ProTracker系列
- **PT1** - ProTracker 1.x
- **PT2** - ProTracker 2.x
- **PT3** - ProTracker 3.x (最常见的ZX Spectrum格式)
- **VTX** - Vortex Tracker编译格式

#### SoundTracker系列
- **ST1** - SoundTracker 1.x
- **ST3** - SoundTracker 3.x
- **STC** - SoundTracker编译格式
- **STP** - SoundTracker Pro
- **SQT** - SQ-Tracker

#### 其他AY格式
- **ASC** - ASC Sound Master
- **FTC** - Fast Tracker
- **GTR** - Global Tracker
- **PSC** - ProSound Creator
- **PSG** - Programmable Sound Generator
- **PSM** - ProSound Maker
- **AY** - AY文件容器
- **TS** - TurboSound

### DAC/数字化格式 (7种)

- **CHI** - Chip Tracker
- **DMM** - Digital Music Maker
- **DST** - Digital Studio
- **ET1** - Extreme Tracker 1
- **PDT** - Pro Tracker
- **SQD** - SQ Digital Tracker
- **STR** - Sample Tracker

### FM芯片格式 (3种)

- **TFC** - TurboFM Compiler
- **TFD** - TurboFM data
- **TFE** - TFM Music Maker

### SAA芯片格式

- **COP** - SAM Coupe

### 容器格式

- **TRD** - TR-DOS磁盘镜像
- **SCL** - Sinclair磁盘镜像
- **ZIP** - ZIP压缩包
- **ZXZIP** - ZXZip格式
- **HRIP** - Hrip归档
- **ZXSTATE** - ZX-State快照

### 打包格式

支持多种ZX Spectrum打包/压缩格式：
- Hrust 1.x/2.x
- CodeCruncher
- DataSqueezer
- MegaLZ
- Hobeta
- Z80快照
等30+种打包格式

## 实现细节

### 架构设计

```
┌─────────────────────────────────────────┐
│        main.cpp (用户界面)              │
│  - 命令行参数解析                       │
│  - 进度显示                             │
│  - WAV文件写入                          │
└────────────────┬────────────────────────┘
                 │
┌────────────────▼────────────────────────┐
│     zxtune_wrapper.cpp (API包装)        │
│  - loadFile() - 文件加载                │
│  - renderSamples() - 音频渲染           │
│  - 元数据提取                           │
└────────────────┬────────────────────────┘
                 │
┌────────────────▼────────────────────────┐
│      libzxtune核心库                    │
│  - Module::Detect() - 格式检测          │
│  - Module::Renderer - 音频渲染引擎      │
│  - Devices (AY, Z80, DAC等) - 芯片模拟  │
└─────────────────────────────────────────┘
```

### 核心组件

#### 1. ZXTuneWin32Wrapper ([zxtune_wrapper.cpp](zxtune_wrapper.cpp))

封装libzxtune复杂接口的C++包装类：

- **模块检测**: 自动识别30+种音乐格式
- **音频渲染**: 逐帧渲染音频样本
- **参数管理**: 采样率、循环模式等
- **元数据提取**: 标题、作者、格式信息

关键实现：
```cpp
class Impl {
    Module::Holder::Ptr moduleHolder_;      // 模块持有者
    Module::Renderer::Ptr renderer_;        // 渲染器
    SimpleAudioReceiver simpleReceiver_;    // 音频接收器

    bool loadFile(const std::string& filename);
    int renderSamples(int16_t* buffer, int maxSamples);
};
```

#### 2. 桩实现文件

为排除的组件提供桩实现，避免链接错误：

- [backend_stubs.cpp](backend_stubs.cpp): 音频后端桩（OSS, ALSA, DirectSound等）
- [plugin_stubs.cpp](plugin_stubs.cpp): 插件桩（XMP, SID）
- [format_stubs.cpp](format_stubs.cpp): 格式桩（RAR, LHA）
- [io_stubs.cpp](io_stubs.cpp): IO提供者桩（boost::filesystem依赖）
- [modizer_stubs.cpp](modizer_stubs.cpp): Modizer特定符号

#### 3. 音频渲染流程

```
loadFile()
  → Binary::CreateContainer()          // 创建二进制容器
  → Module::Detect()                   // 检测格式并创建模块
  → moduleHolder_->CreateRenderer()    // 创建渲染器

renderSamples() (循环直到结束)
  → renderer_->RenderFrame()           // 渲染一帧
  → receiver_->ApplyData()             // 接收音频数据
  → 转换为int16_t立体声               // 输出到缓冲区
```

#### 4. 芯片模拟器

- **AY-3-8910/YM2149**: ZX Spectrum标准声音芯片
- **Z80 CPU**: 使用z80ex库模拟
- **Beeper**: ZX Spectrum蜂鸣器
- **DAC**: 数字音频转换器
- **SAA1099**: SAM Coupe声音芯片
- **YM2203**: FM合成芯片

### 排除的组件

为简化构建和减少依赖，以下组件被排除：

#### 音频后端
- ALSA, OSS (Linux)
- DirectSound, Win32 WaveOut (需要复杂初始化)
- SDL, PortAudio (外部依赖)
- MP3, OGG, FLAC编码器

#### 格式支持
- **RAR**: 需要libunrar
- **LHA**: 需要liblha
- **XMP**: 需要libxmp（MOD/XM/IT格式）
- **SID**: 需要libsidplayfp（Commodore 64格式）

#### 平台功能
- boost::filesystem（文件系统遍历）
- 网络IO提供者
- GUI组件
- 异步处理

### 技术挑战与解决方案

#### 1. Boost依赖问题

**问题**: 系统boost库(1.89)与嵌入boost头文件ABI不兼容

**解决**:
- 排除使用boost::filesystem的文件
- 直接使用标准库文件操作
- 保留boost智能指针和format（仅头文件）

#### 2. z80ex链接问题

**问题**: z80ex符号未定义

**解决**:
- 将z80ex源文件直接编译到项目
- 添加z80ex包含目录到CMake
- 正确配置opcodes.c包含路径

#### 3. zlib链接顺序

**问题**: 静态库链接顺序导致符号未解析

**解决**:
```cmake
target_link_libraries(zxtune_player
    winmm ole32 ... ws2_32
    /mingw64/lib/libz.a  # 必须放最后
)
```

#### 4. LHA/RAR崩溃

**问题**: 桩实现返回空指针导致段错误

**解决**:
- 在源码级别排除：`#if !defined(MODIZER)`
- 添加MODIZER宏到编译定义
- 修改[plugins.cpp](../libzxtune/src/core/plugins/containers/plugins.cpp)将LHA也加入条件编译

## 性能特性

### 渲染性能

- **缓冲大小**: 4096样本/次（约93ms @ 44.1kHz）
- **渲染速度**: 实时渲染，通常快于实际播放时间
- **内存占用**: 约50MB工作集

### 输出质量

- **采样格式**: 16-bit signed PCM
- **声道**: 立体声（2通道）
- **采样率**: 8000-192000 Hz（推荐44100或48000）
- **动态范围**: 典型10-15 dB（芯片音乐特性）

## 测试结果

### 测试文件

两个PT3格式测试文件的分析结果：

#### Mizerna-Cicha.pt3
- **时长**: 138.22秒
- **峰值**: -3.96 dB (63.42%)
- **RMS**: -15.93 dB (15.98%)
- **动态范围**: 11.97 dB
- **文件大小**: 24.4 MB

#### She-Stole-My-Cat.pt3
- **时长**: 151.34秒
- **峰值**: -4.17 dB (61.85%)
- **RMS**: -14.05 dB (17.51%)
- **动态范围**: 9.87 dB
- **文件大小**: 26.7 MB

### 音频质量验证

使用附带的[wav_analyzer.exe](wav_analyzer.cpp)工具可以验证输出质量：

```bash
wav_analyzer.exe output.wav
```

输出包括：
- 峰值幅度和范围
- RMS音量电平
- 动态范围（dB）
- 幅度分布直方图

## 已知限制

1. **格式支持**:
   - 不支持RAR、LHA压缩包
   - 不支持XMP格式（MOD/XM/IT）
   - 不支持SID格式（C64音乐）

2. **功能限制**:
   - 仅支持转换为WAV，不支持实时播放
   - 不支持播放列表
   - 不支持音效处理（均衡器、混响等）
   - 不支持循环模式设置（固定播放一次）

3. **平台限制**:
   - 仅支持Windows平台
   - 需要MinGW/MSYS2环境构建
   - 不支持Visual Studio编译（使用了GCC扩展）

## 文件结构

```
win32_player/
├── CMakeLists.txt              # CMake构建配置
├── main.cpp                    # 主程序入口
├── zxtune_wrapper.h/cpp        # ZXTune API包装
├── backend_stubs.cpp           # 音频后端桩
├── plugin_stubs.cpp            # 插件桩
├── format_stubs.cpp            # 格式桩
├── io_stubs.cpp                # IO桩
├── modizer_stubs.cpp           # Modizer符号桩
├── wav_analyzer.cpp            # WAV分析工具
├── build/                      # 构建目录
│   └── bin/
│       ├── zxtune_player.exe   # 主程序
│       └── wav_analyzer.exe    # 分析工具
└── README.md                   # 本文档
```

## 依赖库版本

- **libzxtune**: r5056 (嵌入式)
- **boost**: 嵌入式头文件（版本未知）
- **z80ex**: 1.1.19pre1
- **zlib**: 系统版本（MinGW64提供）

## 构建系统

### CMake配置要点

```cmake
# C++14标准（boost兼容性）
set(CMAKE_CXX_STANDARD 14)

# 包含目录
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/boost
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/3rdparty
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/3rdparty/z80ex/include
)

# 排除不需要的源文件（通过正则表达式）
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*test.*")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*benchmark.*")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/.*")
...

# 链接库顺序很重要
target_link_libraries(zxtune_player
    winmm ole32 oleaut32 uuid advapi32 shell32 user32 kernel32 ws2_32
    /mingw64/lib/libz.a  # zlib必须最后
)

# 关键宏定义
target_compile_definitions(zxtune_player PRIVATE
    UNICODE _UNICODE
    BOOST_ALL_NO_LIB
    MODIZER                 # 排除RAR/LHA
    WORDS_LITTLE_ENDIAN     # 字节序
    Z80EX_VERSION_MAJOR=1   # z80ex版本
    ...
)
```

## 故障排除

### 编译错误

**问题**: `undefined reference to z80ex_create`

**解决**: 清理构建目录重新编译
```bash
cd build
rm -rf *
cmake ..
make
```

**问题**: `undefined reference to compress2`

**解决**: 检查zlib链接顺序，必须在最后

### 运行时错误

**问题**: 段错误(Segmentation fault)

**原因**: LHA插件注册导致

**解决**: 确保定义了MODIZER宏，重新编译

**问题**: 无法加载文件

**原因**: 文件格式不支持或已损坏

**解决**: 检查文件格式是否在支持列表中

## 许可证

本项目基于libzxtune（GPL v3），遵循相同许可证。

## 参考链接

- [libzxtune官方仓库](https://bitbucket.org/zxtune/zxtune)
- [ZX Spectrum文件格式](https://worldofspectrum.org)
- [AY芯片技术手册](http://cpctech.cpc-live.com)

## 更新日志

### v1.0 (2026-01-18)
- 初始版本
- 支持30+种芯片音乐格式
- WAV输出功能
- 音量分析工具
- 完整的元数据显示

---

**开发环境**: MinGW-w64 GCC 15.2.0, CMake 4.1.2, Windows 10/11
