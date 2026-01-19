/**
 * @file main_realtime_v2.cpp
 * @brief 实时播放器前端 - 支持多音频API（WinMM和DirectSound）
 */

#include "realtime_player_v2.h"
#include <iostream>
#include <string>
#include <conio.h>
#include <windows.h>

void printUsage(const char* programName) {
    std::cout << "用法: " << programName << " [选项] <音乐文件>" << std::endl;
    std::cout << std::endl;
    std::cout << "选项:" << std::endl;
    std::cout << "  --api=<api>         选择音频API (winmm 或 dsound，默认: dsound)" << std::endl;
    std::cout << "  --record-vgm=<file> 录制VGM文件（仅支持AYM模块）" << std::endl;
    std::cout << "  --silent            静默模式 - 不输出音频，快速录制VGM" << std::endl;
    std::cout << "  --duration=<seconds> 播放指定秒数后自动退出（用于VGM录制）" << std::endl;
    std::cout << "  --help              显示此帮助信息" << std::endl;
    std::cout << std::endl;
    std::cout << "支持的音频API:" << std::endl;
    std::cout << "  winmm      - Windows Multimedia API (延迟: ~1000ms)" << std::endl;
    std::cout << "  dsound     - DirectSound API (延迟: ~200ms)" << std::endl;
    std::cout << std::endl;
    std::cout << "VGM录制:" << std::endl;
    std::cout << "  VGM (Video Game Music) 是精确记录芯片寄存器操作的格式" << std::endl;
    std::cout << "  只有AYM模块（大多数ZX Spectrum格式）支持VGM录制" << std::endl;
    std::cout << "  包含GD3标签（标题、作者等元数据）和循环点信息" << std::endl;
    std::cout << std::endl;
    std::cout << "  正常录制: " << programName << " --record-vgm=output.vgm music.pt3" << std::endl;
    std::cout << "  快速录制: " << programName << " --record-vgm=output.vgm --silent --duration=180 music.pt3" << std::endl;
    std::cout << std::endl;
    std::cout << "交互控制:" << std::endl;
    std::cout << "  空格键     - 暂停/继续播放" << std::endl;
    std::cout << "  +/-        - 增加/减少音量" << std::endl;
    std::cout << "  S          - 显示详细信息" << std::endl;
    std::cout << "  R          - 开始/停止VGM录制（如果支持）" << std::endl;
    std::cout << "  Q/ESC      - 退出播放" << std::endl;
    std::cout << std::endl;
    std::cout << "支持的音乐格式:" << std::endl;
    std::cout << "  PT3, STC, AY, YM, VTX, PSG, SQT, STP, ASC, STR, PSC" << std::endl;
    std::cout << "  以及更多格式 (30+种芯片音乐格式)" << std::endl;
}

void printStatus(const RealtimePlayerV2& player) {
    int current = player.getCurrentPositionMs() / 1000;
    int duration = player.getDurationMs() / 1000;
    int volume = player.getVolume();

    const char* statusText = player.isPlaying() ? "播放" : (player.isPaused() ? "暂停" : "停止");

    std::cout << "\r[" << statusText << "] "
              << current << "s / " << duration << "s | "
              << "音量: " << volume << "%"
              << "      ";  // 清除行尾
    std::cout.flush();
}

void printDetailedInfo(const RealtimePlayerV2& player) {
    std::cout << std::endl << std::endl;
    std::cout << "=====================================" << std::endl;
    std::cout << "标题: " << player.getTitle() << std::endl;
    std::cout << "作者: " << player.getAuthor() << std::endl;
    std::cout << "格式: " << player.getFormat() << std::endl;
    std::cout << "时长: " << (player.getDurationMs() / 1000) << " 秒" << std::endl;
    std::cout << "音频API: " << player.getAudioAPIName() << std::endl;
    std::cout << "延迟: " << player.getLatencyMs() << " ms" << std::endl;
    std::cout << "=====================================" << std::endl;
    std::cout << std::endl;
}

int main(int argc, char* argv[]) {
    // Windows控制台UTF-8支持
    SetConsoleOutputCP(CP_UTF8);

    // 解析命令行参数
    std::string filename;
    std::string vgmFilename;
    int autoDurationSeconds = 0;  // 0 = 不自动退出
    bool silentMode = false;      // 静默模式（快速录制VGM，不输出音频）
    AudioAPI selectedAPI = AudioAPI::DirectSound;  // 默认使用DirectSound

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg.find("--api=") == 0) {
            std::string apiName = arg.substr(6);
            if (apiName == "winmm") {
                selectedAPI = AudioAPI::WinMM;
            } else if (apiName == "dsound") {
                selectedAPI = AudioAPI::DirectSound;
            } else {
                std::cerr << "错误: 未知的音频API: " << apiName << std::endl;
                std::cerr << "支持的API: winmm, dsound" << std::endl;
                return 1;
            }
        } else if (arg.find("--record-vgm=") == 0) {
            vgmFilename = arg.substr(13);
            if (vgmFilename.empty()) {
                std::cerr << "错误: 未指定VGM输出文件名" << std::endl;
                return 1;
            }
        } else if (arg == "--silent") {
            silentMode = true;
        } else if (arg.find("--duration=") == 0) {
            try {
                autoDurationSeconds = std::stoi(arg.substr(11));
                if (autoDurationSeconds <= 0) {
                    std::cerr << "错误: 时长必须为正数" << std::endl;
                    return 1;
                }
            } catch (...) {
                std::cerr << "错误: 无效的时长值" << std::endl;
                return 1;
            }
        } else if (arg[0] == '-') {
            std::cerr << "错误: 未知选项: " << arg << std::endl;
            printUsage(argv[0]);
            return 1;
        } else {
            filename = arg;
        }
    }

    // 检查是否提供了文件名
    if (filename.empty()) {
        std::cerr << "错误: 未指定音乐文件" << std::endl;
        std::cout << std::endl;
        printUsage(argv[0]);
        return 1;
    }

    // 创建播放器（使用选择的API）
    RealtimePlayerV2 player(selectedAPI);

    // 加载音乐文件
    if (!player.loadFile(filename)) {
        std::cerr << "错误: 无法加载文件: " << filename << std::endl;
        return 1;
    }

    std::cout << std::endl;
    std::cout << "使用音频API: " << player.getAudioAPIName() << std::endl;
    std::cout << "预计延迟: " << player.getLatencyMs() << " ms" << std::endl;
    std::cout << std::endl;

    // 启动VGM录制（如果指定）
    bool isRecording = false;
    if (!vgmFilename.empty()) {
        if (player.startVGMRecording(vgmFilename, silentMode)) {
            isRecording = true;
            if (silentMode) {
                std::cout << "VGM录制已启动（静默模式 - 快速录制）: " << vgmFilename << std::endl;
            } else {
                std::cout << "VGM录制已启动: " << vgmFilename << std::endl;
            }
        } else {
            std::cout << "警告: 无法启动VGM录制（可能不支持此格式）" << std::endl;
        }
    }

    // 静默模式：跳过音频播放，直接快速渲染用于VGM录制
    if (silentMode && isRecording) {
        std::cout << "开始快速录制VGM（无音频输出）..." << std::endl;
        std::cout << std::endl;

        // 计算需要渲染的样本数
        const int SAMPLE_RATE = 44100;
        int durationSeconds = autoDurationSeconds > 0 ? autoDurationSeconds : (player.getDurationMs() / 1000);
        int totalSamples = SAMPLE_RATE * durationSeconds * 2;  // 立体声

        std::cout << "录制时长: " << durationSeconds << " 秒" << std::endl;
        std::cout << std::endl;

        std::vector<int16_t> buffer(8192);
        int totalRendered = 0;
        int lastPercent = 0;

        DWORD startTime = GetTickCount();

        while (totalRendered < totalSamples) {
            int toRender = std::min((int)buffer.size(), totalSamples - totalRendered);
            int rendered = player.renderSamplesDirect(buffer.data(), toRender);

            if (rendered == 0) {
                std::cout << std::endl << "播放结束（循环完成或遇到错误）" << std::endl;
                break;
            }

            totalRendered += rendered;

            // 显示进度
            int percent = (totalRendered * 100) / totalSamples;
            if (percent != lastPercent && percent % 5 == 0) {
                lastPercent = percent;
                std::cout << "\r进度: " << percent << "%";
                std::cout.flush();
            }
        }

        DWORD elapsedMs = GetTickCount() - startTime;
        std::cout << std::endl << std::endl;
        std::cout << "录制完成！" << std::endl;
        std::cout << "实际录制时长: " << (totalRendered / 2 / SAMPLE_RATE) << " 秒" << std::endl;
        std::cout << "录制耗时: " << (elapsedMs / 1000.0) << " 秒" << std::endl;

        // 停止VGM录制并保存
        player.stopVGMRecording();
        std::cout << std::endl << "VGM文件已保存: " << vgmFilename << std::endl;
        std::cout << "感谢使用！" << std::endl;
        return 0;
    }

    // 开始播放（正常模式）
    if (!player.play()) {
        std::cerr << "错误: 无法开始播放" << std::endl;
        return 1;
    }

    // 启动VGM录制（如果指定且非静默模式）
    if (!vgmFilename.empty() && !silentMode && !isRecording) {
        if (player.startVGMRecording(vgmFilename, false)) {
            isRecording = true;
            std::cout << "VGM录制已启动: " << vgmFilename << std::endl;
        } else {
            std::cout << "警告: 无法启动VGM录制（可能不支持此格式）" << std::endl;
        }
    }

    std::cout << "开始播放..." << std::endl;
    std::cout << std::endl;
    std::cout << "控制键:" << std::endl;
    std::cout << "  空格 - 暂停/继续 | +/- - 音量 | S - 详细信息";
    if (!vgmFilename.empty()) {
        std::cout << " | R - 开始/停止VGM录制";
    }
    std::cout << " | Q/ESC - 退出" << std::endl;
    std::cout << std::endl;

    // 主循环
    bool quit = false;
    DWORD startTime = GetTickCount();  // 记录开始时间（用于自动退出）

    while (!quit && player.isLoaded()) {
        // 检查是否到达自动退出时间
        if (autoDurationSeconds > 0) {
            DWORD elapsedMs = GetTickCount() - startTime;
            if (elapsedMs >= (DWORD)(autoDurationSeconds * 1000)) {
                std::cout << std::endl << std::endl << "到达指定时长 (" << autoDurationSeconds << "秒)，自动退出..." << std::endl;
                quit = true;
                break;
            }
        }

        // 更新状态显示
        printStatus(player);

        // 检查按键
        if (_kbhit()) {
            int ch = _getch();

            // 处理特殊键（如方向键）
            if (ch == 0 || ch == 224) {
                ch = _getch();  // 读取第二个字节
                continue;
            }

            switch (ch) {
                case ' ':  // 空格 - 暂停/继续
                    if (player.isPaused()) {
                        player.resume();
                    } else {
                        player.pause();
                    }
                    break;

                case '+':  // 增加音量
                case '=':
                    player.setVolume(player.getVolume() + 5);
                    break;

                case '-':  // 减少音量
                case '_':
                    player.setVolume(player.getVolume() - 5);
                    break;

                case 's':  // 显示详细信息
                case 'S':
                    printDetailedInfo(player);
                    break;

                case 'r':  // 开始/停止VGM录制
                case 'R':
                    if (!vgmFilename.empty()) {
                        if (isRecording) {
                            player.stopVGMRecording();
                            isRecording = false;
                            std::cout << std::endl << "VGM录制已停止并保存" << std::endl;
                        } else {
                            if (player.startVGMRecording(vgmFilename)) {
                                isRecording = true;
                                std::cout << std::endl << "VGM录制已开始" << std::endl;
                            } else {
                                std::cout << std::endl << "无法启动VGM录制" << std::endl;
                            }
                        }
                    }
                    break;

                case 'q':  // 退出
                case 'Q':
                case 27:   // ESC
                    quit = true;
                    break;
            }
        }

        // 如果播放完成，退出
        if (!player.isPlaying() && !player.isPaused()) {
            Sleep(100);  // 等待一下，确保播放真的结束了
            if (!player.isPlaying() && !player.isPaused()) {
                break;
            }
        }

        Sleep(50);  // 短暂休眠，避免CPU占用过高
    }

    // 停止播放
    player.stop();

    // 停止VGM录制（如果正在录制）
    if (isRecording) {
        std::cout << std::endl << "停止VGM录制并保存..." << std::endl;
        player.stopVGMRecording();
    }

    std::cout << std::endl << std::endl;
    std::cout << "感谢使用！" << std::endl;

    return 0;
}
