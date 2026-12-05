#pragma once
#include <filesystem>
#include <fstream>
#include <string>

enum class stoneStyle { classic = 0, glass = 1, cartoon = 2 }; // AI-assisted: see AI173
constexpr int kStoneStyleCount = 3;

inline const char* stoneStyleName(stoneStyle s) {
    // AI-assisted: see AI173
    switch (s) {
        case stoneStyle::classic: return "Classic";
        case stoneStyle::glass: return "Glass";
        case stoneStyle::cartoon: return "Cartoon";
    }
    return "Classic";
}

static std::filesystem::path defaultStoneTypeConfigPath() {
    // AI-assisted: see AI163, AI173
    #ifdef GO_PROJECT_ROOT
        std::filesystem::path root(GO_PROJECT_ROOT);
        if (std::filesystem::exists(root)) {
            return root / "data" / "stone.cfg"; 
        }
    #endif
        return std::filesystem::path("data") / "stone.cfg";
    }

inline stoneStyle loadStoneStyle(const std::string& path = "") {
    // AI-assisted: see AI173
    std::filesystem::path target = path.empty() ? defaultStoneTypeConfigPath() : std::filesystem::path(path);
    std::ifstream in(target);
    int v = 0;
    if (in >> v && v >= 0 && v < kStoneStyleCount) return static_cast<stoneStyle>(v);
    return stoneStyle::classic;
}
inline void saveStoneStyle(stoneStyle s, const std::string& path = "") {
    // AI-assisted: see AI173
    std::filesystem::path target = path.empty() ? defaultStoneTypeConfigPath() : std::filesystem::path(path);
    if (target.has_parent_path()) {
        std::filesystem::create_directories(target.parent_path());
    }
    std::ofstream(target) << static_cast<int>(s) << "\n";
}