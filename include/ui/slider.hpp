#pragma once
#include <algorithm>
#include <SFML/Graphics.hpp>
#include "ui/theme.hpp"

class slider {
    // AI-assisted: see AI142
public:
    slider(sf::Vector2f center, float width, float value)
        : center_(center), width_(width), value_(std::clamp(value, 0.f, 100.f)) {}

    float value() const { return value_; }
    void setValue(float v) { value_ = std::clamp(v, 0.f, 100.f); }

    bool handleEvent(const sf::Event& e, sf::Vector2f mouse) {
        auto setFromX = [&](float x) {
            value_ = std::clamp((x - (center_.x - width_ / 2.f)) / width_ * 100.f, 0.f, 100.f);
        };
        if (e.type == sf::Event::MouseButtonPressed && e.mouseButton.button == sf::Mouse::Left) {
            sf::FloatRect hit(center_.x - width_ / 2.f - 12.f, center_.y - 16.f, width_ + 24.f, 32.f);
            if (hit.contains(mouse)) { dragging_ = true; setFromX(mouse.x); return true; }
        }
        if (e.type == sf::Event::MouseMoved && dragging_) { setFromX(mouse.x); return true; }
        if (e.type == sf::Event::MouseButtonReleased && e.mouseButton.button == sf::Mouse::Left && dragging_) {
            dragging_ = false;
            released_ = true;
        }
        return false;
    }
    void update() {
        if (dragging_ && !sf::Mouse::isButtonPressed(sf::Mouse::Left)) { dragging_ = false; released_ = true; }
    }
    bool takeReleased() { bool r = released_; released_ = false; return r; }

    void draw(sf::RenderWindow& w) const {
        const theme& th = themeManager::instance().current();
        sf::RectangleShape track(sf::Vector2f(width_, 6.f));
        track.setOrigin(width_ / 2.f, 3.f);
        track.setPosition(center_);
        track.setFillColor(mixColor(th.hudPanel, th.textPrimary, 0.25f));
        w.draw(track);

        const float filled = width_ * value_ / 100.f;
        sf::RectangleShape bar(sf::Vector2f(std::max(filled, 0.01f), 6.f));
        bar.setOrigin(0.f, 3.f);
        bar.setPosition(center_.x - width_ / 2.f, center_.y);
        bar.setFillColor(th.accent);
        w.draw(bar);

        sf::CircleShape knob(10.f);
        knob.setOrigin(10.f, 10.f);
        knob.setPosition(center_.x - width_ / 2.f + filled, center_.y);
        knob.setFillColor(th.textPrimary);
        knob.setOutlineThickness(2.f);
        knob.setOutlineColor(th.accent);
        w.draw(knob);
    }

private:
    sf::Vector2f center_;
    float width_, value_;
    bool dragging_ = false, released_ = false;
};