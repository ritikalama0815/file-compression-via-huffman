#include "huffman.h"

#include <iostream>
#include <fstream>
#include <iomanip>

namespace {

uint64_t fileSize(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return 0;
    return static_cast<uint64_t>(f.tellg());
}

void printUsage(const char* prog) {
    std::cerr << "Usage:\n"
              << "  " << prog << " c <input> <output.huf>   Compress\n"
              << "  " << prog << " d <input.huf> <output>   Decompress\n";
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 4) {
        printUsage(argv[0]);
        return 1;
    }

    std::string mode = argv[1];
    std::string inputPath = argv[2];
    std::string outputPath = argv[3];

    Huffman huffman;

    try {
        if (mode == "c") {
            huffman.compress(inputPath, outputPath);

            uint64_t before = fileSize(inputPath);
            uint64_t after = fileSize(outputPath);
            std::cout << "Compressed: " << before << " bytes -> " << after << " bytes";
            if (before > 0) {
                double ratio = 100.0 * (1.0 - static_cast<double>(after) / before);
                std::cout << " (" << std::fixed << std::setprecision(1) << ratio
                          << "% smaller)";
            }
            std::cout << "\n";
        } else if (mode == "d") {
            huffman.decompress(inputPath, outputPath);
            std::cout << "Decompressed: " << outputPath << " ("
                       << fileSize(outputPath) << " bytes)\n";
        } else {
            printUsage(argv[0]);
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
