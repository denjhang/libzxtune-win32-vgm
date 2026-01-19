/**
 * 简单的WinMM测试程序
 * 测试waveOut API是否正常工作
 */

#include <windows.h>
#include <mmsystem.h>
#include <iostream>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

int main() {
    std::cout << "WinMM waveOut 测试" << std::endl;

    // 生成1秒的440Hz正弦波
    const int SAMPLE_RATE = 44100;
    const int DURATION = 1; // 1秒
    const int SAMPLES = SAMPLE_RATE * DURATION;
    const double FREQUENCY = 440.0; // A4音

    std::vector<int16_t> buffer(SAMPLES * 2); // 立体声

    for (int i = 0; i < SAMPLES; i++) {
        double t = static_cast<double>(i) / SAMPLE_RATE;
        int16_t sample = static_cast<int16_t>(sin(2.0 * 3.14159 * FREQUENCY * t) * 16000);
        buffer[i * 2] = sample;     // 左声道
        buffer[i * 2 + 1] = sample; // 右声道
    }

    // 设置WAV格式
    WAVEFORMATEX wfx;
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = SAMPLE_RATE;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = wfx.nChannels * wfx.wBitsPerSample / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
    wfx.cbSize = 0;

    // 打开设备
    HWAVEOUT hWaveOut;
    MMRESULT result = waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL);
    if (result != MMSYSERR_NOERROR) {
        std::cerr << "无法打开音频设备, 错误码: " << result << std::endl;
        return 1;
    }
    std::cout << "音频设备已打开" << std::endl;

    // 准备缓冲区
    WAVEHDR header;
    memset(&header, 0, sizeof(WAVEHDR));
    header.lpData = (LPSTR)buffer.data();
    header.dwBufferLength = SAMPLES * 2 * sizeof(int16_t);
    header.dwFlags = 0;

    result = waveOutPrepareHeader(hWaveOut, &header, sizeof(WAVEHDR));
    if (result != MMSYSERR_NOERROR) {
        std::cerr << "无法准备缓冲区, 错误码: " << result << std::endl;
        waveOutClose(hWaveOut);
        return 1;
    }
    std::cout << "缓冲区已准备, flags=0x" << std::hex << header.dwFlags << std::dec << std::endl;

    // 写入数据
    result = waveOutWrite(hWaveOut, &header, sizeof(WAVEHDR));
    if (result != MMSYSERR_NOERROR) {
        std::cerr << "无法写入数据, 错误码: " << result << std::endl;
        waveOutUnprepareHeader(hWaveOut, &header, sizeof(WAVEHDR));
        waveOutClose(hWaveOut);
        return 1;
    }
    std::cout << "数据已写入, flags=0x" << std::hex << header.dwFlags << std::dec << std::endl;

    // 等待播放完成
    std::cout << "等待播放完成 (应该听到440Hz音调)..." << std::endl;
    int timeout = 200; // 2秒超时
    while ((header.dwFlags & WHDR_DONE) == 0 && timeout > 0) {
        Sleep(10);
        timeout--;
        if (timeout % 50 == 0) {
            std::cout << "等待中... flags=0x" << std::hex << header.dwFlags << std::dec << std::endl;
        }
    }

    if (header.dwFlags & WHDR_DONE) {
        std::cout << "播放完成！" << std::endl;
    } else {
        std::cout << "超时！缓冲区未标记为完成, 最终 flags=0x" << std::hex
                  << header.dwFlags << std::dec << std::endl;
    }

    // 清理
    waveOutUnprepareHeader(hWaveOut, &header, sizeof(WAVEHDR));
    waveOutClose(hWaveOut);

    std::cout << "\n提示: 如果在MSYS2 bash下运行此程序，WinMM可能无法正常工作。" << std::endl;
    std::cout << "请在 Windows cmd 或 PowerShell 中运行以获得最佳结果。" << std::endl;

    return 0;
}
