# ZXTune 实时播放器使用指南

## 概述

`zxtune_realtime.exe` 是一个交互式实时音乐播放器，使用WinMM (waveOut) API实现低延迟音频输出。

## 技术实现

### 选择WinMM的原因

对比Windows平台可用的音频API：

| API | 延迟 | 复杂度 | 依赖 | 推荐度 |
|-----|------|--------|------|--------|
| **WinMM/waveOut** | 50-100ms | ⭐ 简单 | ✅ 已有winmm.lib | ⭐⭐⭐⭐⭐ |
| DirectSound | 20-50ms | ⭐⭐ 中等 | ❌ 需COM初始化 | ⭐⭐⭐ |
| WASAPI | 10-20ms | ⭐⭐⭐ 复杂 | ❌ 需COM+复杂配置 | ⭐⭐ |
| XAudio2 | 10-30ms | ⭐⭐ 中等 | ❌ 需DirectX SDK | ⭐⭐ |

**最终选择**: WinMM (waveOut)
- ✅ 实现简单（约300行代码）
- ✅ 无需额外依赖
- ✅ 不需要COM初始化
- ✅ 对芯片音乐播放延迟足够低
- ✅ 兼容性极好（Windows 95+）

### 核心特性

#### 1. 三缓冲机制
使用3个音频缓冲区循环填充：
```
缓冲区1 [播放中] ──┐
缓冲区2 [排队]   ──┼─→ waveOut驱动
缓冲区3 [填充中] ──┘
```

#### 2. 独立播放线程
- 主线程：处理用户输入和UI更新
- 播放线程：负责音频缓冲区管理和渲染
- 使用`std::atomic`实现线程安全的状态控制

#### 3. 实时音量控制
通过`waveOutSetVolume`直接控制硬件音量，无需重新采样

## 使用方法

### 基本用法

```bash
# 使用默认采样率(44100Hz)播放
zxtune_realtime.exe music.pt3

# 指定采样率
zxtune_realtime.exe music.ay 48000
```

### 播放控制

启动播放器后，可以使用以下按键控制：

| 按键 | 功能 |
|------|------|
| **空格** | 暂停/继续播放 |
| **+** 或 **=** | 增加音量（每次+5%） |
| **-** 或 **_** | 减少音量（每次-5%） |
| **S** | 显示音乐详细信息 |
| **Q** 或 **ESC** | 退出播放器 |

### 使用示例

```bash
# 播放PT3文件
$ zxtune_realtime.exe Mizerna-Cicha.pt3

成功加载文件: Mizerna-Cicha.pt3
标题: mizerna.cicha
作者: pator/jkr^speccy.pl ay abc112023
格式: PT3
时长: 138 秒

采样率: 44100 Hz

按任意键开始播放...

播放控制: 空格=暂停/继续, +/-=音量, Q/ESC=退出

[播放] 45s / 138s | 音量: 75%
```

## 架构设计

### 类结构

```cpp
class RealtimePlayer {
    // WinMM句柄
    HWAVEOUT hWaveOut_;

    // 三缓冲区
    WAVEHDR waveHeaders_[3];
    std::vector<int16_t> buffers_[3];

    // ZXTune包装器
    ZXTuneWin32Wrapper wrapper_;

    // 播放线程
    std::thread playThread_;

    // 原子状态标志
    std::atomic<bool> playing_;
    std::atomic<bool> paused_;
    std::atomic<bool> stopRequested_;
};
```

### 播放流程

```
1. 初始化
   loadFile()
   ├─> ZXTuneWin32Wrapper::loadFile()
   └─> 显示音乐信息

2. 开始播放
   play()
   ├─> initWaveOut()
   │   ├─> waveOutOpen()
   │   └─> waveOutPrepareHeader() × 3
   └─> 启动播放线程

3. 播放循环（在独立线程）
   playThreadFunc()
   ├─> 预填充所有缓冲区
   ├─> waveOutWrite() × 3
   └─> while (playing)
       ├─> 等待缓冲区完成
       ├─> fillBuffer()
       │   └─> wrapper_.renderSamples()
       └─> waveOutWrite()

4. 停止播放
   stop()
   ├─> 设置stopRequested标志
   ├─> 等待播放线程结束
   ├─> waveOutReset()
   ├─> waveOutUnprepareHeader() × 3
   └─> waveOutClose()
```

### 缓冲区管理

- **缓冲区大小**: 4096样本 × 2通道 × 2字节 = 16KB
- **缓冲区数量**: 3个（三缓冲）
- **延迟**: 约93ms @ 44.1kHz（4096/44100 × 1000）
- **总内存**: 48KB音频缓冲

### 线程同步

使用原子变量避免锁开销：
```cpp
std::atomic<bool> playing_;    // 播放状态
std::atomic<bool> paused_;     // 暂停状态
std::atomic<bool> stopRequested_; // 停止请求
```

## 性能特性

### 延迟分析

| 组件 | 延迟 |
|------|------|
| 单缓冲区 | ~93ms (4096样本 @ 44.1kHz) |
| 三缓冲总计 | ~279ms |
| waveOut驱动 | ~20-30ms |
| **总延迟** | **~300-330ms** |

对于芯片音乐播放，这个延迟完全可以接受。

### CPU占用

- **播放线程**: <1% (仅在缓冲区填充时活跃)
- **主线程**: <0.1% (等待键盘输入)
- **渲染**: ~2-5% (取决于音乐复杂度)

### 内存占用

- **基础**: ~50MB (libzxtune核心)
- **音频缓冲**: 48KB
- **总计**: ~50MB

## API参考

### RealtimePlayer类

#### 公共方法

```cpp
// 文件加载
bool loadFile(const std::string& filename);
void setSampleRate(int sampleRate);

// 播放控制
bool play();      // 开始播放
void pause();     // 暂停
void resume();    // 继续
void stop();      // 停止

// 位置控制
void seek(int positionMs);
int getCurrentPositionMs() const;
int getDurationMs() const;

// 状态查询
bool isPlaying() const;
bool isPaused() const;
bool isLoaded() const;

// 音量控制 (0-100)
void setVolume(int volume);
int getVolume() const;

// 信息获取
std::string getTitle() const;
std::string getAuthor() const;
std::string getFormat() const;
```

### 使用示例代码

```cpp
#include "realtime_player.h"

int main() {
    RealtimePlayer player;

    // 设置采样率
    player.setSampleRate(44100);

    // 加载文件
    if (!player.loadFile("music.pt3")) {
        return 1;
    }

    // 开始播放
    if (!player.play()) {
        return 1;
    }

    // 等待播放完成
    while (player.isPlaying()) {
        Sleep(100);
    }

    return 0;
}
```

## 故障排除

### 问题1: 音频设备打开失败

**症状**:
```
错误: 无法打开音频设备 (错误码: 2)
```

**原因**:
- 音频设备被其他程序占用
- 采样率不被硬件支持

**解决**:
- 关闭其他音频程序
- 尝试标准采样率 (44100, 48000)

### 问题2: 播放卡顿

**原因**:
- CPU占用过高
- 缓冲区太小

**解决**:
- 关闭其他程序
- 在`realtime_player.h`中增加`BUFFER_SAMPLES`

### 问题3: 音量太小/太大

**解决**:
- 使用 +/- 键调整音量
- 检查Windows系统音量设置

## 与WAV转换器对比

| 特性 | 实时播放器 | WAV转换器 |
|------|-----------|-----------|
| 用途 | 实时播放 | 文件转换 |
| 输出 | 音频设备 | WAV文件 |
| 交互 | 交互式控制 | 批处理 |
| 延迟 | ~300ms | N/A |
| CPU | 实时 | 可以更快 |
| 适用场景 | 试听、欣赏 | 批量转换 |

## 技术限制

1. **延迟**: 约300ms，不适合需要低延迟的场景（如游戏音效）
2. **单实例**: 一次只能播放一个文件
3. **无可视化**: 纯文本界面，无频谱显示
4. **无播放列表**: 不支持多文件队列

## 未来改进

可能的改进方向：

1. **降低延迟**: 使用WASAPI独占模式（10-20ms）
2. **可视化**: 添加ASCII艺术频谱显示
3. **播放列表**: 支持M3U格式
4. **均衡器**: 添加简单的频率调节
5. **录制**: 支持录制为WAV文件

## 技术细节

### waveOut API调用流程

```c
// 1. 打开设备
waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, callback, userdata, flags);

// 2. 准备缓冲区
waveOutPrepareHeader(hWaveOut, &header, sizeof(WAVEHDR));

// 3. 写入数据
waveOutWrite(hWaveOut, &header, sizeof(WAVEHDR));

// 4. 控制播放
waveOutPause(hWaveOut);      // 暂停
waveOutRestart(hWaveOut);    // 继续
waveOutReset(hWaveOut);      // 停止并清空缓冲

// 5. 音量控制
waveOutSetVolume(hWaveOut, volume);

// 6. 清理
waveOutUnprepareHeader(hWaveOut, &header, sizeof(WAVEHDR));
waveOutClose(hWaveOut);
```

### WAVEHDR结构

```c
typedef struct {
    LPSTR  lpData;          // 音频数据指针
    DWORD  dwBufferLength;  // 缓冲区大小
    DWORD  dwFlags;         // 状态标志
    DWORD  dwLoops;         // 循环次数（未使用）
    // ... 其他字段
} WAVEHDR;
```

重要标志位：
- `WHDR_PREPARED`: 缓冲区已准备
- `WHDR_DONE`: 缓冲区播放完成
- `WHDR_INQUEUE`: 缓冲区在播放队列中

## 参考资料

- [waveOut API文档](https://docs.microsoft.com/en-us/windows/win32/multimedia/waveform-audio)
- [MSDN音频编程指南](https://docs.microsoft.com/en-us/windows/win32/multimedia/audio-mixer-programming-guide)

---

**实现日期**: 2026-01-18
**开发环境**: MinGW-w64 GCC 15.2.0, Windows 11
