#pragma once
#include <string>
#include <vector>

namespace savestore {
    std::string savesDir();
    std::string autosavePath(); //used by Resume
    std::string defaultName(int boardSize);
    std::string fileName(const std::string& path);
    std::string withExtension(const std::string& path); //add ".sgf" when missing

    struct info {
        std::string path, name, when;
        int boardSize = 0;
        int moves = 0;
        bool vsAI = false;
        std::string difficulty;
        std::string result;
        bool valid = false;
        long long stamp = 0;
    };
    std::vector<info> list();
}