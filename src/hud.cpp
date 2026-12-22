#include "hud.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

namespace {
using Color = SDL_FColor;
constexpr Color mint{.42, 1, .84, 1}, paper{.91, .98, .99, 1}, amber{1, .67, .28, 1};
constexpr Color alarm{1, .32, .24, 1}, dim{.57, .71, .76, 1}, hair{.46, .69, .72, .55};
constexpr Color glass{.017, .047, .068, .86}, black{.01, .023, .036, .98};

// Pen strokes on a four by six unit grid. Spaces separate strokes.
std::string_view glyph(char c) {
    static constexpr std::string_view letters[] = {"060210304246 0444",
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
    static constexpr std::string_view digits[] = {
        "103041453616050110 0531", "022026 0646", "0110304142030646",
        "004023334445361605",      "3036 300344", "400003334445361605",
        "4030100105163645443303",  "004016",      "103041423313020110 1304051636454433",
        "05163645411001021343"};
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
    if (c >= '0' && c <= '9') return digits[c - '0'];
    switch (c) {
    case '.':
        return "2526";
    case '/':
        return "0640";
    case '-':
        return "0343";
    case '+':
        return "0343 2125";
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
    std::vector<SDL_Vertex> v;
    float scale;
    SDL_Vertex point(double x, double y, Color c) const {
        return {{float(x * scale), float(y * scale)}, c, {}};
    }
    void quad(SDL_Vertex a, SDL_Vertex b, SDL_Vertex c, SDL_Vertex d) {
        v.insert(v.end(), {a, b, c, a, c, d});
    }
    void box(double x, double y, double w, double h, Color c) {
        quad(point(x, y, c), point(x + w, y, c), point(x + w, y + h, c), point(x, y + h, c));
    }
    void line(double x, double y, double u, double z, Color c, double width = 1.4) {
        double len = std::hypot(u - x, z - y);
        if (len < .001) return;
        double dx = (u - x) / len, dy = (z - y) / len, pad = .3 * width;
        double a = std::max(.04, width * .5 - .45 / scale), b = a + .9 / scale;
        auto edge = [&](double w, Color tint, bool end) {
            return point((end ? u + pad * dx : x - pad * dx) - dy * w,
                         (end ? z + pad * dy : y - pad * dy) + dx * w, tint);
        };
        Color fade{c.r, c.g, c.b, 0};
        quad(edge(a, c, 0), edge(a, c, 1), edge(-a, c, 1), edge(-a, c, 0));
        for (double k : {-1., 1.})
            quad(edge(k * a, c, 0), edge(k * a, c, 1), edge(k * b, fade, 1), edge(k * b, fade, 0));
    }
    void circle(double x, double y, double r, Color c, double width = 1.3) {
        int n = std::clamp(int(r * 2), 14, 80);
        for (int i = 0; i < n; i++) {
            double t = i * 360 * rad / n, u = (i + 1) * 360 * rad / n;
            line(x + r * std::cos(t), y + r * std::sin(t), x + r * std::cos(u), y + r * std::sin(u), c,
                 width);
        }
    }
    void text(double x, double y, std::string_view str, double h, Color c, double anchor = 0) {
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
                    line(x + a * k, y + b * k, x + u * k, y + z * k, c, std::max(1.25, h * .118));
                a = u;
                b = z;
            }
            x += advance;
        }
    }
};
std::string fmt(const char *format, double n) {
    char buf[48];
    std::snprintf(buf, sizeof buf, format, n);
    return buf;
}
std::string metres(double n) {
    return n >= 1000 ? fmt("%.2f KM", n / 1000) : fmt("%.1f M", n);
}

void tape(Canvas &p, double x, double y, bool left, double value) {
    double k = left ? 1 : -1;
    double step = left ? (value < 80 ? 2 : value < 400 ? 10 : 100) : (std::abs(value) < 40 ? 2 : 20);
    int base = int(std::floor(value / step));
    for (int i = base - 7; i <= base + 7; ++i) {
        if (left && i < 0) continue;
        double v = y + (value / step - i) * 17;
        if (std::abs(v - y) > 113 || std::abs(v - y) < 24) continue;
        bool major = i % 5 == 0;
        p.line(x, v, x - k * (major ? 18 : 9), v, mint);
        if (major) p.text(x - k * 25, v - 4, fmt("%.0f", i * step), 9, paper, left ? 1 : 0);
    }
    double a = left ? x - 133 : x + 7;
    p.box(a, y - 21, 126, 42, glass);
    p.line(x, y - 21, x, y + 21, mint, 2.8);
    p.line(x, y, x + k * 9, y, mint, 2);
    std::string reading =
        fmt(left ? (value < 1000 ? "%.1f" : "%.0f") : (std::abs(value) < 100 ? "%+.1f" : "%+.0f"),
            std::abs(value) < .05 ? 0 : value);
    p.text(a + 63, y - 9, reading, std::min(19., 104. / reading.size()), paper, .5);
    p.text(a + 63, y - 40, left ? "ALT  M" : "V/S  M/S", 10, mint, .5);
}

void radar(Canvas &p, double x, double y, const Instruments &h) {
    p.circle(x, y, 41, hair);
    p.circle(x, y, 22, hair, 1);
    p.line(x - 47, y, x - 36, y, dim);
    p.line(x + 47, y, x + 36, y, dim);
    p.line(x, y - 46, x, y - 38, paper, 2);
    // Above the pilot on this scope is ahead of the nose. Amber is the pad.
    double k = 36 / std::max(48., std::hypot(h.padRight, h.padAhead));
    double px = x + h.padRight * k, py = y - h.padAhead * k;
    p.circle(px, py, std::max(4., padRadius * k), amber, 2);
    double dv = 34 / std::max(5., h.speed);
    p.line(x, y, x + h.driftRight * dv, y - h.driftAhead * dv, mint, 2.4);
    p.line(x - 5, y + 4, x, y - 4, paper, 2);
    p.line(x + 5, y + 4, x, y - 4, paper, 2);
}

void panel(Canvas &p, double x, double y, std::string_view title, std::string_view val, Color color) {
    p.text(x, y, title, 10, dim);
    p.text(x, y + 25, val, 17, color);
}

void dashboard(Canvas &p, double w, double h, const Scene &s) {
    const auto &a = s.hud;
    double x = w * .5, y = h - 99;
    p.box(0, y, w, 100, black);
    p.line(0, y, w, y, hair);
    p.box(x - 65, y - 8, 130, 16, black);
    radar(p, x, y + 47, a);
    panel(p, 38, y + 21, s.fine ? "FINE JETS" : "THRUST", fmt("%.0f", 100 * s.throttle) + " %",
          s.fine ? mint : amber);
    for (int i = 0; i < 20; i++)
        p.box(39 + 7 * i, y + 77, 5, 5, i < 20 * s.throttle ? (s.fine ? mint : amber) : hair);
    // Static reference for level flight near the pad.
    const double hover = mass * g / liftThrust;
    p.box(38 + 140 * hover, y + 72, 2, 14, paper);
    panel(p, x * .36, y + 21, "GROUND M/S", fmt("%.1f", a.speed), paper);
    panel(p, x * .64, y + 21, "LOAD", fmt("%.2f G", s.load), paper);
    panel(p, x + 94, y + 21, "PAD 01", metres(a.padDistance), amber);
    panel(p, x * 1.47, y + 21, "STOP DIST", a.stop ? metres(*a.stop) : "---",
          a.warning == Warning::None ? paper : alarm);
    p.text(w - 163, y + 21, "RATE  DEG/S", 10, dim);
    int j = 0;
    for (auto axis : std::array<std::pair<const char *, double>, 3>{
             {{"P", s.rates.x}, {"R", -s.rates.z}, {"Y", -s.rates.y}}}) {
        double v = y + 43 + 15 * j++;
        p.text(w - 163, v, axis.first, 9, mint);
        p.text(w - 43, v, fmt("%+.1f", std::abs(axis.second) < .05 ? 0 : axis.second), 10, paper, 1);
    }
}

void guidance(Canvas &p, double x, double y, const Scene &s) {
    const auto &a = s.hud;
    // Pitch ladder projected about the ship's forward axis.
    double f = y / .68;
    if (!s.looking) {
        double cx = x, cy = y - f * std::tan(12 * rad);
        auto rung = [&](double u, double v) {
            return std::pair{cx + u * std::cos(a.bank) - v * std::sin(a.bank),
                             cy + u * std::sin(a.bank) + v * std::cos(a.bank)};
        };
        for (int tick = -90; tick <= 90; tick += 10) {
            if (std::abs(a.pitch - tick) > 18) continue;
            for (double k : {-1., 1.}) {
                double d = f * std::tan((a.pitch - tick) * rad);
                auto [a1, b1] = rung(47 * k, d);
                auto [a2, b2] = rung((tick == 0 ? 136 : 82) * k, d);
                auto [a3, b3] = rung(47 * k, d + (tick >= 0 ? 6 : -6));
                if (b1 < 85 || b2 < 85) continue;
                p.line(a1, b1, a2, b2, tick == 0 ? mint : hair);
                p.line(a1, b1, a3, b3, tick == 0 ? mint : hair);
                if (k > 0) p.text(a2 + 8, b2 - 4, fmt("%+.0f", tick), 8, mint);
            }
        }
        p.line(x - 26, cy, x - 10, cy, paper, 2);
        p.line(x - 10, cy, x, cy + 6, paper, 2);
        p.line(x + 10, cy, x, cy + 6, paper, 2);
        p.line(x + 26, cy, x + 10, cy, paper, 2);
        p.box(x - 2, cy - 2, 4, 4, paper);
        if (s.mode == Mouse::Stick && (s.stickX || s.stickY)) {
            double u = x + s.stickX * 78, v = cy + s.stickY * 78;
            p.line(x, cy, u, v, amber);
            p.circle(u, v, 6, amber, 2);
        }
    }
    if (s.direction.z > .1) {
        double u = x + f * s.direction.x / s.direction.z;
        double v = y - f * s.direction.y / s.direction.z;
        if (v > 80 && v < 2 * y - 125 && std::abs(u - x) < x - 180) {
            p.circle(u, v, 8, mint, 2);
            p.line(u - 19, v, u - 8, v, mint, 2);
            p.line(u + 8, v, u + 19, v, mint, 2);
            p.line(u, v - 8, u, v - 15, mint, 2);
        }
    }
}

void help(Canvas &p, double x, double y) {
    p.box(x - 365, y - 242, 730, 484, black);
    p.line(x - 365, y - 242, x + 365, y - 242, mint, 3);
    p.text(x - 330, y - 205, "FLIGHT CONTROLS", 18, paper);
    constexpr const char *rows[][2] = {{"SPACE / CTRL", "LIFT 1.25G / DOWN 0.1G"},
                                       {"W / S A D", "MAIN 5.5G / JETS 0.1G"},
                                       {"WHEEL / - +", "THRUST LEVEL"},
                                       {"SHIFT", "FINE JETS AND ROTATION"},
                                       {"CLICK / ESC", "CAPTURE / RELEASE MOUSE"},
                                       {"MOUSE / Q E", "PITCH AND ROLL / YAW"},
                                       {"ARROWS", "PITCH AND ROLL"},
                                       {"M / C", "CHANGE MODE / CENTRE STICK"},
                                       {"RIGHT MOUSE / V", "LOOK AROUND / GEAR CAMERA"},
                                       {"R / P", "RESET / PAUSE"}};
    int j = 0;
    for (auto &row : rows) {
        double v = y - 157 + 27 * j++;
        p.text(x - 330, v, row[0], 11, mint);
        p.text(x - 69, v, row[1], 11, paper);
    }
    p.text(x - 330, y + 135, "LAND UNDER 3 M/S DOWN   2 M/S DRIFT   12 DEG TILT", 11, amber);
    p.text(x - 330, y + 162, "RADAR   AMBER PAD   GREEN DRIFT   NO AUTO BRAKING", 11, dim);
    p.text(x, y + 206, "H   RESUME", 11, mint, .5);
}
} // namespace

std::vector<SDL_Vertex> prepareHud(const Scene &s, Overlay ui, int width, int height) {
    float scale = std::min(width / 1180.f, height / 680.f);
    Canvas p{{}, scale};
    p.v.reserve(42000);
    double w = width / scale, h = height / scale, x = w * .5, y = h * .5;
    const auto &a = s.hud;
    bool crash = s.phase == Phase::Crashed, parked = s.phase == Phase::Parked;
    Color state = crash ? alarm : mint;
    p.box(33, 30, 6, 33, state);
    p.text(54, 30,
           crash    ? "IMPACT"
           : parked ? (a.onPad ? "ON PAD" : "LANDED")
                    : "IN FLIGHT",
           14, state);
    p.text(54, 54, ui.down ? "GEAR CAM" : "FLIGHT TEST  /  01", 9, dim);
    p.text(w - 34, 31, s.mode == Mouse::Stick ? "VIRTUAL STICK" : "MOUSE IMPULSE", 12, paper, 1);
    p.text(w - 34, 54, ui.captured ? "ESC RELEASE   H HELP" : "CLICK TO STEER   H HELP", 9, dim, 1);

    double heading = std::fmod(a.heading + 360, 360);
    for (int i = int(heading) - 22; i <= int(heading) + 22; i++) {
        double u = x + (i - heading) * 8.5;
        if (std::abs(u - x) < 34) continue;
        p.line(u, 47, u, i % 5 == 0 ? 34 : 41, i % 5 == 0 ? mint : hair);
        if (i % 10 == 0) p.text(u, 56, fmt("%03.0f", (i + 360) % 360), 9, dim, .5);
    }
    p.text(x, 32, fmt("%03.0f", std::fmod(std::round(heading), 360)), 17, mint, .5);
    p.line(x - 6, 58, x, 64, mint, 2);
    p.line(x + 6, 58, x, 64, mint, 2);
    tape(p, 172, y, true, a.clearance);
    tape(p, w - 172, y, false, a.climb);
    guidance(p, x, y, s);
    dashboard(p, w, h, s);

    auto notice = [&](std::string_view msg, Color c) {
        double width = msg.size() * 11 + 46;
        p.box(x - width * .5, h - 172, width, 34, glass);
        p.text(x, h - 160, msg, 11, c, .5);
    };
    if (ui.help)
        help(p, x, y);
    else if (ui.paused)
        notice("PAUSED   /   P TO RESUME", paper);
    else if (crash) {
        p.box(x - 290, y - 64, 580, 128, black);
        p.text(x, y - 40, a.clearance > 0.001 ? "BEACON IMPACT" : "SHIP LOST", 19, alarm, .5);
        p.text(x, y - 1,
               fmt("DOWN %.1f", s.sink) + fmt("   DRIFT %.1f", s.drift) +
                   fmt("   TILT %.1f", s.tiltAtImpact),
               12, paper, .5);
        p.text(x, y + 32, "R   RESET FLIGHT", 11, mint, .5);
    } else if (parked && !a.canLift)
        notice("INCREASE LIFT THRUST", amber);
    else if (parked)
        notice(s.sink > 0 ? "TOUCHDOWN   /   SPACE TO LIFT" : "HOLD SPACE TO LIFT OFF", mint);
    else if (a.warning == Warning::NoBraking)
        notice("NO VERTICAL BRAKING", alarm);
    else if (a.warning == Warning::TooLow)
        notice("INSUFFICIENT STOPPING DISTANCE", alarm);
    else if (a.bankTilt > safeTilt / rad && a.clearance < 50)
        notice("CHECK LANDING ANGLE", amber);
    else if (a.speed > safeDrift && a.clearance < 10 && a.climb < 0)
        notice("REDUCE DRIFT", amber);
    return std::move(p.v);
}
