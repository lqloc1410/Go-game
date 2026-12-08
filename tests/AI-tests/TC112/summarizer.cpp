#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

// Reads a text file and normalizes UTF-16 LE/BE and UTF-8 BOM encodings to narrow text.
bool readTextFile(const std::string& filename, std::string& out) {
    std::ifstream inp(filename, std::ios::binary);
    if (!inp.is_open()) {
        return false;
    }

    std::vector<unsigned char> bytes(
        (std::istreambuf_iterator<char>(inp)),
        std::istreambuf_iterator<char>());

    out.clear();
    if (bytes.size() >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        out.reserve((bytes.size() - 2) / 2);
        for (std::size_t i = 2; i + 1 < bytes.size(); i += 2) {
            out.push_back(bytes[i + 1] == 0 ? static_cast<char>(bytes[i]) : ' ');
        }
    } else if (bytes.size() >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF) {
        out.reserve((bytes.size() - 2) / 2);
        for (std::size_t i = 2; i + 1 < bytes.size(); i += 2) {
            out.push_back(bytes[i] == 0 ? static_cast<char>(bytes[i + 1]) : ' ');
        }
    } else if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        out.assign(bytes.begin() + 3, bytes.end());
    } else {
        out.assign(bytes.begin(), bytes.end());
    }

    return true;
}

// Reads timing samples from a file and prints the average for the given mode.
void summarize(const std::string& modeName, const std::string& filename) {
    std::string content;
    if (!readTextFile(filename, content)) {
        std::cerr << "Cannot open file: " << filename << '\n';
        return;
    }

    std::istringstream iss(content);
    double total_time = 0.0;
    int no_samples = 0;
    double sample = 0.0;

    while (iss >> sample) {
        total_time += sample;
        ++no_samples;
    }

    if (no_samples == 0) {
        std::cout << modeName << " mode avg time (0 samples): N/A\n";
        return;
    }

    std::cout << std::fixed << std::setprecision(5)
              << modeName << " mode avg time (" << no_samples << " samples): "
              << (total_time / no_samples) << '\n';
}

int main() {
    summarize("Hard", "hard.txt");
    summarize("Medium", "medium.txt");
    return 0;
}
