#pragma once
#include <string>
#include "ui/audiosettings.hpp"

struct userPrefs {
    int boardLook = 0; // 0 zen, 1 sumi-e, 2 dark
    audioSettings audio;

    void reset() { *this = userPrefs{}; }
    void load(const std::string& path = "prefs.cfg");
    void save(const std::string& path = "prefs.cfg") const;
};