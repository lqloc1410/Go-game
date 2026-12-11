#pragma once
#include <string>
#include <vector>
#include <SFML/Graphics.hpp>
#include "ui/button.hpp"
#include "ui/fonts.hpp"
#include "ui/menu.hpp"    
#include "ui/prefs.hpp"
#include "ui/slider.hpp"

class settingsView {
    // AI-assisted: see AI142
public:
    enum class preview { None, Place, Capture, Error, Score };

    settingsView(const Fonts& fonts, gameCfg& cfg, userPrefs& prefs);

    void refresh();
    void handleEvent(const sf::Event& e, sf::Vector2f mouse);
    void update(sf::Vector2f mouse);
    void draw(sf::RenderWindow& w);

    bool takeChanged() { 
        bool v = changed_; 
        changed_ = false; 
        return v; 
    } 
    bool takeBack() { 
        bool v = backReq_; 
        backReq_ = false; 
        return v; }
    preview takePreview() { 
        preview v = preview_; 
        preview_ = preview::None; 
        return v; 
    } // which sample sound to play

private:
    enum class Tab { Display, Sound, Game };
    enum Row { RTheme, RBoard, RStone,                                       // Display tab
               RBgmOn, RBgmVol, RBgmTheme, RSfxVol, RSfxTheme,               // Sound tab
               RPlace, RCapture, RError, RScore,
               RRule,                                                        // Game tab
               RowCount };

    static Tab tabOf(Row r);
    static int slotOf(Row r);
    static float yOf(int slot) { return 240.f + 48.f * slot; }
    static bool isSlider(Row r) { return r == RBgmVol || r == RSfxVol; }

    std::string labelOf(Row r) const;
    void click(Row r);
    void refreshLabels();

    const Fonts& fonts_;
    gameCfg& cfg_;
    userPrefs& prefs_;
    std::vector<button> tabBtn_, rowBtn_;
    slider bgmSlider_, sfxSlider_;
    button resetBtn_, backBtn_;
    Tab tab_ = Tab::Display;
    bool changed_ = false, backReq_ = false;
    preview preview_ = preview::None;
};