#!/bin/bash
# 批量转换 ZX Spectrum 音乐文件到 VGM 格式
# 支持格式: PT3, PTS, STC, ASC, PSC, SQT, AY 等

set -e

SOURCE_DIR="zxart-202601"
OUTPUT_DIR="vgm-output"
CONVERTER="win32_player/build/bin/test_vgm_simple.exe"
DURATION=300  # 每个文件录制300秒（5分钟）

# 颜色定义
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# 日志文件
LOG_FILE="conversion_log_$(date +%Y%m%d_%H%M%S).txt"
SUCCESS_LOG="conversion_success.txt"
FAILED_LOG="conversion_failed.txt"

# 统计变量
TOTAL=0
SUCCESS=0
FAILED=0
SKIPPED=0

echo "========================================" | tee -a "$LOG_FILE"
echo "ZX Spectrum 音乐文件批量转换工具" | tee -a "$LOG_FILE"
echo "源目录: $SOURCE_DIR" | tee -a "$LOG_FILE"
echo "输出目录: $OUTPUT_DIR" | tee -a "$LOG_FILE"
echo "录制时长: ${DURATION}秒" | tee -a "$LOG_FILE"
echo "开始时间: $(date)" | tee -a "$LOG_FILE"
echo "========================================" | tee -a "$LOG_FILE"

# 检查转换器是否存在
if [ ! -f "$CONVERTER" ]; then
    echo -e "${RED}错误: 转换器不存在: $CONVERTER${NC}" | tee -a "$LOG_FILE"
    exit 1
fi

# 创建输出目录
mkdir -p "$OUTPUT_DIR"

# 清空之前的日志
> "$SUCCESS_LOG"
> "$FAILED_LOG"

# 查找所有支持的音乐文件
echo "" | tee -a "$LOG_FILE"
echo "正在扫描音乐文件..." | tee -a "$LOG_FILE"

# 使用数组存储所有文件
# 支持的 ZX Spectrum 音乐格式
# ProTracker: PT2, PT3, PTS
# SoundTracker: STC, STP
# ASC Sound Master: ASC, PSC
# Global Tracker: GTR
# AY/YM: AY, VTX, YM, PSG
# Various: SQT, FTC, TFC, CHI, DMM, DST, MT3, MTC, TS, TXT
mapfile -t FILES < <(find "$SOURCE_DIR" -type f \( \
    -iname "*.pt2" -o -iname "*.pt3" -o -iname "*.pts" \
    -o -iname "*.stc" -o -iname "*.stp" -o -iname "*.asc" \
    -o -iname "*.psc" -o -iname "*.sqt" -o -iname "*.ay" \
    -o -iname "*.vtx" -o -iname "*.ym" -o -iname "*.ftc" \
    -o -iname "*.tfc" -o -iname "*.gtr" -o -iname "*.psg" \
    -o -iname "*.chi" -o -iname "*.dmm" -o -iname "*.dst" \
    -o -iname "*.txt" -o -iname "*.fls" -o -iname "*.cop" \
    -o -iname "*.pdt" -o -iname "*.ts" -o -iname "*.mt3" \
    -o -iname "*.mtc" -o -iname "*.mct" \
\) | sort)

TOTAL=${#FILES[@]}
echo "找到 $TOTAL 个音乐文件" | tee -a "$LOG_FILE"
echo "" | tee -a "$LOG_FILE"

# 转换每个文件
CURRENT=0
for INPUT_FILE in "${FILES[@]}"; do
    CURRENT=$((CURRENT + 1))

    # 计算相对路径
    REL_PATH="${INPUT_FILE#$SOURCE_DIR/}"
    REL_DIR=$(dirname "$REL_PATH")
    FILENAME=$(basename "$INPUT_FILE")
    FILENAME_NO_EXT="${FILENAME%.*}"

    # 创建输出目录结构
    OUTPUT_SUBDIR="$OUTPUT_DIR/$REL_DIR"
    mkdir -p "$OUTPUT_SUBDIR"

    # 输出文件名
    OUTPUT_FILE="$OUTPUT_SUBDIR/${FILENAME_NO_EXT}.vgm"

    # 显示进度
    PERCENT=$((CURRENT * 100 / TOTAL))
    echo -ne "\r[${CURRENT}/${TOTAL}] (${PERCENT}%) 转换中: $REL_PATH"

    # 如果输出文件已存在，跳过
    if [ -f "$OUTPUT_FILE" ]; then
        echo -e "\n${YELLOW}  ⊳ 已存在，跳过${NC}" | tee -a "$LOG_FILE"
        SKIPPED=$((SKIPPED + 1))
        continue
    fi

    # 转换文件
    if "$CONVERTER" "$INPUT_FILE" "$DURATION" "$OUTPUT_FILE" > /dev/null 2>&1; then
        SUCCESS=$((SUCCESS + 1))
        echo -e "\n${GREEN}  ✓ 成功${NC}" | tee -a "$LOG_FILE"
        echo "$INPUT_FILE -> $OUTPUT_FILE" >> "$SUCCESS_LOG"
    else
        FAILED=$((FAILED + 1))
        echo -e "\n${RED}  ✗ 失败${NC}" | tee -a "$LOG_FILE"
        echo "$INPUT_FILE" >> "$FAILED_LOG"
        # 删除失败的输出文件（如果存在）
        [ -f "$OUTPUT_FILE" ] && rm -f "$OUTPUT_FILE"
    fi
done

echo "" | tee -a "$LOG_FILE"
echo "" | tee -a "$LOG_FILE"
echo "========================================" | tee -a "$LOG_FILE"
echo "转换完成！" | tee -a "$LOG_FILE"
echo "----------------------------------------" | tee -a "$LOG_FILE"
echo "总文件数: $TOTAL" | tee -a "$LOG_FILE"
echo -e "${GREEN}成功转换: $SUCCESS${NC}" | tee -a "$LOG_FILE"
echo -e "${RED}转换失败: $FAILED${NC}" | tee -a "$LOG_FILE"
echo -e "${YELLOW}已存在跳过: $SKIPPED${NC}" | tee -a "$LOG_FILE"
echo "完成时间: $(date)" | tee -a "$LOG_FILE"
echo "========================================" | tee -a "$LOG_FILE"
echo "" | tee -a "$LOG_FILE"
echo "详细日志: $LOG_FILE" | tee -a "$LOG_FILE"
echo "成功列表: $SUCCESS_LOG" | tee -a "$LOG_FILE"
echo "失败列表: $FAILED_LOG" | tee -a "$LOG_FILE"

exit 0
