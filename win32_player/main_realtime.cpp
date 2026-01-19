/**
 * @file main_realtime.cpp
 * @brief 交互式实时音乐播放器
 *
 * 使用方法: zxtune_realtime.exe <music_file> [sample_rate]
 */

#include <iostream>
#include <string>
#include <cctype>
#include <conio.h>
#include <windows.h>
#include "realtime_player.h"

void printUsage(const char* programName) {
    std::cout << "ZXTune Win32 实时播放器" << std::endl;
    std::cout << "用法: " << programName << " <音乐文件> [采样率]" << std::endl;
    std::cout << std::endl;
    std::cout << "参数:" << std::endl;
    std::cout << "  音乐文件  - 支持的音乐文件 (PT3, AY, MOD等)" << std::endl;
    std::cout << "  采样率    - 可选，默认44100Hz" << std::endl;
    std::cout << std::endl;
    std::cout << "播放控制:" << std::endl;
    std::cout << "  空格键    - 暂停/继续" << std::endl;
    std::cout << "  +/-       - 增加/减少音量" << std::endl;
    std::cout << "  Q/ESC     - 退出" << std::endl;
    std::cout << std::endl;
}

void printStatus(const RealtimePlayer& player) {
    int currentPos = player.getCurrentPositionMs() / 1000;
    int duration = player.getDurationMs() / 1000;
    int volume = player.getVolume();

    std::cout << "\r[";
    if (player.isPaused()) {
        std::cout << "暂停";
    } else if (player.isPlaying()) {
        std::cout << "播放";
    } else {
        std::cout << "停止";
    }
    std::cout << "] " << currentPos << "s / " << duration << "s";
    std::cout << " | 音量: " << volume << "%  ";
    std::cout.flush();
}

int main(int argc, char* argv[]) {
    // 设置控制台UTF-8输出
    SetConsoleOutputCP(CP_UTF8);

    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string inputFile = argv[1];
    int sampleRate = 44100;

    if (argc >= 3) {
        sampleRate = std::atoi(argv[2]);
        if (sampleRate <= 0) {
            std::cerr << "错误: 无效的采样率" << std::endl;
            return 1;
        }
    }

    // 创建播放器
    RealtimePlayer player;
    player.setSampleRate(sampleRate);

    // 加载文件
    if (!player.loadFile(inputFile)) {
        std::cerr << "错误: 无法加载文件" << std::endl;
        return 1;
    }

    std::cout << "\n采样率: " << sampleRate << " Hz" << std::endl;
    std::cout << "\n按任意键开始播放..." << std::endl;
    std::cin.get();

    // 开始播放
    if (!player.play()) {
        std::cerr << "错误: 无法开始播放" << std::endl;
        return 1;
    }

    std::cout << "\n播放控制: 空格=暂停/继续, +/-=音量, Q/ESC=退出\n" << std::endl;

    // 主循环
    bool running = true;
    bool showStatus = true;

    while (running && player.isLoaded()) {
        // 显示状态
        if (showStatus) {
            printStatus(player);
        }

        // 检查播放是否结束
        if (!player.isPlaying() && !player.isPaused()) {
            break;
        }

        // 检查键盘输入（非阻塞）
        if (_kbhit()) {
            int ch = _getch();

            switch (ch) {
                case ' ':  // 空格 - 暂停/继续
                    if (player.isPaused()) {
                        player.resume();
                    } else if (player.isPlaying()) {
                        player.pause();
                    }
                    break;

                case '+':  // 增加音量
                case '=':
                    player.setVolume(player.getVolume() + 5);
                    std::cout << "\n音量: " << player.getVolume() << "%" << std::endl;
                    break;

                case '-':  // 减少音量
                case '_':
                    player.setVolume(player.getVolume() - 5);
                    std::cout << "\n音量: " << player.getVolume() << "%" << std::endl;
                    break;

                case 'q':  // 退出
                case 'Q':
                case 27:   // ESC
                    running = false;
                    break;

                case 's':  // 显示信息
                case 'S':
                    std::cout << "\n\n=== 音乐信息 ===" << std::endl;
                    std::cout << "标题: " << player.getTitle() << std::endl;
                    std::cout << "作者: " << player.getAuthor() << std::endl;
                    std::cout << "格式: " << player.getFormat() << std::endl;
                    std::cout << "时长: " << (player.getDurationMs() / 1000) << " 秒" << std::endl;
                    std::cout << std::endl;
                    break;
            }
        }

        Sleep(100);  // 更新间隔100ms
    }

    // 停止播放
    std::cout << "\n\n正在停止播放..." << std::endl;
    player.stop();

    std::cout << "感谢使用 ZXTune Win32 播放器！" << std::endl;
    return 0;
}
