#pragma once
#include "hud.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>

namespace panel {
using Color = SDL_FColor;
// Pen strokes on a four by six unit grid. Spaces separate strokes.
inline std::string_view glyph(char c) {
    static constexpr std::array<std::string_view, 26> letters{
        "060210304246 0444",
        "06003041423303 3344453606",
        "4130100105163645",
        "06002042442606",
        "40000646 0333",
        "060040 0333",
        "41301001051636454323",
        "0006 4046 0343",
        "0040 2026 0646",
        "4045361605",
        "0006 400446",
        "000646",
        "0600234046",
        "06004640",
        "103041453616050110",
        "06003041423303",
        "103041453616050110 2446",
        "06003041423303 2346",
        "413010010213334445361605",
        "0040 2026",
        "000516364540",
        "0003264340",
        "0006234640",
        "0046 4006",
        "002340 2326",
        "00400646"};
    static constexpr std::array<std::string_view, 10> digits{
        "103041453616050110 0531", "022026 0646", "0110304142030646",
        "004023334445361605",      "3036 300344", "400003334445361605",
        "4030100105163645443303",  "004016",      "103041423313020110 1304051636454433",
        "05163645411001021343"};
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
    if (c >= '0' && c <= '9') return digits[c - '0'];
    switch (c) {
    case ':':
        return "2122 2425";
    case '.':
        return "2526";
    case '/':
        return "0640";
    case '-':
        return "0343";
    case '+':
        return "0343 2125";
    case '&':
        return "46121120303132130405162643";
    case '%':
        return "010011120201 0640 3435454434";
    case '<':
        return "400346";
    case '>':
        return "004306";
    case '?':
        return "01103041422324 2526";
    default:
        return {};
    }
}

struct Canvas {
    std::vector<SDL_Vertex> v{};
    float scale{};
    double ox{}, oy{};
};

inline SDL_Vertex point(const Canvas &p, double x, double y, Color c) {
    return {{float((x + p.ox) * p.scale), float((y + p.oy) * p.scale)}, c, {}};
}

inline void quad(Canvas *p, SDL_Vertex a, SDL_Vertex b, SDL_Vertex c, SDL_Vertex d) {
    p->v.insert(p->v.end(), {a, b, c, a, c, d});
}

inline void box(Canvas *p, double x, double y, double w, double h, Color c) {
    quad(p, point(*p, x, y, c), point(*p, x + w, y, c),
         point(*p, x + w, y + h, c), point(*p, x, y + h, c));
}

inline void plate(Canvas *p, double x, double y, double w, double h, double cut, Color c) {
    box(p, x, y + cut, w, h - 2 * cut, c);
    quad(p, point(*p, x + cut, y, c), point(*p, x + w - cut, y, c),
         point(*p, x + w, y + cut, c), point(*p, x, y + cut, c));
    quad(p, point(*p, x, y + h - cut, c), point(*p, x + w, y + h - cut, c),
         point(*p, x + w - cut, y + h, c), point(*p, x + cut, y + h, c));
}

struct LineEdge {
    SDL_Vertex start, end;
};

inline LineEdge lineEdge(const Canvas &p, double x, double y, double u, double z,
                         double dx, double dy, double offset, Color color) {
    return {point(p, x - dy * offset, y + dx * offset, color),
            point(p, u - dy * offset, z + dx * offset, color)};
}

inline void line(Canvas *p, double x, double y, double u, double z, Color c, double width = 1.4) {
    double len = std::hypot(u - x, z - y);
    if (len < .001) return;
    double dx = (u - x) / len, dy = (z - y) / len, pad = .3 * width;
    double a = std::max(.04, width * .5 - .45 / p->scale), b = a + .9 / p->scale;
    x -= pad * dx;
    y -= pad * dy;
    u += pad * dx;
    z += pad * dy;
    Color fade{c.r, c.g, c.b, 0};
    auto left = lineEdge(*p, x, y, u, z, dx, dy, a, c);
    auto right = lineEdge(*p, x, y, u, z, dx, dy, -a, c);
    auto rightFade = lineEdge(*p, x, y, u, z, dx, dy, -b, fade);
    auto leftFade = lineEdge(*p, x, y, u, z, dx, dy, b, fade);
    quad(p, left.start, left.end, right.end, right.start);
    quad(p, right.start, right.end, rightFade.end, rightFade.start);
    quad(p, left.start, left.end, leftFade.end, leftFade.start);
}

inline void circle(Canvas *p, double x, double y, double r, Color c, double width = 1.3) {
    int n = std::clamp(int(r * 2), 14, 80);
    for (int i = 0; i < n; i++) {
        double t = i * 360 * rad / n, u = (i + 1) * 360 * rad / n;
        line(p, x + r * std::cos(t), y + r * std::sin(t), x + r * std::cos(u), y + r * std::sin(u), c,
             width);
    }
}

inline void text(Canvas *p, double x, double y, std::string_view str, double h, Color c, double anchor = 0) {
    double advance = h * .98;
    x -= anchor * (str.size() * advance - h * .31);
    for (char ch : str) {
        int a = -1, b = 0;
        auto path = glyph(ch);
        for (size_t i = 0; i < path.size();) {
            if (path[i] == ' ') {
                ++i;
                a = -1;
                continue;
            }
            int u = path[i++] - '0', z = path[i++] - '0';
            double k = h / 6;
            if (a >= 0)
                line(p, x + a * k, y + b * k, x + u * k, y + z * k, c, std::max(1.25, h * .118));
            a = u;
            b = z;
        }
        x += advance;
    }
}

inline std::string fmt(const char *format, double n) {
    std::array<char, 48> buf{};
    std::snprintf(buf.data(), buf.size(), format, n);
    return buf.data();
}

} // namespace panel

namespace school {
void yard(panel::Canvas *p, const TrainingView &v);
void display(panel::Canvas *p, const Scene &s);
void instruments(panel::Canvas *p, const Scene &s, double width, double height);
}
