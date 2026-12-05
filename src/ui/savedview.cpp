#include "ui/savedview.hpp"
#include <algorithm>
#include "ui/render.hpp"
#include "ui/theme.hpp"

savedView::savedView(const Fonts& fonts)
    : fonts_(fonts),
      browse_("Upload", {440.f, 735.f}, {260.f, 50.f}, fonts.body),
      back_("Back", {710.f, 735.f}, {240.f, 50.f}, fonts.body) {}

void savedView::refresh() { items_ = savestore::list(); first_ = 0; hover_ = -1; notice_.clear(); }

void savedView::scroll(int rows) {
    const int maxFirst = std::max(0, static_cast<int>(items_.size()) - kRows);
    first_ = std::clamp(first_ + rows, 0, maxFirst);
}

int savedView::rowAt(sf::Vector2f p) const {
    for (int s = 0; s < kRows && first_ + s < static_cast<int>(items_.size()); ++s) {
        const sf::Vector2f c = rowCenter(s);
        if (sf::FloatRect(c.x - kRowW / 2.f, c.y - kRowH / 2.f, kRowW, kRowH).contains(p)) return s;
    }
    return -1;
}

savedAction savedView::handleEvent(const sf::Event& e, sf::Vector2f mouse) {
    // AI-assisted: see AI174, AI176
    if (e.type == sf::Event::KeyPressed) {
        if (e.key.code == sf::Keyboard::Escape) return savedAction::Back;
        if (e.key.code == sf::Keyboard::Down || e.key.code == sf::Keyboard::PageDown) scroll(+1);
        if (e.key.code == sf::Keyboard::Up   || e.key.code == sf::Keyboard::PageUp)   scroll(-1);
    }
    if (e.type == sf::Event::MouseWheelScrolled) scroll(e.mouseWheelScroll.delta < 0.f ? +1 : -1);
    if (e.type == sf::Event::MouseButtonPressed && e.mouseButton.button == sf::Mouse::Left) {
        if (browse_.contains(mouse)) return savedAction::Browse;
        if (back_.contains(mouse))   return savedAction::Back;
        const int s = rowAt(mouse);
        if (s >= 0) {
            const savestore::info& it = items_[first_ + s];
            if (it.valid) { 
                chosen_ = it.path; 
                notice_.clear(); 
                return savedAction::Load; 
            }
            notice_ = it.name + " is not a readable game.";
        }
    }
    return savedAction::None;
}

void savedView::update(sf::Vector2f mouse) {
    hover_ = rowAt(mouse);
    browse_.setHover(browse_.contains(mouse));
    back_.setHover(back_.contains(mouse));
}

void savedView::draw(sf::RenderWindow& w) {
    // AI-assisted: see AI174, AI176
    const theme& th = themeManager::instance().current();
    const sf::Color muted = mixColor(th.hudPanel, th.textPrimary, 0.6f);

    auto put = [&](const std::string& s, float x, float y, unsigned size, sf::Color c, bool right) {
        sf::Text t(s, fonts_.body, size);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(right ? b.left + b.width : 0.f, b.top + b.height / 2.f);
        t.setPosition(x, y);
        t.setFillColor(c);
        w.draw(t);
    };

    textCentered(w, "Saved games", fonts_.title_bold, 44, {575.f, 90.f}, th.accent);

    const int total = static_cast<int>(items_.size());
    if (total == 0) {
        textCentered(w, "No saved games yet", fonts_.body, 28, {575.f, 330.f}, th.textPrimary);
        textCentered(w, "Save a game with the Save button, or upload saved files.", fonts_.body, 18, {575.f, 372.f}, th.textPrimary);
    }

    for (int s = 0; s < kRows && first_ + s < total; ++s) {
        const savestore::info& it = items_[first_ + s];
        const sf::Vector2f c = rowCenter(s);
        const bool hot = (s == hover_) && it.valid;

        sf::RectangleShape row({kRowW, kRowH});
        row.setOrigin(kRowW / 2.f, kRowH / 2.f);
        row.setPosition(c);
        row.setFillColor(hot ? mixColor(th.hudPanel, th.accent, 0.35f) : th.hudPanel);
        row.setOutlineThickness(2.f);
        row.setOutlineColor(hot ? th.accent : mixColor(th.hudPanel, th.textPrimary, 0.3f));
        w.draw(row);

        std::string name = it.name;
        if (name.size() > 36) name = name.substr(0, 33) + "...";
        const float left = c.x - kRowW / 2.f + 18.f;
        put(name, left, c.y - 15.f, 22, it.valid ? th.textPrimary : muted, false);

        std::string info = "Unreadable file";
        if (it.valid) {
            info = std::to_string(it.boardSize) + "x" + std::to_string(it.boardSize) + "  |  " +
                   std::to_string(it.moves) + " moves  |  " +
                   (it.vsAI ? "vs AI (" + it.difficulty + ")" : std::string("2 players")) + "  |  " + it.when;
        }
        if (it.valid && it.external) info += " | in " + it.folder;
        put(info, left, c.y + 15.f, 16, muted, false);

        if (it.valid) put(it.result.empty() ? "In progress" : it.result, c.x + kRowW / 2.f - 18.f, c.y - 15.f, 18, th.accent, true);
    }

    if (total > kRows)
        textCentered(w, "Showing " + std::to_string(first_ + 1) + "-" + std::to_string(std::min(first_ + kRows, total)) +
                        " of " + std::to_string(total) + "  (mouse wheel to scroll)", fonts_.body, 16, {575.f, 675.f}, muted);
    if (!notice_.empty()) textCentered(w, notice_, fonts_.body, 20, {575.f, 665.f}, th.accent);

    browse_.draw(w);
    back_.draw(w);
}