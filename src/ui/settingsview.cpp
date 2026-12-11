#include "ui/settingsview.hpp"
#include <algorithm>
#include <cmath>
#include "ui/render.hpp"
#include "ui/stonestyle.hpp"
#include "ui/theme.hpp"

namespace {

sf::ConvexShape roundedRect(sf::Vector2f size, float radius, int pts = 12) {
    sf::ConvexShape shape(4 * pts);
    const float pi = 3.14159265f;
    const sf::Vector2f centers[4] = {{size.x - radius, radius}, {size.x - radius, size.y - radius},
                                     {radius, size.y - radius}, {radius, radius}};
    const float start[4] = {-90.f, 0.f, 90.f, 180.f};
    int idx = 0;
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < pts; ++i) {
            float a = (start[k] + 90.f * i / (pts - 1)) * pi / 180.f;
            shape.setPoint(idx++, {centers[k].x + radius * std::cos(a), centers[k].y + radius * std::sin(a)});
        }
    return shape;
}

void putText(sf::RenderWindow& w, const sf::Font& font, const std::string& s, float x, float y,
             unsigned size, sf::Color c, bool right) {
    sf::Text t(s, font, size);
    sf::FloatRect b = t.getLocalBounds();
    t.setOrigin(right ? b.left + b.width : 0.f, b.top + b.height / 2.f);
    t.setPosition(x, y);
    t.setFillColor(c);
    w.draw(t);
}

const char* ruleLabel(ruleSet r) {
    switch (r) {
        case ruleSet::Japanese: return "Japanese (Experimental)";
        case ruleSet::Chinese: return "Chinese";
        case ruleSet::AGA: return "AGA (Experimental)";
    }
    return "Chinese";
}

const char* kThemeNames[3] = {"Zen", "Sumi-e", "Dark mode"};

}

settingsView::Tab settingsView::tabOf(Row r) {
    if (r <= RStone) return Tab::Display;
    if (r <= RScore) return Tab::Sound;
    return Tab::Game;
}
int settingsView::slotOf(Row r) {
    if (r <= RStone) return r - RTheme;
    if (r <= RScore) return r - RBgmOn;
    return 0;
}

settingsView::settingsView(const Fonts& fonts, gameCfg& cfg, userPrefs& prefs)
    : fonts_(fonts), cfg_(cfg), prefs_(prefs),
      bgmSlider_({640.f, yOf(1)}, 230.f, prefs.audio.bgmVolume),
      sfxSlider_({640.f, yOf(3)}, 230.f, prefs.audio.sfxVolume),
      resetBtn_("Reset all", {575.f - 120.f, 680.f}, {220.f, 44.f}, fonts.body),
      backBtn_("Back", {575.f + 120.f, 680.f}, {220.f, 44.f}, fonts.body) {
    // AI-assisted: see AI142
    const sf::Font& f = fonts.body;
    const char* tabNames[3] = {"Display", "Sound", "Game"};
    for (int t = 0; t < 3; ++t)
        tabBtn_.emplace_back(tabNames[t], sf::Vector2f(575.f + (t - 1) * 190.f, 180.f), sf::Vector2f(176.f, 40.f), f);
    for (int r = 0; r < RowCount; ++r)
        rowBtn_.emplace_back("", sf::Vector2f(575.f, yOf(slotOf(static_cast<Row>(r)))), sf::Vector2f(480.f, 42.f), f);
    refreshLabels();
}

std::string settingsView::labelOf(Row r) const {
    auto onOff = [](bool b) { return b ? "ON" : "OFF"; };
    const audioSettings& a = prefs_.audio;
    switch (r) {
        case RTheme:    return std::string("Theme: ") + kThemeNames[static_cast<int>(cfg_.theme)];
        case RBoard:    return std::string("Board background: ") + kThemeNames[prefs_.boardLook];
        case RStone:    return std::string("Stone style: ") + stoneStyleName(cfg_.stones);
        case RBgmOn:    return std::string("Background music: ") + onOff(a.bgmOn);
        case RBgmTheme: return std::string("Music theme: ") + audioThemeName(a.bgmTheme);
        case RSfxTheme: return std::string("Effects theme: ") + audioThemeName(a.sfxTheme);
        case RPlace:    return std::string("Place sound: ") + onOff(a.sfxPlace);
        case RCapture:  return std::string("Capture sound: ") + onOff(a.sfxCapture);
        case RError:    return std::string("Error sound: ") + onOff(a.sfxError);
        case RScore:    return std::string("End-game scoring sound: ") + onOff(a.sfxScore);
        case RRule:     return std::string("Rule set: ") + ruleLabel(cfg_.rules);
        default:        return "";
    }
}

void settingsView::refreshLabels() {
    for (int r = 0; r < RowCount; ++r)
        if (!isSlider(static_cast<Row>(r))) rowBtn_[r].setLabel(labelOf(static_cast<Row>(r)));
}

void settingsView::refresh() {
    bgmSlider_.setValue(prefs_.audio.bgmVolume);
    sfxSlider_.setValue(prefs_.audio.sfxVolume);
    refreshLabels();
}

void settingsView::click(Row r) {
    // AI-assisted: see AI142
    audioSettings& a = prefs_.audio;
    switch (r) {
        case RTheme:
            cfg_.theme = static_cast<boardTheme>((static_cast<int>(cfg_.theme) + 1) % 3);
            a.bgmTheme = a.sfxTheme = static_cast<int>(cfg_.theme);     // music and effects follow the theme (they can be changed afterwards)
            preview_ = preview::Place;
            break;
        case RBoard:    prefs_.boardLook = (prefs_.boardLook + 1) % 3; break;                     // independent of the theme
        case RStone:    cfg_.stones = static_cast<stoneStyle>((static_cast<int>(cfg_.stones) + 1) % kStoneStyleCount); break;
        case RBgmOn:    a.bgmOn = !a.bgmOn; break;
        case RBgmTheme: a.bgmTheme = (a.bgmTheme + 1) % kAudioThemeCount; break;
        case RSfxTheme: a.sfxTheme = (a.sfxTheme + 1) % kAudioThemeCount; preview_ = preview::Place; break;
        case RPlace:    a.sfxPlace   = !a.sfxPlace;   if (a.sfxPlace)   preview_ = preview::Place;   break;
        case RCapture:  a.sfxCapture = !a.sfxCapture; if (a.sfxCapture) preview_ = preview::Capture; break;
        case RError:    a.sfxError   = !a.sfxError;   if (a.sfxError)   preview_ = preview::Error;   break;
        case RScore:    a.sfxScore   = !a.sfxScore;   if (a.sfxScore)   preview_ = preview::Score;   break;
        case RRule:     cfg_.setRuleSet(static_cast<ruleSet>((static_cast<int>(cfg_.rules) + 1) % 3)); break;
        default: return;
    }
    changed_ = true;
    refreshLabels();
}

void settingsView::handleEvent(const sf::Event& e, sf::Vector2f mouse) {
    // AI-assisted: see AI142
    if (e.type == sf::Event::KeyPressed && e.key.code == sf::Keyboard::Escape) { backReq_ = true; return; }

    if (tab_ == Tab::Sound) {
        if (bgmSlider_.handleEvent(e, mouse)) { prefs_.audio.bgmVolume = bgmSlider_.value(); changed_ = true; }
        if (sfxSlider_.handleEvent(e, mouse)) { prefs_.audio.sfxVolume = sfxSlider_.value(); changed_ = true; }
        if (sfxSlider_.takeReleased()) preview_ = preview::Place;
        bgmSlider_.takeReleased();
    }

    if (e.type != sf::Event::MouseButtonPressed || e.mouseButton.button != sf::Mouse::Left) return;

    for (int t = 0; t < 3; ++t)
        if (tabBtn_[t].contains(mouse)) { tab_ = static_cast<Tab>(t); return; }
    if (backBtn_.contains(mouse)) { backReq_ = true; return; }
    if (resetBtn_.contains(mouse)) {
        cfg_.resetSettings();
        prefs_.reset();
        refresh();
        changed_ = true;
        return;
    }
    for (int r = 0; r < RowCount; ++r) {
        const Row row = static_cast<Row>(r);
        if (tabOf(row) != tab_ || isSlider(row)) continue;
        if (rowBtn_[r].contains(mouse)) { click(row); return; }
    }
}

void settingsView::update(sf::Vector2f mouse) {
    for (auto& b : tabBtn_) b.setHover(b.contains(mouse));
    for (int r = 0; r < RowCount; ++r) {
        const Row row = static_cast<Row>(r);
        rowBtn_[r].setHover(tabOf(row) == tab_ && !isSlider(row) && rowBtn_[r].contains(mouse));
    }
    resetBtn_.setHover(resetBtn_.contains(mouse));
    backBtn_.setHover(backBtn_.contains(mouse));
    bgmSlider_.update();
    sfxSlider_.update();
}

void settingsView::draw(sf::RenderWindow& w) {
    // AI-assisted: see AI142
    const theme& th = themeManager::instance().current();
    const sf::Color muted = mixColor(th.hudPanel, th.textPrimary, 0.6f);

    sf::RectangleShape dim(sf::Vector2f(w.getView().getSize()));
    dim.setFillColor(sf::Color(0, 0, 0, 140));
    w.draw(dim);

    const sf::Vector2f boxSize(640.f, 640.f);
    sf::ConvexShape box = roundedRect(boxSize, 24.f);
    box.setOrigin(boxSize.x / 2.f, boxSize.y / 2.f);
    box.setPosition(575.f, 405.f);
    box.setFillColor(withAlpha(th.hudPanel, 250));
    box.setOutlineThickness(3.f);
    box.setOutlineColor(th.accent);
    w.draw(box);

    textCentered(w, "SETTINGS", fonts_.title_bold, 38, {575.f, 125.f}, th.accent);

    for (int t = 0; t < 3; ++t) {
        tabBtn_[t].draw(w);
        if (static_cast<int>(tab_) == t) {                               // underline of the active tab
            sf::RectangleShape u(sf::Vector2f(160.f, 4.f));
            u.setPosition(575.f + (t - 1) * 190.f - 80.f, 180.f + 24.f);
            u.setFillColor(th.accent);
            w.draw(u);
        }
    }

    auto sliderRow = [&](Row r, const char* label, const slider& s, float value) {
        const float y = yOf(slotOf(r));
        sf::RectangleShape bg(sf::Vector2f(480.f, 42.f));
        bg.setOrigin(240.f, 21.f);
        bg.setPosition(575.f, y);
        bg.setFillColor(th.hudPanel);
        bg.setOutlineThickness(2.f);
        bg.setOutlineColor(mixColor(th.hudPanel, th.textPrimary, 0.35f));
        w.draw(bg);
        putText(w, fonts_.body, label, 345.f, y, 20, th.textPrimary, false);
        s.draw(w);
        putText(w, fonts_.body, std::to_string(static_cast<int>(value + 0.5f)), 805.f, y, 20, th.textPrimary, true);
    };

    for (int r = 0; r < RowCount; ++r) {
        const Row row = static_cast<Row>(r);
        if (tabOf(row) != tab_) continue;
        if (row == RBgmVol)      sliderRow(row, "Music volume",   bgmSlider_, prefs_.audio.bgmVolume);
        else if (row == RSfxVol) sliderRow(row, "Effects volume", sfxSlider_, prefs_.audio.sfxVolume);
        else                     rowBtn_[r].draw(w);
    }

    // const char* hint = (tab_ == Tab::Display) ? "Board background and stone style do not change with the theme."
    //                  : (tab_ == Tab::Sound)   ? "A new theme sets music and effects too; you can change them afterwards."
    //                                           : "The rule set applies to the next new game.";
    // textCentered(w, hint, fonts_.body, 15, {575.f, 664.f}, muted);

    resetBtn_.draw(w);
    backBtn_.draw(w);
}
