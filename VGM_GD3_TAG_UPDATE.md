# VGM GD3标签更新说明

## 更新日期
2026年1月18日

## 新的GD3标签映射

根据用户要求，VGM文件的GD3标签（元数据）已更新为以下映射关系：

### GD3标签字段（UTF-16LE编码）

| 字段名称 | 旧映射 | 新映射 | 说明 |
|---------|--------|--------|------|
| **Track name (English)** | title | title | 曲目标题（从模块中提取） |
| Track name (Japanese) | 空 | 空 | 日文标题（不使用） |
| **Game name (English)** | 空 | **"ZXTune"** | 游戏/应用名称 |
| Game name (Japanese) | 空 | 空 | 日文游戏名（不使用） |
| **System name (English)** | "ZX Spectrum" | **"ZX Spectrum" 或 "SAM Coupe"** | 根据format自动判断 |
| System name (Japanese) | 空 | 空 | 日文系统名（不使用） |
| **Track author (English)** | author | author | PT3文件内作者信息 |
| Track author (Japanese) | 空 | 空 | 日文作者（不使用） |
| **Release date** | 空 | **date（如有）** | PT3音乐文件的创建日期或内置日期 |
| **Converted by** | "ZXTune" | **"Denjhang"** | 提取者/转换者 |
| **Notes** | 空 | **"libzxtune vgm mod by Claude & Denjhang 20260118"** | 备注（包含转换日期） |

## 技术实现

### 1. 系统名称自动判断

根据音乐格式（format）自动判断目标系统：

```cpp
String systemName;
if (formatLower.find(FromStdString("sam")) != String::npos) {
    systemName = FromStdString("SAM Coupe");
} else {
    systemName = FromStdString("ZX Spectrum");
}
```

- 如果format包含"sam"（不区分大小写）→ "SAM Coupe"
- 其他所有格式 → "ZX Spectrum"（默认）

### 2. 日期信息提取

尝试从模块属性中提取日期：

```cpp
String vgmDate;
if (moduleProps_) {
    String dateValue;
    if (moduleProps_->FindValue(Module::ATTR_DATE, dateValue)) {
        vgmDate = dateValue;
    }
}
```

- 如果模块包含`Module::ATTR_DATE`属性，使用该值
- 否则日期字段为空

### 3. 更新的API签名

```cpp
Dumper::Ptr CreateVGMDumper(
    uint32_t clockFreq = 1773400,      // AY-3-8910时钟频率
    uint32_t sampleRate = 44100,       // 采样率
    const String& title = String(),    // 曲目标题
    const String& author = String(),   // 作者
    uint_t loopFrame = 0,              // 循环帧
    const String& format = String(),   // 格式（用于判断系统）
    const String& date = String()      // 发行日期
);
```

## 测试结果

### 测试文件1: Mizerna-Cicha.pt3

**GD3标签内容：**
```
Track name:     mizerna.cicha
Track name (JP): (空)
Game name:      ZXTune
Game name (JP): (空)
System name:    ZX Spectrum
System name(JP):(空)
Author:         pator/jkr^speccy.pl ay abc112023
Author (JP):    (空)
Release date:   (空)  ← PT3文件无内置日期
Converter:      Denjhang
Notes:          libzxtune vgm mod by Claude & Denjhang 20260118
```

### 测试文件2: She-Stole-My-Cat.pt3

**GD3标签内容：**
```
Track name:     she stole my cat 4 smfx cracktro
Track name (JP): (空)
Game name:      ZXTune
Game name (JP): (空)
System name:    ZX Spectrum
System name(JP):(空)
Author:         pator .xm --> ym mono 2k25
Author (JP):    (空)
Release date:   (空)  ← PT3文件无内置日期
Converter:      Denjhang
Notes:          libzxtune vgm mod by Claude & Denjhang 20260118
```

## 十六进制验证

### Mizerna-Cicha.pt3 VGM GD3标签（UTF-16LE）
```
6d 00 69 00 7a 00 65 00 72 00 6e 00 61 00 2e 00 63 00 69 00 63 00 68 00 61 00 00 00
→ "mizerna.cicha"

00 00
→ (空 - Japanese track name)

5a 00 58 00 54 00 75 00 6e 00 65 00 00 00
→ "ZXTune"

00 00
→ (空 - Japanese game name)

5a 00 58 00 20 00 53 00 70 00 65 00 63 00 74 00 72 00 75 00 6d 00 00 00
→ "ZX Spectrum"

00 00
→ (空 - Japanese system name)

70 00 61 00 74 00 6f 00 72 00 2f 00 6a 00 6b 00 72 00 5e 00 73 00 70 00 65 00 63 00 63 00 79 00 2e 00 70 00 6c 00 20 00 61 00 79 00 20 00 61 00 62 00 63 00 31 00 31 00 32 00 30 00 32 00 33 00 00 00
→ "pator/jkr^speccy.pl ay abc112023"

00 00
→ (空 - Japanese author)

00 00
→ (空 - Release date)

44 00 65 00 6e 00 6a 00 68 00 61 00 6e 00 67 00 00 00
→ "Denjhang"

6c 00 69 00 62 00 7a 00 78 00 74 00 75 00 6e 00 65 00 20 00 76 00 67 00 6d 00 20 00 6d 00 6f 00 64 00 20 00 62 00 79 00 20 00 43 00 6c 00 61 00 75 00 64 00 65 00 20 00 26 00 20 00 44 00 65 00 6e 00 6a 00 68 00 61 00 6e 00 67 00 20 00 32 00 30 00 32 00 36 00 30 00 31 00 31 00 38 00 00 00
→ "libzxtune vgm mod by Claude & Denjhang 20260118"
```

## 修改的文件

### 1. libzxtune/src/devices/aym/dumper.h
- 更新`CreateVGMDumper()`签名，添加`format`和`date`参数

### 2. libzxtune/src/devices/aym/dumper/vgm.cpp
- 扩展`VGMDumpBuilder`构造函数，接受`format`和`date`
- 更新`GetResult()`中的GD3标签构建：
  - Game name: "ZXTune"
  - System name: 根据format判断（"ZX Spectrum" 或 "SAM Coupe"）
  - Release date: 使用date参数（如有）
  - Converter: "Denjhang"
  - Notes: "libzxtune vgm mod by Claude & Denjhang 20260118"
- 添加成员变量：`format_`, `date_`

### 3. win32_player/zxtune_wrapper.cpp
- 在`startVGMRecording()`中：
  - 提取`format_`（已在`extractMetadata()`中获取）
  - 从`moduleProps_`中尝试提取`Module::ATTR_DATE`
  - 将format和date传递给`CreateVGMDumper()`

## 用途和意义

### 1. 标准化元数据
- **Game name: "ZXTune"** - 明确标识这些VGM文件是由ZXTune生成的
- **System name: 自动判断** - 正确标识原始平台（ZX Spectrum vs SAM Coupe）
- **Converter: "Denjhang"** - 标识VGM转换工具的作者

### 2. 版本追踪
- **Notes字段** 包含：
  - 项目名称："libzxtune vgm mod"
  - 作者："Claude & Denjhang"
  - 日期："20260118"
- 便于追溯VGM文件的来源和版本

### 3. 兼容性
- 所有字段使用UTF-16LE编码，符合VGM 1.51规范
- 兼容VGMPlay、Foobar2000等主流VGM播放器
- 支持中英日韩等多语言字符

## 未来增强

### 可能的改进方向：

1. **文件系统日期** - 如果模块无内置日期，可以使用文件创建/修改时间
2. **格式检测增强** - 支持更多特殊格式的系统判断
3. **自定义转换者** - 允许用户通过命令行参数指定转换者名称
4. **动态日期** - 使用当前系统日期作为转换日期（而非固定的20260118）

## 总结

GD3标签更新已完成，所有新生成的VGM文件都将包含：
- ✅ Game name: "ZXTune"
- ✅ System: 自动判断（ZX Spectrum/SAM Coupe）
- ✅ Converter: "Denjhang"
- ✅ Notes: "libzxtune vgm mod by Claude & Denjhang 20260118"
- ✅ Release date: 从模块提取（如有）

所有更改向后兼容，不影响现有功能。
