#pragma once
#include <SFML/Graphics.hpp>
#include <functional>
#include <optional>
#include <vector>
#include "ui/theme.hpp"
#include "ui/stonestyle.hpp"

struct GridPos { int x, y; };

class BoardView {
    // AI-assisted: see AI20, AI114
public:
    BoardView(int boardSize = 9, float pixelSize = 800.f, sf::Vector2f origin = {0.f, 0.f});

    void setBoardSize(int n);
    void setLayout(sf::Vector2f origin, float pixelSize);

    // giao điểm (x,y) -> toạ độ pixel; và ngược lại
    sf::Vector2f gridToPixel(int x, int y) const;
    std::optional<GridPos> pixelToGrid(sf::Vector2f p) const;
    void setHover(std::optional<GridPos> p) { hover_ = p; }
    void resetAnimation();

    // stoneAt(x,y) trả về: 0 = trống, 1 = đen, 2 = trắng
    // currentPlayer: 1 hoặc 2, dùng để vẽ quân mờ khi rê chuột
    void draw(sf::RenderWindow& w,
              const std::function<int(int, int)>& stoneAt,
              int currentPlayer,
              std::optional<GridPos> lastMove = std::nullopt,
              const std::function<bool(int, int)>& isDead = nullptr,
              const std::function<int(int, int)>& territoryAt = nullptr) const;
    void setStoneStyle(stoneStyle s) {
        // AI-assisted: see AI173
        if (s != style_) {
            style_ = s;
            stonesDirty_ = true;
        }
    }
    void setBoardLook(themeID id) {
        // AI-assisted: see AI178
        if (id != look_) {
            look_ = id;
            staticDirty_ = true;
            stonesDirty_ = true;
        }
    }
private:
    void recompute();
    void rebuildStatic() const;
    void drawStone(sf::RenderTarget& t, sf::Vector2f p, int who, float alpha01, float scale = 1.f) const;

    mutable sf::RenderTexture staticTex_; // AI-assisted: see AI113
    mutable bool staticDirty_ = true;
    static constexpr unsigned kSuperSample = 2;
    mutable unsigned themeVersion_ = 0;

    int n_;
    float size_;
    float cell_ = 0.f;
    sf::Vector2f origin_;
    std::optional<GridPos> hover_;

    struct fading {
        int x, y, who;
        float age;
    };
    mutable std::vector<int> prev_;
    mutable std::vector<fading> fading_; // AI-assisted: see AI141
    mutable sf::Clock animClock_;
    mutable bool animPrimed_ = false;

    void rebuildStones() const;
    mutable sf::RenderTexture stoneTex_[2]; // AI-assisted: see AI173
    mutable bool stonesDirty_ = true;
    mutable unsigned stoneVersion_ = 0;
    mutable unsigned stonePx_ = 0;
    stoneStyle style_ = stoneStyle::classic;
    themeID look_ = themeID::zen;
};