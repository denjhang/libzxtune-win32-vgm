/**
 * VGM输出测试程序
 * 测试从PT3文件录制VGM
 */

#include "zxtune_wrapper.h"
#include <iostream>
#include <fstream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "用法: " << argv[0] << " <music_file> [output.vgm]" << std::endl;
        std::cout << "示例: " << argv[0] << " Mizerna-Cicha.pt3 output.vgm" << std::endl;
        return 1;
    }

    std::string inputFile = argv[1];
    std::string outputFile = argc > 2 ? argv[2] : "output.vgm";

    std::cout << "=== ZXTune VGM录制测试 ===" << std::endl;
    std::cout << "输入文件: " << inputFile << std::endl;
    std::cout << "输出文件: " << outputFile << std::endl;

    // 创建包装器
    ZXTuneWin32Wrapper player;

    // 加载文件
    std::cout << "\n加载文件..." << std::endl;
    if (!player.loadFile(inputFile)) {
        std::cerr << "错误：无法加载文件 " << inputFile << std::endl;
        return 1;
    }

    std::cout << "成功加载！" << std::endl;
    std::cout << "标题: " << player.getTitle() << std::endl;
    std::cout << "作者: " << player.getAuthor() << std::endl;
    std::cout << "格式: " << player.getFormat() << std::endl;
    std::cout << "时长: " << player.getDurationMs() / 1000 << "秒" << std::endl;

    // 启动VGM录制
    std::cout << "\n启动VGM录制..." << std::endl;
    if (!player.startVGMRecording(outputFile)) {
        std::cerr << "错误：无法启动VGM录制" << std::endl;
        std::cerr << "提示：只有AYM模块（大多数ZX Spectrum格式）支持VGM录制" << std::endl;
        return 1;
    }

    std::cout << "VGM录制已开始" << std::endl;

    // 渲染5秒音乐（或整首，取较小值）
    const int SAMPLE_RATE = 44100;
    const int MAX_SECONDS = 5;
    const int MAX_SAMPLES = SAMPLE_RATE * MAX_SECONDS * 2;  // 立体声
    const int DURATION_MS = player.getDurationMs();
    const int RENDER_MS = std::min(MAX_SECONDS * 1000, DURATION_MS);
    const int TOTAL_SAMPLES = (RENDER_MS * SAMPLE_RATE / 1000) * 2;

    std::cout << "\n开始渲染音频（录制VGM）..." << std::endl;
    std::cout << "渲染时长: " << RENDER_MS / 1000.0 << "秒" << std::endl;

    std::vector<int16_t> buffer(8192);
    int totalRendered = 0;
    int progressPercent = 0;

    while (totalRendered < TOTAL_SAMPLES) {
        int toRender = std::min((int)buffer.size(), TOTAL_SAMPLES - totalRendered);
        int rendered = player.renderSamples(buffer.data(), toRender);

        if (rendered == 0) {
            std::cout << "\n播放结束（循环完成或遇到错误）" << std::endl;
            break;
        }

        totalRendered += rendered;

        // 显示进度
        int newPercent = (totalRendered * 100) / TOTAL_SAMPLES;
        if (newPercent != progressPercent && newPercent % 10 == 0) {
            progressPercent = newPercent;
            std::cout << "进度: " << progressPercent << "%" << std::endl;
        }
    }

    std::cout << "\n渲染完成！总共渲染了 " << totalRendered / 2 << " 个样本" << std::endl;

    // 停止VGM录制并保存
    std::cout << "\n停止VGM录制并保存..." << std::endl;
    player.stopVGMRecording();

    // 验证VGM文件是否生成
    std::ifstream vgmFile(outputFile, std::ios::binary | std::ios::ate);
    if (vgmFile.is_open()) {
        auto size = vgmFile.tellg();
        vgmFile.close();

        std::cout << "\n=== 成功！ ===" << std::endl;
        std::cout << "VGM文件已生成: " << outputFile << std::endl;
        std::cout << "文件大小: " << size << " 字节" << std::endl;
        std::cout << "\n可以使用VGM播放器播放该文件，例如：" << std::endl;
        std::cout << "  - VGMPlay: https://github.com/vgmrips/vgmplay" << std::endl;
        std::cout << "  - Foobar2000 + vgm plugin" << std::endl;

        return 0;
    } else {
        std::cerr << "\n错误：VGM文件未生成" << std::endl;
        return 1;
    }
}
