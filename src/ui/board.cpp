#include "ui/board.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>

namespace {
constexpr float kFadeSeconds = 0.15f;

std::vector<GridPos> starPoints(int n) {
    if (n == 19) { std::vector<GridPos> v; for (int a : {3, 9, 15}) for (int b : {3, 9, 15}) v.push_back({a, b}); return v; }
    if (n == 13) return {{3, 3}, {3, 9}, {9, 3}, {9, 9}, {6, 6}};
    if (n == 9)  return {{2, 2}, {2, 6}, {6, 2}, {6, 6}, {4, 4}};
    return {};
}

float noise(int a, int b) {
    std::uint32_t h = static_cast<std::uint32_t>(a) * 73856093u ^ static_cast<std::uint32_t>(b) * 19349663u;
    h ^= h >> 13; h *= 0x85ebca6bu; h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFu) / 65535.f;
}
}

BoardView::BoardView(int boardSize, float pixelSize, sf::Vector2f origin)
    : n_(boardSize), size_(pixelSize), origin_(origin) { recompute(); }

void BoardView::recompute() { 
    cell_ = size_ / (n_ + 1); 
}
void BoardView::setBoardSize(int n) { 
    n_ = n; 
    recompute(); 
    staticDirty_ = true; 
    resetAnimation(); 
    stonesDirty_ = true;
}
void BoardView::setLayout(sf::Vector2f origin, float pixelSize) {
    origin_ = origin; 
    size_ = pixelSize; 
    recompute(); 
    staticDirty_ = true;
    stonesDirty_ = true;
}
void BoardView::resetAnimation() { 
    prev_.clear(); 
    fading_.clear(); 
    animPrimed_ = false; 
}

sf::Vector2f BoardView::gridToPixel(int x, int y) const {
    // AI-assisted: see AI20
    return {origin_.x + cell_ * (x + 1), origin_.y + cell_ * (y + 1)};
}

std::optional<GridPos> BoardView::pixelToGrid(sf::Vector2f p) const {
    // AI-assisted: see AI20
    float fx = (p.x - origin_.x) / cell_ - 1.f, fy = (p.y - origin_.y) / cell_ - 1.f;
    int gx = static_cast<int>(std::lround(fx)), gy = static_cast<int>(std::lround(fy));
    if (gx < 0 || gy < 0 || gx >= n_ || gy >= n_) return std::nullopt;
    if (std::hypot(fx - gx, fy - gy) > 0.45f) return std::nullopt;
    return GridPos{gx, gy};
}

void BoardView::rebuildStatic() const {
    // AI-assisted: see AI113, AI138, AI141, AI178
    themeManager& tm = themeManager::instance();
    const theme& th = tm.get(look_);
    const unsigned px = static_cast<unsigned>(size_) * kSuperSample;
    if (!staticTex_.create(px, px)) return;
    staticTex_.setSmooth(true);
    staticTex_.setView(sf::View(sf::FloatRect(0.f, 0.f, size_, size_)));   // draw in logical units, stored at 2x pixels
    staticTex_.clear(sf::Color::Transparent);

    auto P = [&](int x, int y) { return sf::Vector2f(cell_ * (x + 1), cell_ * (y + 1)); };

    // 1) surface: the tint first, the texture over it
    sf::RectangleShape surface({size_, size_});
    surface.setFillColor(th.boardTint);
    staticTex_.draw(surface);
    if (const sf::Texture* tex = tm.boardTexture(look_)) {
        sf::RectangleShape img({size_, size_});
        img.setTexture(tex);
        img.setFillColor(sf::Color(255, 255, 255, static_cast<sf::Uint8>(th.boardTexAlpha)));
        staticTex_.draw(img);
    }

    // 2) grid: every line is a thin rectangle
    const float base = std::max(1.5f, cell_ * th.gridThickness);
    const float edge = base * 1.8f;                                          // thicker outer border
    auto segment = [&](sf::Vector2f a, sf::Vector2f b, bool horizontal, float t, sf::Color c) {
        float len = horizontal ? (b.x - a.x) : (b.y - a.y);
        sf::RectangleShape r(horizontal ? sf::Vector2f(len + t, t) : sf::Vector2f(t, len + t));
        r.setOrigin(t / 2.f, t / 2.f);                                       // extended by t/2 so corners have no gaps
        r.setPosition(a);
        r.setFillColor(c);
        staticTex_.draw(r);
    };
    for (int i = 0; i < n_; ++i) {
        const float t = (i == 0 || i == n_ - 1) ? edge : base;
        if (!th.inkLines) {
            segment(P(0, i), P(n_ - 1, i), true,  t, th.grid);
            segment(P(i, 0), P(i, n_ - 1), false, t, th.grid);
        } else {                                                             // Sumi-e: thickness and ink density vary
            for (int s = 0; s + 1 < n_; ++s) {                       
                sf::Color ch = withAlpha(th.grid, static_cast<int>(205 + 50 * noise(i + 31, s)));
                sf::Color cv = withAlpha(th.grid, static_cast<int>(205 + 50 * noise(s + 57, i)));
                segment(P(s, i), P(s + 1, i), true,  t * (0.80f + 0.40f * noise(i, s)),       ch);
                segment(P(i, s), P(i, s + 1), false, t * (0.80f + 0.40f * noise(s + 101, i)), cv);
            }
        }
    }

    // 3) star points
    const float sr = std::max(2.5f, cell_ * 0.13f);
    for (auto s : starPoints(n_)) {
        sf::CircleShape dot(sr);
        dot.setOrigin(sr, sr);
        dot.setPosition(P(s.x, s.y));
        dot.setFillColor(th.grid);
        staticTex_.draw(dot);
    }
    staticTex_.display();
    staticDirty_ = false;
    themeVersion_ = tm.version();
}

void classic(sf::RenderTarget& t, sf::Vector2f c, float r, bool black, const theme& th) {
    // AI-assisted: see AI173
    const float rw = std::min(th.rimWidth, r * 0.3f);
    const float rd = r - rw;
    sf::CircleShape disc(rd, 48);
    disc.setOrigin(rd, rd);

    if (th.shadowAlpha > 0.f) {
        disc.setPosition(c.x + r * 0.10f, c.y + r * 0.14f);
        disc.setFillColor(sf::Color(0, 0, 0, static_cast<sf::Uint8>(th.shadowAlpha)));
        t.draw(disc);
    }
    disc.setPosition(c);
    disc.setFillColor(black ? th.blackShade : th.whiteShade);
    disc.setOutlineThickness(rw);
    disc.setOutlineColor(black ? th.blackRim : th.whiteRim);
    t.draw(disc);

    const float ir = rd * 0.9f;
    sf::CircleShape inner(ir, 48);
    inner.setOrigin(ir, ir);
    inner.setPosition(c.x - rd * 0.07f, c.y - rd * 0.07);
    inner.setFillColor(black ? th.blackFill : th.whiteFill);
    t.draw(inner);

    const float hr = rd * 0.28f;
    sf::CircleShape hl(hr, 32);
    hl.setOrigin(hr, hr);
    hl.setPosition(c.x - rd * 0.33f, c.y - rd * 0.33f);
    hl.setFillColor(black ? th.blackHighlight : th.whiteHighlight);
    t.draw(hl);

    if (th.inkLines) {
        sf::CircleShape bleed(r + 1.5f, 48);
        bleed.setOrigin(r + 1.5f, r + 1.5f);
        bleed.setPosition(c);
        bleed.setFillColor(sf::Color::Transparent);
        bleed.setOutlineColor(withAlpha(black ? th.blackRim : th.whiteRim, 55));
        bleed.setOutlineThickness(2.f);
        t.draw(bleed);
    }
}

void glass(sf::RenderTarget& t, sf::Vector2f c, float r, bool black) {
    // AI-assisted: see AI173
    auto disc = [&](sf::Vector2f p, float rad, sf::Color col, float sy = 1.f) {
        sf::CircleShape s(rad, 64);
        s.setOrigin(rad, rad);
        s.setScale(1.f, sy);
        s.setPosition(p);
        s.setFillColor(col);
        t.draw(s);
    };
    auto arc = [&](float rr, float a0, float a1, float width, sf::Color col) {
        const int n = 28;
        sf::VertexArray va(sf::TriangleStrip, 2 * (n+1));
        for (int i = 0; i <= n; i++) {
            const float a = (a0 + (a1 - a0) * i / n) * 3.14f/180.f;
            sf::Color cc = col;
            cc.a = static_cast<sf::Uint8>(col.a * std::sin(3.14*i/n));
            va[2 * i] = sf::Vertex({c.x + std::cos(a) * (rr - width / 2.f), c.y + std::sin(a) * (rr - width / 2.f)}, cc);
            va[2 * i + 1] = sf::Vertex({c.x + std::cos(a) * (rr + width / 2.f), c.y + std::sin(a) * (rr + width / 2.f)}, cc);
        }
        t.draw(va);
    };
    const sf::Color edge = black ? sf::Color(12, 13, 15) : sf::Color(159, 162, 166);
    const sf::Color inner = black ? sf::Color(74, 79, 89) : sf::Color(255, 255, 255);

    //2 shadow layers
    disc({c.x + r * 0.10f, c.y + r * 0.16f}, r * 1.04f, sf::Color(0, 0, 0, 26));
    disc({c.x + r * 0.10f, c.y + r * 0.16f}, r * 0.98f, sf::Color(0, 0, 0, 48));
    
    //gradient
    const int steps = 10;                                       
    for (int i = 0; i <= steps; ++i) {
        const float k = static_cast<float>(i) / steps;
        const float shift = r * 0.16f * k;
        disc({c.x - shift, c.y - shift}, r * (1.f - 0.80f * k), mixColor(edge, inner, std::pow(k, 0.8f)));
    }

    //upper-half sheen
    disc({c.x - r * 0.02f, c.y - r * 0.40f}, r * 0.62f, sf::Color(255, 255, 255, black ? 60 : 130), 0.50f);
    disc({c.x - r * 0.10f, c.y - r * 0.45f}, r * 0.44f, sf::Color(255, 255, 255, black ? 85 : 170), 0.42f);

    //lower-right light
    arc(r * 0.86f, 15.f, 105.f, r * 0.08f, black ? sf::Color(153, 162, 176, 120) : sf::Color(255, 255, 255, 190));
    //upper-left edge reflection
    arc(r * 0.92f, 195.f, 265.f, r * 0.045f, sf::Color(255, 255, 255, black ? 120 : 200)); 

    //sparkle blink blink
    disc({c.x - r * 0.36f, c.y - r * 0.42f}, r * 0.11f,  sf::Color(255, 255, 255, 245));  
    disc({c.x + r * 0.31f, c.y + r * 0.36f}, r * 0.045f, sf::Color(255, 255, 255, 190));  

}

constexpr bool kPixelFace = true;
void pixel(sf::RenderTarget& t, sf::Vector2f c, float r, bool black) {
    // AI-assisted: see AI173
    const int cells = (r < 14.f) ? 9 : (r < 26.f ? 11 : 13);
    const float ps = 2.f * r / cells;
    const float half = cells / 2.f;
    const int mid = cells / 2;

    auto inside = [&](int i, int j) {
        if (i < 0 || j < 0 || i >= cells || j >= cells) return false;
        const float dx = i + 0.5f - half, dy = j + 0.5f - half;
        return std::sqrt(dx*dx + dy*dy) <= half - 0.3f;
    };
    const sf::Color outline = black ? sf::Color(12, 12, 18) : sf::Color(52, 46, 60);
    const sf::Color fill = black ? sf::Color(60, 61, 71) : sf::Color(244, 246, 252);
    const sf::Color shade = black ? sf::Color(34, 35, 41) : sf::Color(196, 202, 220);
    const sf::Color shine = black ? sf::Color(188, 193, 194) : sf::Color(255, 255, 255);

    auto px = [&](int i, int j, sf::Color col) {
        const float x0 = c.x + (i - half) * ps, y0 = c.y + (j - half) * ps;
        const float x1 = c.x + (i + 1 - half) * ps, y1 = c.y + (j + 1 - half) * ps;
        sf::RectangleShape sq({x1 - x0 + 0.4f, y1 - y0 + 0.4f});
        sq.setPosition(x0, y0);
        sq.setFillColor(col);
        t.draw(sq);
    };

    for (int j = 0; j < cells; j++) {
        for (int i = 0; i < cells; i++) {
            if (!inside(i, j)) continue;
            const bool edge = !inside(i-1, j) || !inside(i+1, j) || !inside(i, j-1) || !inside(i, j+1);
            sf::Color col = fill;
            if (edge) col = outline;
            else if ((i - mid) + (j - mid) >= cells / 4 + 1) col = shade;
            px(i, j, col);
        }

        px(mid - 2, mid - 2, shine);
        //upper-left shiny pixels
        if (cells >= 11) {
            px(mid - 2, mid - 3, shine);
            px(mid - 3, mid - 2, shine);
        }
    }
}

void BoardView::rebuildStones() const {
    // AI-assisted: see AI173
    themeManager& tm = themeManager::instance();
    const theme& th = tm.get(look_);
    const float r = cell_ * 0.46f;
    const float side = 2.6f * r;
    stonePx_ = static_cast<unsigned>(std::ceil(side * kSuperSample));
    const float L = static_cast<float>(stonePx_) / kSuperSample;

    for (int k = 0; k < 2; k++) {
        sf::RenderTexture& rt = stoneTex_[k];
        if (!rt.create(stonePx_, stonePx_)) continue;
        rt.setSmooth(style_ != stoneStyle::cartoon);
        rt.setView(sf::View(sf::FloatRect(0.f, 0.f, L, L)));
        rt.clear(sf::Color::Transparent);
        const sf::Vector2f c(L/2.f, L/2.f);
        switch (style_) {
            case stoneStyle::glass: glass(rt, c, r, k == 0); break;
            case stoneStyle::cartoon: pixel(rt, c, r, k == 0); break;
            default: classic(rt, c, r, k == 0, th); break;
        }
        rt.display();
    }
    stonesDirty_ = false;
    stoneVersion_ = tm.version();
}

void BoardView::drawStone(sf::RenderTarget& t, sf::Vector2f p, int who, float a01, float scale) const {
    // AI-assisted: see AI141, AI173
    if (stonesDirty_ || stoneVersion_ != themeManager::instance().version()) rebuildStones();
    sf::Sprite s(stoneTex_[who == 1 ? 0 : 1].getTexture());
    s.setOrigin(stonePx_/2.f, stonePx_/2.f);
    s.setScale(scale / kSuperSample, scale / kSuperSample);
    s.setPosition(p);
    const sf::Uint8 v = static_cast<sf::Uint8>(255.f * std::clamp(a01, 0.f, 1.f));
    s.setColor(sf::Color(v, v, v, v));
    sf::RenderStates rs;
    rs.blendMode = sf::BlendMode(sf::BlendMode::One, sf::BlendMode::OneMinusSrcAlpha, sf::BlendMode::Add,
                                sf::BlendMode::One, sf::BlendMode::OneMinusSrcAlpha, sf::BlendMode::Add);
    t.draw(s, rs);
}

void BoardView::draw(sf::RenderWindow& w, const std::function<int(int, int)>& stoneAt, 
                    int currentPlayer, std::optional<GridPos> lastMove, 
                    const std::function<bool(int, int)>& isDead,
                    const std::function<int(int, int)>& territoryAt) const {
    themeManager& tm = themeManager::instance();
    const theme& th = tm.current();
    // AI-assisted: see AI113
    if (staticDirty_ || themeVersion_ != tm.version()) rebuildStatic();     // only when the size, layout or theme changed

    sf::Sprite layer(staticTex_.getTexture());
    layer.setScale(1.f / kSuperSample, 1.f / kSuperSample);
    layer.setPosition(origin_);
    w.draw(layer);

    // AI-assisted: see AI141
    // capture animation: stones that vanished since the last frame fade out
    const float dt = animClock_.restart().asSeconds();
    const std::size_t total = static_cast<std::size_t>(n_) * n_;
    if (prev_.size() != total) { prev_.assign(total, 0); animPrimed_ = false; }
    if (animPrimed_)
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x)
                if (prev_[y * n_ + x] != 0 && stoneAt(x, y) == 0) fading_.push_back({x, y, prev_[y * n_ + x], 0.f});
    for (int y = 0; y < n_; ++y)
        for (int x = 0; x < n_; ++x) prev_[y * n_ + x] = stoneAt(x, y);
    animPrimed_ = true;
    for (auto& f : fading_) f.age += dt;
    fading_.erase(std::remove_if(fading_.begin(), fading_.end(),
                                 [](const fading& f) { return f.age >= kFadeSeconds; }), fading_.end());

    const float r = cell_ * 0.46f;

    // optional territory markers
    if (territoryAt)
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x)
                if (stoneAt(x, y) == 0)
                    if (int o = territoryAt(x, y)) {
                        const float s = cell_ * 0.30f;
                        sf::RectangleShape sq({s, s});
                        sq.setOrigin(s / 2.f, s / 2.f);
                        sq.setPosition(gridToPixel(x, y));
                        sq.setFillColor(withAlpha(o == 1 ? th.blackFill : th.whiteFill, 230));
                        sq.setOutlineThickness(1.f);
                        sq.setOutlineColor(o == 1 ? th.blackRim : th.whiteRim);
                        w.draw(sq);
                    }

    // AI-assisted: see AI133
    // stones (dead stones faded with an X) 
    auto cross = [&](sf::Vector2f p) {
        const float len = r * 1.1f, t = std::max(2.f, r * 0.12f);
        for (float ang : {45.f, -45.f}) {
            sf::RectangleShape bar({len, t});
            bar.setOrigin(len / 2.f, t / 2.f);
            bar.setPosition(p);
            bar.setRotation(ang);
            bar.setFillColor(th.accent);
            w.draw(bar);
        }
    };
    for (int y = 0; y < n_; ++y)
        for (int x = 0; x < n_; ++x)
            if (int who = stoneAt(x, y)) {
                const bool dead = isDead && isDead(x, y);
                drawStone(w, gridToPixel(x, y), who, dead ? 0.43f : 1.f);
                if (dead) cross(gridToPixel(x, y));
            }

    // fading (captured / undone) stones 
    for (const fading& f : fading_) {
        const float k = 1.f - f.age / kFadeSeconds;                          // 1 -> 0
        drawStone(w, gridToPixel(f.x, f.y), f.who, k, 0.85f + 0.15f * k);
    }

    // AI-assisted: see AI115
    // last move marker 
    if (lastMove && stoneAt(lastMove->x, lastMove->y) != 0) {
        int who = stoneAt(lastMove -> x, lastMove -> y);
        if (who != 0) {
            sf::Color ring = (who == 1) ? th.whiteHighlight : th.blackShade;
            ring.a = 255;
            float mr = r * 0.6f;
            sf::CircleShape mark(mr);
            mark.setOrigin(mr, mr);
            mark.setPosition(gridToPixel(lastMove -> x, lastMove -> y));
            mark.setFillColor(sf::Color::Transparent);
            mark.setOutlineThickness(std::max(2.f, r * 0.10f));
            mark.setOutlineColor(ring);
            w.draw(mark);
        }
    }

    // AI-assisted: see AI20
    // hover ghost: about 40% opacity 
    if (hover_ && stoneAt(hover_->x, hover_->y) == 0)
        drawStone(w, gridToPixel(hover_->x, hover_->y), currentPlayer, 0.40f);
}