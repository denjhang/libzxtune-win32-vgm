#!/bin/bash
# 监控VGM转换进度

while true; do
    clear
    echo "==================================="
    echo "     VGM转换进度监控"
    echo "==================================="
    echo ""

    # 统计已转换的文件
    CONVERTED=$(find vgm-output -name "*.vgm" -type f ! -path "*/test/*" 2>/dev/null | wc -l)

    # 估计总数
    TOTAL=3039

    # 计算百分比
    PERCENT=$((CONVERTED * 100 / TOTAL))

    echo "已转换: $CONVERTED / $TOTAL ($PERCENT%)"
    echo ""

    # 显示最近转换的文件
    echo "最近转换的10个文件:"
    find vgm-output -name "*.vgm" -type f ! -path "*/test/*" -printf '%T@ %p\n' 2>/dev/null | \
        sort -rn | head -10 | cut -d' ' -f2- | sed 's|vgm-output/||'

    echo ""
    echo "按 Ctrl+C 退出监控"
    echo ""
    echo "==================================="

    sleep 10
done
