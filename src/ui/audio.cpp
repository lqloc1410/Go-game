#include <iostream>
#include <algorithm>
#include <random>
#include <ui/audio.hpp>
#include <iostream>
#include <filesystem>

// AI-assisted: see AI57
#if defined(_WIN32) && defined(_UCRT)
#include <stdio.h>
extern "C" {
    static FILE* __cdecl ucrt_iob_func(void) {
        static FILE files[3];
        files[0] = *stdin;
        files[1] = *stdout;
        files[2] = *stderr;
        return files;
    }
    void* __imp___iob_func = (void*)&ucrt_iob_func;
}
#endif

namespace fs = std::filesystem;

namespace {
    //assets/themes/folder/file
    std::string resolve(const std::string& folder, const std::string& file) {
            // AI-assisted: see AI178
            const std::string mine = "assets/themes/" + folder + "/" + file;
            if (fs::exists(mine)) return mine;
            const std::string zen = "assets/themes/zen/" + file;
            if (fs::exists(zen)) {
                std::cerr << "[audio] " << mine << " not found, using the Zen one\n";
                return zen;
            }
            std::cerr << "[audio] " << file << " not found (that sound stays silent)\n";
            return "";
        }
}

void Audio::apply(const audioSettings& s) {
    // AI-assisted: see AI141, AI178
    cur_ = s;
    if (s.sfxTheme != sfxTheme_) loadSfxTheme(s.sfxTheme);

    if (s.bgmTheme != bgmTheme_) {
        bgmTheme_ = s.bgmTheme;
        const std::string path = resolve(audioThemeFolder(s.bgmTheme), "bgm.ogg");
        if (currentMusic.empty() && musicState == state::None) {
            bgm.setVolume(cur_.bgmVolume);
            startMusic(path);                                       
        } else if (path != currentMusic) {
            pendingMusic = path;             
            musicState = state::Out;
            musicFade = 0.f;
        }
    }

    applyVolumes();
    if (cur_.bgmOn) {
        if (bgm.getStatus() != sf::SoundSource::Playing && !currentMusic.empty() && musicState != state::Out) bgm.play();
    } else {
        bgm.pause();
    }
}

void  Audio::loadSfxTheme(int index) {
    // AI-assisted: see AI45, AI178
    sfxTheme_ = index;
    const std::string folder = audioThemeFolder(index);
    static const char* files[kSfxCount] = {"stone.wav", "capture.wav", "error.wav", "endgame.wav"};
    for (int i = 0; i < kSfxCount; ++i) {
        Sfx& s = sfx_[i];
        s.snd.stop();
        const std::string path = resolve(folder, files[i]);
        s.ok = !path.empty() && s.buf.loadFromFile(path);
        if (s.ok) s.snd.setBuffer(s.buf);
    }
    applyVolumes();
}


void Audio::startMusic(const std::string& path) {
    // AI-assisted: see AI45, AI178
    if (path.empty()) {
        bgm.stop();
        currentMusic.clear();
        return;
    }
    if (!bgm.openFromFile(path)) { 
        std::cerr << "Could not open background music: " << path << "\n"; 
        currentMusic.clear(); 
        return; 
    }
    bgm.setLoop(true);
    currentMusic = path;
    if (cur_.bgmOn) bgm.play();
}

void Audio::applyVolumes() {
    // AI-assisted: see AI178
    for (Sfx& s : sfx_) s.snd.setVolume(cur_.sfxVolume);
    if (musicState == state::None) bgm.setVolume(cur_.bgmVolume);
}

void Audio::update(float dt) {
    // AI-assisted: see AI141, AI178
    if (musicState == state::None) return;
    constexpr float kmusicState = 0.35f;
    musicFade += dt;
    const float k = std::min(musicFade / kmusicState, 1.f);
    if (musicState == state::Out) {
        bgm.setVolume(cur_.bgmVolume * (1.f - k));
        if (k >= 1.f) { startMusic(pendingMusic); bgm.setVolume(0.f); musicState = state::In; musicFade = 0.f; }
    } else {
        bgm.setVolume(cur_.bgmVolume * k);
        if (k >= 1.f) musicState = state::None;
    }
}

void Audio::play(int which, bool enabled, float pitch) {
    // AI-assisted: see AI45, AI178
    Sfx& s = sfx_[which];
    if (!enabled || !s.ok) return;
    s.snd.setPitch(pitch);
    s.snd.play();
}

void Audio::playStone() { 
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> pitch(0.94f, 1.06f);
    play(kPlace, cur_.sfxPlace, pitch(rng));
}
void Audio::playCapture() { play(kCapture, cur_.sfxCapture, 1.f);  }
void Audio::playError() { play(kError, cur_.sfxError, 1.f); };
void Audio::playScore() { play(kScore, cur_.sfxScore, 1.f); }
