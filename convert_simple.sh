#!/bin/bash
# 批量转换 ZX Spectrum 音乐文件到 VGM 格式

SOURCE_DIR="zxart-202601"
OUTPUT_DIR="vgm-output"
CONVERTER="win32_player/build/bin/test_vgm_simple.exe"
DURATION=300

# 日志文件
LOG_FILE="conversion_log.txt"
SUCCESS_LOG="conversion_success.txt"
FAILED_LOG="conversion_failed.txt"

echo "========================================"
echo "ZX Spectrum 音乐批量转换工具"
echo "源目录: $SOURCE_DIR"
echo "输出目录: $OUTPUT_DIR"
echo "========================================"

# 检查转换器
if [ ! -f "$CONVERTER" ]; then
    echo "错误: 转换器不存在: $CONVERTER"
    exit 1
fi

# 创建输出目录
mkdir -p "$OUTPUT_DIR"

# 清空日志
> "$SUCCESS_LOG"
> "$FAILED_LOG"
> "$LOG_FILE"

# 统计变量
TOTAL=0
SUCCESS=0
FAILED=0
SKIPPED=0

echo ""
echo "正在扫描文件..."

# 查找并处理每个文件
while IFS= read -r INPUT_FILE; do
    TOTAL=$((TOTAL + 1))

    # 计算相对路径
    REL_PATH="${INPUT_FILE#$SOURCE_DIR/}"
    REL_DIR=$(dirname "$REL_PATH")
    FILENAME=$(basename "$INPUT_FILE")
    FILENAME_NO_EXT="${FILENAME%.*}"

    # 创建输出目录
    OUTPUT_SUBDIR="$OUTPUT_DIR/$REL_DIR"
    mkdir -p "$OUTPUT_SUBDIR"

    # 输出文件
    OUTPUT_FILE="$OUTPUT_SUBDIR/${FILENAME_NO_EXT}.vgm"

    # 显示进度
    if [ $((TOTAL % 10)) -eq 0 ]; then
        echo "已处理: $TOTAL 个文件 (成功: $SUCCESS, 失败: $FAILED, 跳过: $SKIPPED)"
    fi

    # 跳过已存在的文件
    if [ -f "$OUTPUT_FILE" ]; then
        SKIPPED=$((SKIPPED + 1))
        continue
    fi

    # 转换
    if "$CONVERTER" "$INPUT_FILE" "$DURATION" "$OUTPUT_FILE" > /dev/null 2>&1; then
        SUCCESS=$((SUCCESS + 1))
        echo "$INPUT_FILE -> $OUTPUT_FILE" >> "$SUCCESS_LOG"
    else
        FAILED=$((FAILED + 1))
        echo "$INPUT_FILE" >> "$FAILED_LOG"
        [ -f "$OUTPUT_FILE" ] && rm -f "$OUTPUT_FILE"
    fi

done < <(find "$SOURCE_DIR" -type f \( \
    -iname "*.pt2" -o -iname "*.pt3" -o -iname "*.pts" \
    -o -iname "*.stc" -o -iname "*.stp" -o -iname "*.asc" \
    -o -iname "*.psc" -o -iname "*.sqt" -o -iname "*.ay" \
    -o -iname "*.vtx" -o -iname "*.ym" -o -iname "*.gtr" \
    -o -iname "*.psg" -o -iname "*.ts" \
\) | sort)

echo ""
echo "========================================"
echo "转换完成！"
echo "----------------------------------------"
echo "总文件数: $TOTAL"
echo "成功转换: $SUCCESS"
echo "转换失败: $FAILED"
echo "已存在跳过: $SKIPPED"
echo "========================================"
echo ""
echo "成功列表: $SUCCESS_LOG"
echo "失败列表: $FAILED_LOG"
