#pragma once
#include "ui/stonestyle.hpp"

#include "GameParser.hpp" // AI-assisted: see AI156

enum class gameMode { PvP, PvAI };
//enum class Difficulty { Easy, Medium, Hard };

enum class ruleSet { Chinese, Japanese, AGA };
enum class boardTheme { zen, sumie, dark };   // placeholder themes

inline float defaultKomi(ruleSet r) {
    switch (r) {
        case ruleSet::Japanese: return 6.5f;
        case ruleSet::Chinese: return 7.5f;
        case ruleSet::AGA: return 7.5f;
    }
    return 7.5f;
}

struct gameCfg {
    // AI-assisted: see AI49, AI173
    gameMode mode = gameMode::PvP;
    Difficulty difficulty = Difficulty::Easy;
    int boardSize = 9;
    int handicap = 0;
    float komi = 7.5f; //default: Chinese rule set

    // Settings
    bool bgmOn = true;
    bool sfxOn = true;
    boardTheme theme = boardTheme::zen;
    stoneStyle stones = stoneStyle::classic;
    ruleSet rules = ruleSet::Chinese;

    void setRuleSet(ruleSet r) {
        rules = r;
        komi = defaultKomi(r);
    }

    void resetSettings() {
        bgmOn = true;
        sfxOn = true;
        theme = boardTheme::zen;
        stones = stoneStyle::classic;
        rules = ruleSet::Chinese;
        komi = 7.5f;
    }
};