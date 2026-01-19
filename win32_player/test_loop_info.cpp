/**
 * Test program to check loop frame information
 */

#include "zxtune_wrapper.h"
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " <music_file>" << std::endl;
        return 1;
    }

    std::string filename = argv[1];

    // Create wrapper
    ZXTuneWin32Wrapper player;

    // Load file
    if (!player.loadFile(filename)) {
        std::cerr << "Failed to load file: " << filename << std::endl;
        return 1;
    }

    std::cout << "=== Module Information ===" << std::endl;
    std::cout << "Title: " << player.getTitle() << std::endl;
    std::cout << "Author: " << player.getAuthor() << std::endl;
    std::cout << "Format: " << player.getFormat() << std::endl;
    std::cout << "Duration: " << player.getDurationMs() / 1000 << " seconds" << std::endl;

    return 0;
}
