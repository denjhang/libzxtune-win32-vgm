#!/usr/bin/env python3
"""批量转换 ZX Spectrum 音乐文件到 VGM 格式 - 健壮版本"""

import os
import subprocess
import sys
from pathlib import Path

# 配置
SOURCE_DIR = "zxart-202601"
OUTPUT_DIR = "vgm-output"
CONVERTER = "win32_player/build/bin/test_vgm_simple.exe"
DURATION = 300  # 秒

# 支持的文件扩展名
EXTENSIONS = [
    '.pt2', '.pt3', '.pts',
    '.stc', '.stp', '.asc', '.psc',
    '.sqt', '.ay', '.vtx', '.ym',
    '.gtr', '.psg', '.ts'
]

def find_music_files(source_dir):
    """查找所有支持的音乐文件"""
    files = []
    for root, dirs, filenames in os.walk(source_dir):
        for filename in filenames:
            if Path(filename).suffix.lower() in EXTENSIONS:
                files.append(os.path.join(root, filename))
    return sorted(files)

def convert_file(input_file, output_file, converter, duration):
    """转换单个文件 - 不捕获输出以避免编码错误"""
    try:
        # 创建输出目录
        os.makedirs(os.path.dirname(output_file), exist_ok=True)

        # 使用绝对路径
        abs_converter = os.path.abspath(converter)
        abs_input = os.path.abspath(input_file)
        abs_output = os.path.abspath(output_file)

        # 运行转换器 - 输出到 DEVNULL 避免编码问题
        result = subprocess.run(
            [abs_converter, abs_input, str(duration), abs_output],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            timeout=duration + 60
        )

        # 检查输出文件是否存在且有内容
        if os.path.exists(abs_output) and os.path.getsize(abs_output) > 0:
            return True
        else:
            return False
    except Exception:
        return False

def main():
    print("========================================")
    print("ZX Spectrum 音乐批量转换工具")
    print(f"源目录: {SOURCE_DIR}")
    print(f"输出目录: {OUTPUT_DIR}")
    print(f"录制时长: {DURATION}秒")
    print("========================================")

    # 检查转换器
    if not os.path.exists(CONVERTER):
        print(f"错误: 转换器不存在: {CONVERTER}")
        return 1

    # 查找文件
    print("\n正在扫描文件...")
    files = find_music_files(SOURCE_DIR)
    total = len(files)
    print(f"找到 {total} 个音乐文件\n")

    # 统计
    success = 0
    failed = 0
    skipped = 0

    # 转换每个文件
    for i, input_file in enumerate(files, 1):
        # 计算相对路径
        rel_path = os.path.relpath(input_file, SOURCE_DIR)
        rel_dir = os.path.dirname(rel_path)
        filename = os.path.basename(input_file)
        filename_no_ext = os.path.splitext(filename)[0]

        # 输出文件路径
        output_file = os.path.join(OUTPUT_DIR, rel_dir, filename_no_ext + '.vgm')

        # 显示进度（每10个文件显示一次）
        if i % 10 == 0 or i == 1:
            percent = i * 100 // total
            print(f"[{i}/{total}] ({percent}%) - 成功:{success} 失败:{failed} 跳过:{skipped}")

        # 跳过已存在的文件
        if os.path.exists(output_file) and os.path.getsize(output_file) > 0:
            skipped += 1
            continue

        # 转换
        if convert_file(input_file, output_file, CONVERTER, DURATION):
            success += 1
        else:
            failed += 1
            # 删除失败的输出文件
            if os.path.exists(output_file):
                try:
                    os.remove(output_file)
                except:
                    pass

    # 显示结果
    print("\n========================================")
    print("转换完成！")
    print("----------------------------------------")
    print(f"总文件数: {total}")
    print(f"成功转换: {success}")
    print(f"转换失败: {failed}")
    print(f"已存在跳过: {skipped}")
    print("========================================")

    return 0

if __name__ == '__main__':
    sys.exit(main())
