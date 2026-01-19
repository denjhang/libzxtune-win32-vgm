# VGM GD3标签 - 最终完成报告

## 完成日期
2026年1月18日

## 所有GD3标签字段（完整映射）

根据用户要求，VGM文件的GD3标签（UTF-16LE编码）现在包含以下信息：

| GD3字段 | 来源 | 示例 |
|---------|------|------|
| **Track name (English)** | PT3文件标题 | "she stole my cat 4 smfx cracktro" |
| Track name (Japanese) | 空 | - |
| **Game name (English)** | **固定值："ZXTune"** ✨ | "ZXTune" |
| Game name (Japanese) | 空 | - |
| **System name (English)** | **自动判断** ✨ | "ZX Spectrum" 或 "SAM Coupe" |
| System name (Japanese) | 空 | - |
| **Track author (English)** | PT3文件作者 | "pator .xm --> ym mono 2k25" |
| Track author (Japanese) | 空 | - |
| **Release date** | **PT3内置日期 或 文件创建日期** ✨ | "2026-01-18" |
| **Converted by** | **固定值："Denjhang"** ✨ | "Denjhang" |
| **Notes** | **固定值** ✨ | "libzxtune vgm mod by Claude & Denjhang 20260118" |

## 核心更新

### ✅ 1. 游戏名称
- **值**: "ZXTune"
- **位置**: GD3标签第3字段（Game name English）

### ✅ 2. 系统名称自动判断
- **逻辑**: 根据音乐格式（format）自动判断
  - 包含"sam" → "SAM Coupe"
  - 其他 → "ZX Spectrum"（默认）
- **代码**:
```cpp
String systemName;
if (formatLower.find(FromStdString("sam")) != String::npos) {
    systemName = FromStdString("SAM Coupe");
} else {
    systemName = FromStdString("ZX Spectrum");
}
```

### ✅ 3. 转换者
- **值**: "Denjhang"
- **位置**: GD3标签第10字段（Converted by）

### ✅ 4. 注释/备注
- **值**: "libzxtune vgm mod by Claude & Denjhang 20260118"
- **包含**: 项目名称、作者、日期
- **位置**: GD3标签第11字段（Notes）

### ✅ 5. 发行日期（自动获取）
- **优先级1**: PT3文件内置日期（`Module::ATTR_DATE`）
- **优先级2**: 文件创建日期（Windows文件系统时间戳）
- **格式**: YYYY-MM-DD（如：2026-01-18）
- **实现**:

```cpp
// 1. 尝试从模块提取日期
String vgmDate;
if (moduleProps_->FindValue(Module::ATTR_DATE, dateValue)) {
    vgmDate = dateValue;
}

// 2. 如果模块没有日期，使用文件创建日期
if (vgmDate.empty() && !fileCreationDate_.empty()) {
    vgmDate = FromStdString(fileCreationDate_);
}
```

**文件创建日期获取**:
```cpp
static void getFileCreationDate(const std::string& filename, std::string& dateStr) {
    WIN32_FILE_ATTRIBUTE_DATA fileInfo;
    if (GetFileAttributesExA(filename.c_str(), GetFileExInfoStandard, &fileInfo)) {
        FILETIME ft = fileInfo.ftCreationTime;
        SYSTEMTIME st;
        FileTimeToSystemTime(&ft, &st);

        // 格式化为 YYYY-MM-DD
        snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d",
                 st.wYear, st.wMonth, st.wDay);
        dateStr = buffer;
    }
}
```

## 测试验证

### 测试用例1: Mizerna-Cicha.pt3

**文件信息**:
- 创建时间: 2026-01-18
- PT3内置日期: 无

**GD3标签结果**:
```
Track name      : mizerna.cicha
Game name       : ZXTune               ✓
System          : ZX Spectrum          ✓
Author          : pator/jkr^speccy.pl ay abc112023
Release date    : 2026-01-18          ✓ (使用文件创建日期)
Converter       : Denjhang             ✓
Notes           : libzxtune vgm mod by Claude & Denjhang 20260118  ✓
```

### 测试用例2: She-Stole-My-Cat.pt3

**文件信息**:
- 创建时间: 2026-01-18
- PT3内置日期: 无
- 格式: PT3

**GD3标签结果**:
```
Track name      : she stole my cat 4 smfx cracktro
Game name       : ZXTune               ✓
System          : ZX Spectrum          ✓
Author          : pator .xm --> ym mono 2k25
Release date    : 2026-01-18          ✓ (使用文件创建日期)
Converter       : Denjhang             ✓
Notes           : libzxtune vgm mod by Claude & Denjhang 20260118  ✓
```

## 技术实现细节

### 1. 文件日期处理的关键问题

**问题**: `loadFromMemory()` 在开始时调用 `reset()`，会清空 `fileCreationDate_`

**解决方案**: 在 `loadFile()` 中：
1. 调用 `loadFromMemory()` **之前**保存文件创建日期到临时变量
2. 调用 `loadFromMemory()` 后恢复日期信息

```cpp
bool loadFile(const std::string& filename) {
    // 在reset()之前保存文件时间戳
    std::string tempDate;
    getFileCreationDate(filename, tempDate);

    bool result = loadFromMemory(buffer.data(), buffer.size(), filename);

    // 恢复文件信息（因为loadFromMemory会调用reset()清空它们）
    if (result) {
        loadedFilename_ = filename;
        fileCreationDate_ = tempDate;  // 恢复日期
    }

    return result;
}
```

### 2. 修改的文件

#### libzxtune/src/devices/aym/dumper.h
- 添加 `format` 和 `date` 参数到 `CreateVGMDumper()`

#### libzxtune/src/devices/aym/dumper/vgm.cpp
- 扩展 `VGMDumpBuilder` 支持 format 和 date
- 实现系统名称自动判断逻辑
- 更新 GD3 标签字段映射

#### win32_player/zxtune_wrapper.cpp
- 添加 `getFileCreationDate()` 静态函数
- 添加 `loadedFilename_` 和 `fileCreationDate_` 成员变量
- 在 `loadFile()` 中获取并保存文件创建日期
- 在 `startVGMRecording()` 中使用文件日期作为后备
- 在 `reset()` 中清空日期信息

## 用户价值

### 1. 完整的元数据
每个VGM文件都包含：
- ✅ 曲目信息（标题、作者）
- ✅ 来源标识（ZXTune）
- ✅ 系统识别（自动判断）
- ✅ **时间追溯（发行日期）** ← 新增
- ✅ 转换者标识（Denjhang）
- ✅ 版本追踪（notes字段）

### 2. 自动化
- **自动提取**: PT3内置日期优先
- **智能后备**: 文件创建日期作为后备
- **无需手动输入**: 完全自动化

### 3. 标准化
- **统一格式**: YYYY-MM-DD
- **兼容性**: 符合VGM 1.51规范
- **可读性**: 标准日期格式，易于解析

## VGM文件十六进制验证

### 完整的GD3标签（She-Stole-My-Cat.pt3）

```
Offset  Data                                             String
------  -----------------------------------------------  ----------------
+0x00   47 64 33 20                                      "Gd3 "
+0x04   00 01 00 00                                      Version 1.00
+0x08   [length]                                         GD3 length

+0x0C   73 00 68 00 65 00 20 00 73 00 74 00 6f 00       "she stole my cat
        6c 00 65 00 20 00 6d 00 79 00 20 00 63 00        4 smfx cracktro"
        61 00 74 00 20 00 34 00 20 00 73 00 6d 00
        66 00 78 00 20 00 63 00 72 00 61 00 63 00
        6b 00 74 00 72 00 6f 00 00 00

        00 00                                            (empty JP track)

        5a 00 58 00 54 00 75 00 6e 00 65 00 00 00       "ZXTune"

        00 00                                            (empty JP game)

        5a 00 58 00 20 00 53 00 70 00 65 00 63 00       "ZX Spectrum"
        74 00 72 00 75 00 6d 00 00 00

        00 00                                            (empty JP system)

        70 00 61 00 74 00 6f 00 72 00 20 00 2e 00       "pator .xm --> ym
        78 00 6d 00 20 00 2d 00 2d 00 3e 00 20 00        mono 2k25"
        79 00 6d 00 20 00 6d 00 6f 00 6e 00 6f 00
        20 00 32 00 6b 00 32 00 35 00 00 00

        00 00                                            (empty JP author)

        32 00 30 00 32 00 36 00 2d 00 30 00 31 00       "2026-01-18"  ← 文件创建日期
        2d 00 31 00 38 00 00 00

        44 00 65 00 6e 00 6a 00 68 00 61 00 6e 00       "Denjhang"
        67 00 00 00

        6c 00 69 00 62 00 7a 00 78 00 74 00 75 00       "libzxtune vgm mod
        6e 00 65 00 20 00 76 00 67 00 6d 00 20 00        by Claude &
        6d 00 6f 00 64 00 20 00 62 00 79 00 20 00        Denjhang 20260118"
        43 00 6c 00 61 00 75 00 64 00 65 00 20 00
        26 00 20 00 44 00 65 00 6e 00 6a 00 68 00
        61 00 6e 00 67 00 20 00 32 00 30 00 32 00
        36 00 30 00 31 00 31 00 38 00 00 00
```

## 总结

所有用户请求的GD3标签更新已全部完成：

✅ **Game name**: "ZXTune"
✅ **System**: 自动判断（ZX Spectrum/SAM Coupe）
✅ **Author**: PT3文件内作者信息
✅ **Converter**: "Denjhang"
✅ **Release date**: PT3内置日期 或 **文件创建日期（自动获取）** ← 最新完成
✅ **Notes**: "libzxtune vgm mod by Claude & Denjhang 20260118"

所有VGM文件现在都包含完整、准确的元数据信息！
