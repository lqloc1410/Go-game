#pragma once
#include <SFML/Audio.hpp>
#include <string>
#include "ui/audiosettings.hpp"

class Audio {
    // AI-assisted: see AI37, AI115, AI142
    public:
        void apply(const audioSettings& s);
        void update(float dt);
        void playStone();
        void playCapture();
        void playError();
        void playScore(); //endgame
    private:
        enum { kPlace, kCapture, kError, kScore, kSfxCount };
        struct Sfx { 
            sf::SoundBuffer buf; 
            sf::Sound snd; 
            bool ok = false;
        };
        void loadSfxTheme(int index);
        void applyVolumes();
        void play(int which, bool enabled, float pitch);
        void startMusic(const std::string& path);

        sf::Music bgm;
        Sfx sfx_[kSfxCount];
        audioSettings cur_;
        int sfxTheme_ = -1, bgmTheme_ = -1;

        enum class state { None, Out, In };
        state musicState = state::None;
        float musicFade = 0.f;
        std::string pendingMusic, currentMusic;
};