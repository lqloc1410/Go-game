#pragma once
#include <string>
#include <vector>
#include <SFML/Graphics.hpp>
#include "ui/button.hpp"
#include "ui/fonts.hpp"
#include "ui/savestore.hpp"

enum class savedAction { None, Load, Browse, Back };

class savedView {
    // AI-assisted: see AI133
public:
    explicit savedView(const Fonts& fonts);

    void refresh(); // re-read the folder (call when the screen opens)
    savedAction handleEvent(const sf::Event& e, sf::Vector2f mouse);
    void update(sf::Vector2f mouse);
    void draw(sf::RenderWindow& w);

    const std::string& chosenPath() const { return chosen_; }
    void setNotice(const std::string& s) { notice_ = s; }

private:
    static constexpr int kRows = 6;
    static constexpr float kRowW = 700.f, kRowH = 74.f;
    static sf::Vector2f rowCenter(int slot) { return {575.f, 185.f + 84.f * slot}; }
    int rowAt(sf::Vector2f p) const;
    void scroll(int rows);

    const Fonts& fonts_;
    std::vector<savestore::info> items_;
    int first_ = 0;
    int hover_ = -1;
    std::string chosen_, notice_;
    button browse_, back_;
};