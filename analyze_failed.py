#!/usr/bin/env python3
"""分析转换失败的文件"""

import os
from pathlib import Path

SOURCE_DIR = "zxart-202601"
OUTPUT_DIR = "vgm-output"
EXTENSIONS = ['.pt2', '.pt3', '.pts', '.stc', '.stp', '.asc', '.psc', '.sqt',
              '.ay', '.vtx', '.ym', '.gtr', '.psg', '.ts']

# 查找所有源文件
source_files = []
for root, dirs, filenames in os.walk(SOURCE_DIR):
    for filename in filenames:
        if Path(filename).suffix.lower() in EXTENSIONS:
            source_files.append(os.path.join(root, filename))

# 检查哪些文件没有对应的VGM
missing = []
for src_file in source_files:
    rel_path = os.path.relpath(src_file, SOURCE_DIR)
    rel_dir = os.path.dirname(rel_path)
    filename_no_ext = os.path.splitext(os.path.basename(src_file))[0]
    vgm_file = os.path.join(OUTPUT_DIR, rel_dir, filename_no_ext + '.vgm')

    if not os.path.exists(vgm_file):
        size = os.path.getsize(src_file)
        missing.append((src_file, size))

# 写入文件（ASCII安全）
with open('failed_analysis.txt', 'w', encoding='ascii', errors='replace') as f:
    f.write(f"Total failed: {len(missing)}\n\n")
    for src_file, size in missing:
        f.write(f"File: {src_file}\n")
        f.write(f"Size: {size} bytes\n")
        if size < 100:
            f.write(f"  -> Likely corrupted or placeholder (file too small)\n")
        f.write("\n")

print(f"Analysis saved to: failed_analysis.txt")
print(f"Total failed files: {len(missing)}")
