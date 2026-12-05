#pragma once
#include <string>
#include <vector>

namespace savestore {
    // AI-assisted: see AI174, AI176
    std::string savesDir();
    std::string defaultName(int boardSize);
    std::string uniquePath(int boardSize);
    std::string latestPath();
    std::string fileName(const std::string& path);
    std::string withExtension(const std::string& path); //add ".sgf" when missing
    void addRecent(const std::string& path);

    struct info {
        std::string path, name, when, folder;
        int boardSize = 0;
        int moves = 0;
        bool vsAI = false;
        std::string difficulty;
        std::string result;
        bool valid = false;
        bool external = false; //outside data/saves, come from the recent list
        long long stamp = 0;
    };
    std::vector<info> list();
}