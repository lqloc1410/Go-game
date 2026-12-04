#include "ui/prefs.hpp"
#include <algorithm>
#include <fstream>

void userPrefs::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return; //default = zen
    auto flag = [&](bool& v) { 
        int x = 1; 
        in >> x; 
        v = (x != 0); 
    };

    std::string key;
    while (in >> key) {
        if (key == "boardLook") in >> boardLook;
        else if (key == "bgmOn") flag(audio.bgmOn);
        else if (key == "bgmVolume") in >> audio.bgmVolume;
        else if (key == "sfxVolume") in >> audio.sfxVolume;
        else if (key == "bgmTheme") in >> audio.bgmTheme;
        else if (key == "sfxTheme") in >> audio.sfxTheme;
        else if (key == "sfxPlace") flag(audio.sfxPlace);
        else if (key == "sfxCapture") flag(audio.sfxCapture);
        else if (key == "sfxError") flag(audio.sfxError);
        else if (key == "sfxScore") flag(audio.sfxScore);
        else { std::string rest; std::getline(in, rest); }
    }
    boardLook = std::clamp(boardLook, 0, 2);
    audio.bgmTheme = clampAudioTheme(audio.bgmTheme);
    audio.sfxTheme = clampAudioTheme(audio.sfxTheme);
    audio.bgmVolume = std::clamp(audio.bgmVolume, 0.f, 100.f);
    audio.sfxVolume = std::clamp(audio.sfxVolume, 0.f, 100.f);
}

void userPrefs::save(const std::string& path) const {
    std::ofstream out(path);
    out << "boardLook " << boardLook << "\n"
        << "bgmOn " << audio.bgmOn << "\n"
        << "bgmVolume " << audio.bgmVolume << "\n"
        << "sfxVolume " << audio.sfxVolume << "\n"
        << "bgmTheme " << audio.bgmTheme << "\n"
        << "sfxTheme " << audio.sfxTheme << "\n"
        << "sfxPlace " << audio.sfxPlace << "\n"
        << "sfxCapture " << audio.sfxCapture << "\n"
        << "sfxError " << audio.sfxError << "\n"
        << "sfxScore " << audio.sfxScore << "\n";
}