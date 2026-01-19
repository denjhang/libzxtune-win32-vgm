/**
 * 简单的VGM录制测试程序
 */

#include "zxtune_wrapper.h"
#include <iostream>
#include <thread>
#include <chrono>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "用法: " << argv[0] << " <music_file> [duration_seconds] [output.vgm]" << std::endl;
        return 1;
    }

    std::string inputFile = argv[1];
    int durationSeconds = (argc > 2) ? std::stoi(argv[2]) : 3;
    std::string outputFile = (argc > 3) ? argv[3] : "output.vgm";

    std::cout << "=== VGM录制测试 ===" << std::endl;
    std::cout << "输入: " << inputFile << std::endl;
    std::cout << "录制时长: " << durationSeconds << "秒" << std::endl;
    std::cout << "输出: " << outputFile << std::endl << std::endl;

    ZXTuneWin32Wrapper player;

    if (!player.loadFile(inputFile)) {
        std::cerr << "加载失败" << std::endl;
        return 1;
    }

    std::cout << "标题: " << player.getTitle() << std::endl;
    std::cout << "格式: " << player.getFormat() << std::endl << std::endl;

    // 使用静默模式（快速录制，不输出音频）
    if (!player.startVGMRecording(outputFile, true)) {
        std::cerr << "VGM录制启动失败" << std::endl;
        return 1;
    }

    const int SAMPLE_RATE = 44100;
    const int TOTAL_SAMPLES = SAMPLE_RATE * durationSeconds * 2;  // 立体声
    std::vector<int16_t> buffer(8192);
    int rendered = 0;

    std::cout << "开始渲染..." << std::endl;
    while (rendered < TOTAL_SAMPLES) {
        int toRender = std::min((int)buffer.size(), TOTAL_SAMPLES - rendered);
        int n = player.renderSamples(buffer.data(), toRender);
        if (n == 0) break;
        rendered += n;

        if (rendered % (SAMPLE_RATE * 2) == 0) {
            std::cout << "." << std::flush;
        }
    }

    std::cout << std::endl << "渲染完成: " << rendered / 2 << " 样本" << std::endl;
    std::cout << "保存VGM..." << std::endl;

    player.stopVGMRecording();

    std::cout << "完成！" << std::endl;
    return 0;
}
