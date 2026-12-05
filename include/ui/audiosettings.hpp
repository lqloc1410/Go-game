#pragma once

struct audioSettings {
    // AI-assisted: see AI178
    bool  bgmOn = true;
    float bgmVolume = 40.f;
    float sfxVolume = 70.f;
    int   bgmTheme = 0;// 0 zen, 1 sumi-e, 2 lofi
    int   sfxTheme = 0;
    bool  sfxPlace = true, sfxCapture = true, sfxError = true, sfxScore = true;
};

constexpr int kAudioThemeCount = 3;

inline int clampAudioTheme(int i) { 
    return i < 0 ? 0 : (i >= kAudioThemeCount ? kAudioThemeCount - 1 : i); 
}
inline const char* audioThemeName(int i) { 
    static const char* n[] = {"Zen", "Sumi-e", "Lofi"}; 
    return n[clampAudioTheme(i)]; 
}
// folders under assets/themes/
inline const char* audioThemeFolder(int i) { 
    static const char* f[] = {"zen", "sumie", "dark"};  
    return f[clampAudioTheme(i)]; 
}