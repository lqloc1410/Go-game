#pragma once
#include <fstream>
#include <string>

enum class stoneStyle { classic = 0, glass = 1, cartoon = 2 };
constexpr int kStoneStyleCount = 3;

inline const char* stoneStyleName(stoneStyle s) {
    switch (s) {
        case stoneStyle::classic: return "Classic";
        case stoneStyle::glass: return "Glass";
        case stoneStyle::cartoon: return "Cartoon";
    }
    return "Classic";
}

inline stoneStyle loadStoneStyle(const std::string& path = "stone.cfg") {
    std::ifstream in(path);
    int v = 0;
    if (in >> v && v >= 0 && v < kStoneStyleCount) return static_cast<stoneStyle>(v);
    return stoneStyle::classic;
}
inline void saveStoneStyle(stoneStyle s, const std::string& path = "stone.cfg") {
    std::ofstream(path) << static_cast<int>(s) << "\n";
}