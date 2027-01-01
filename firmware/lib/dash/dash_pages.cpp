#include "dash_pages.h"

#include <cmath>
#include <cstdio>

#include "dash_qr.h"

namespace dash {

namespace {
constexpr float RIM_FROM = 135, RIM_TO = 405;      // lower left, clockwise round the top, to lower right
constexpr float PI_F = 3.14159265f;

/** White while fresh, grey when over a second old. */
Colour ink(const Model& m) { return m.fresh() ? INK : DIM; }

int shownTemp(const Model& m, int c) { return m.settings().fahrenheit ? int(std::lround(c * 9.0 / 5 + 32)) : c; }
const char* degrees(const Model& m) { return m.settings().fahrenheit ? "°F" : "°C"; }

Colour waterColour(const Model& m) {
    const Settings& s = m.settings();
    int w = m.reading().waterC;
    if (!m.fresh()) return DIM;                 // an old reading is grey whatever it says
    return w >= s.waterRedC ? RED : w >= s.waterAmberC ? AMBER : INK;
}

Colour voltsColour(const Model& m) {
    const Settings& s = m.settings();
    float v = m.reading().batteryV;
    bool running = m.reading().rpm >= 500;
    if (!m.fresh()) return DIM;
    if (v > s.battHighRed() || (running && v < s.battLowRed())) return RED;
    if (running && v < s.battAmber()) return AMBER;
    return ink(m);
}

void rim(Canvas& c, const Model& m) {
    const Settings& s = m.settings();
    auto angle = [&](float rpm) { return RIM_FROM + (RIM_TO - RIM_FROM) * std::fmin(rpm, float(s.rpmTop)) / s.rpmTop; };
    bool flash = m.shifting() && (m.nowMs() / 60) % 2 == 0;       // about eight times a second
    c.arc(RIM_FROM, RIM_TO, 214, 16, flash ? RED : FAINT);
    if (!flash) c.arc(angle(s.rpmShift), RIM_TO, 214, 16, DARK_RED);
    if (m.alive()) {
        float rpm = float(m.reading().rpm);
        if (rpm > 0 && !flash) c.arc(RIM_FROM, angle(rpm), 214, 16, ink(m));
        float a = angle(rpm) * PI_F / 180;
        c.line(CENTRE + 203 * std::cos(a), CENTRE + 203 * std::sin(a), CENTRE + 226 * std::cos(a), CENTRE + 226 * std::sin(a), 5, RED);
    }
    int step = s.rpmTop > 14000 ? 4000 : 2000;
    for (int k = 0; k <= s.rpmTop; k += step) {
        float a = angle(float(k)) * PI_F / 180;
        char t[16];
        std::snprintf(t, sizeof t, "%d", k / 1000);
        c.text(T18, CENTRE + 186 * std::cos(a), CENTRE + 186 * std::sin(a) + 6, t, DIM);
    }
}

void redDot(Canvas& c, const Model& m) {
    if (m.redDot()) c.disc(CENTRE, 104, 7, RED);
}
}  // namespace

void drawRide(Canvas& c, const Model& m) {
    const Reading& r = m.reading();
    char t[24];
    c.clear();
    rim(c, m);
    bool mixture = m.wideband(0);
    c.text(T22, CENTRE, 138, mixture ? "lambda" : "volts", DIM);
    if (mixture) std::snprintf(t, sizeof t, "%.2f", double(r.lambda[0]));
    else std::snprintf(t, sizeof t, "%.1f", double(r.batteryV));
    c.text(N150, CENTRE, 268, t, mixture ? ink(m) : voltsColour(m));

    std::snprintf(t, sizeof t, "%d", shownTemp(m, r.waterC));
    c.text(N54, 170, 330, t, waterColour(m));
    std::snprintf(t, sizeof t, "%s water", degrees(m));
    c.text(T18, 170, 356, t, DIM);
    if (mixture) {
        std::snprintf(t, sizeof t, "%.1f", double(r.batteryV));
        c.text(N54, 296, 330, t, voltsColour(m));
        c.text(T18, 296, 356, "volts", DIM);
    } else {
        std::snprintf(t, sizeof t, "%d", shownTemp(m, r.airC));
        c.text(N54, 296, 330, t, ink(m));
        std::snprintf(t, sizeof t, "%s air", degrees(m));
        c.text(T18, 296, 356, t, DIM);
    }
    c.text(T15, CENTRE, 410, "× 1000 rpm", DIM);
    redDot(c, m);
}

void drawMixture(Canvas& c, const Model& m) {
    const Reading& r = m.reading();
    const Settings& s = m.settings();
    char t[16];
    c.clear();
    c.text(T22, CENTRE, 72, "mixture", DIM);
    auto value = [&](int ch) {
        if (m.wideband(ch) && r.hasLambda[ch]) std::snprintf(t, sizeof t, "%.2f", double(r.lambda[ch]));
        else std::snprintf(t, sizeof t, "-.--");
        return t;
    };
    if (m.everWideband(1)) {
        c.text(N104, 150, 208, value(0), ink(m));
        c.text(N104, 316, 208, value(1), ink(m));
        c.text(T18, 150, 238, "input 1", DIM);
        c.text(T18, 316, 238, "input 2", DIM);
    } else {
        c.text(N150, CENTRE, 222, value(0), ink(m));
    }

    // the last 30 seconds of input 1, 0.75 at the bottom to 1.15 at the top
    const float left = 78, right = 388, bottom = 392, scale = 110 / 0.4f;
    auto y = [&](float lambda) { return bottom - (std::fmin(1.15f, std::fmax(0.75f, lambda)) - 0.75f) * scale; };
    int top = int(std::lround(y(s.targetHigh))), low = int(std::lround(y(s.targetLow)));
    c.box(int(left), top, int(right - left), low - top, GREEN, 56);
    c.dashed(left, y(1.0f), right, y(1.0f), 1, 4, 5, DIM);
    c.text(T15, right + 8, y(1.0f) + 5, "1.00", DIM, Anchor::Start);
    const Trace& tr = m.trace();
    const float stepX = (right - left) / (Trace::POINTS - 1);
    int first = Trace::POINTS - tr.count;                       // newest at the right edge
    for (int i = 1; i < tr.count; i++) {
        float a = tr.value[i - 1], b = tr.value[i];
        if (std::isnan(a) || std::isnan(b)) continue;
        c.line(left + (first + i - 1) * stepX, y(a), left + (first + i) * stepX, y(b), 3, INK);
    }
    c.text(T15, CENTRE, 424, "last 30 seconds", DIM);
    redDot(c, m);
}

void drawEngine(Canvas& c, const Model& m) {
    const Reading& r = m.reading();
    c.clear();
    c.text(T22, CENTRE, 70, "engine", DIM);
    char v[7][24];
    std::snprintf(v[0], sizeof v[0], "%d %s", shownTemp(m, r.waterC), degrees(m));
    std::snprintf(v[1], sizeof v[1], "%d %s", shownTemp(m, r.airC), degrees(m));
    std::snprintf(v[2], sizeof v[2], "%.1f V", double(r.batteryV));
    std::snprintf(v[3], sizeof v[3], "%d mmHg", r.baroMmHg);
    std::snprintf(v[4], sizeof v[4], "%.1f°", double(r.throttleDeg));
    std::snprintf(v[5], sizeof v[5], "%.2f ms", double(r.injectorMs));
    std::snprintf(v[6], sizeof v[6], "%.1f°", double(r.advanceDeg));
    static const char* const names[7] = {"water", "air", "battery", "barometer", "throttle", "injector", "advance"};
    for (int i = 0; i < 7; i++) {
        float y = 118 + i * 44;
        c.text(T22, 108, y, names[i], DIM, Anchor::Start);
        Colour col = i == 0 ? waterColour(m) : i == 2 ? voltsColour(m) : ink(m);
        c.text(N34, 362, y, v[i], col, Anchor::End);
        if (i < 6) c.box(108, int(y) + 13, 254, 1, FAINT);
    }
    redDot(c, m);
}

void drawLink(Canvas& c, const Model& m, const char* version, Holding held) {
    c.clear();
    const char* a = "";
    const char* b = "";
    const char* detail = "";
    switch (m.linkState()) {
        case Link::Unset:     a = "No box";       b = "chosen";        detail = "it needs setting up"; break;
        case Link::Looking:   a = "Looking for";  b = "the box";       detail = "is the box's wifi on?"; break;
        case Link::Joined:    a = "Found";        b = "the box";       detail = "asking for readings"; break;
        case Link::Listening: a = "Waiting for";  b = "the ECU";       detail = m.boxWords(); break;
        case Link::Live:      a = "Readings";     b = "arriving";      detail = m.boxWords(); break;
    }
    c.text(N40, CENTRE, 150, a, INK);
    c.text(N40, CENTRE, 196, b, INK);
    // three dots that step along while it waits
    int lit = m.linkState() == Link::Live ? 3 : int(m.nowMs() / 400) % 3;
    for (int i = 0; i < 3; i++) c.disc(float(CENTRE - 24 + i * 24), 240, 5, (m.linkState() == Link::Live || i == lit) ? INK : FAINT);
    c.text(T18, CENTRE, 292, detail, DIM);
    char t[48];
    if (m.linkState() >= Link::Joined) {
        std::snprintf(t, sizeof t, "signal %d dBm", m.rssi());
        c.text(T18, CENTRE, 330, t, DIM);
    }
    std::snprintf(t, sizeof t, "dash firmware %s", version);
    c.text(T18, CENTRE, 364, t, DIM);
    switch (held) {
        case Holding::No:        c.text(T15, CENTRE, 410, "hold 4 seconds for setup", DIM); break;
        case Holding::KeepGoing: c.text(T18, CENTRE, 410, "keep holding", INK); break;
        case Holding::LetGo:     c.text(T18, CENTRE, 410, "let go for setup", INK); break;
    }
}

void drawWarning(Canvas& c, const Model& m, Warn w) {
    const Reading& r = m.reading();
    const Settings& s = m.settings();
    const Colour col = isRed(w) ? RED : AMBER;
    char big[16] = "", line[40] = "";
    const char* title = "";
    const char* hint = "";
    switch (w) {
        case Warn::BatteryHigh:
            title = "battery"; std::snprintf(big, sizeof big, "%.1f", double(r.batteryV));
            std::snprintf(line, sizeof line, "volts: over %.1f", double(s.battHighRed())); hint = "check the regulator"; break;
        case Warn::BatteryFlat:
            title = "battery"; std::snprintf(big, sizeof big, "%.1f", double(r.batteryV));
            std::snprintf(line, sizeof line, "volts: under %.1f", double(s.battLowRed())); hint = "not charging"; break;
        case Warn::BatteryLow:
            title = "battery"; std::snprintf(big, sizeof big, "%.1f", double(r.batteryV));
            std::snprintf(line, sizeof line, "volts: under %.1f", double(s.battAmber())); hint = "not charging"; break;
        case Warn::WaterRed:
        case Warn::WaterAmber:
            title = "water"; std::snprintf(big, sizeof big, "%d", shownTemp(m, r.waterC));
            std::snprintf(line, sizeof line, "%s: over %d", degrees(m), shownTemp(m, w == Warn::WaterRed ? s.waterRedC : s.waterAmberC));
            hint = "running hot"; break;
        case Warn::LeanRed:
        case Warn::LeanAmber:
            title = "mixture"; std::snprintf(big, sizeof big, "%.2f", double(r.lambda[0]));
            std::snprintf(line, sizeof line, "lambda: over %.2f", double(w == Warn::LeanRed ? s.leanRed : s.leanAmber));
            hint = "lean with the throttle open"; break;
        case Warn::EcuLost:
        default:
            title = "link"; std::snprintf(line, sizeof line, "the box lost the ECU"); hint = "waiting for it to come back"; break;
    }
    c.clear();
    c.ring(226, 14, col);
    c.text(T26, CENTRE, 128, title, col);
    if (big[0]) c.text(N170, CENTRE, 270, big, INK);
    else c.text(N40, CENTRE, 240, "ECU lost", INK);
    c.text(T26, CENTRE, 318, line, INK);
    c.text(T22, CENTRE, 352, hint, DIM);
    c.text(T15, CENTRE, 408, "press to put away", DIM);
}

void drawTrial(Canvas& c, const char* version, bool ready, int seconds) {
    c.clear();
    c.ring(226, 4, AMBER);
    c.text(T18, CENTRE, 104, "new firmware", DIM);
    c.text(N54, CENTRE, 168, version, INK);
    char t[40];
    if (ready) {
        c.text(T22, CENTRE, 232, "press a button", INK);
        c.text(T22, CENTRE, 262, "to keep it", INK);
    } else {
        c.text(T22, CENTRE, 246, "starting", DIM);
    }
    std::snprintf(t, sizeof t, "%d", seconds);
    c.text(N40, CENTRE, 326, t, AMBER);
    c.text(T15, CENTRE, 362, "then the old one comes back", DIM);
    c.text(T15, CENTRE, 384, "so does turning the key off", DIM);
}

void drawSetup(Canvas& c, const char* network, const char* password, const char* address) {
    c.clear();
    c.ring(226, 4, DIM);
    char join[Qr::MAX_BYTES + 1];
    Qr code;
    if (wifiText(join, sizeof join, network, password) && code.make(join)) {
        const int unit = 6, quiet = 4, side = (Qr::N + 2 * quiet) * unit, left = CENTRE - side / 2, top = 48;
        c.box(left, top, side, side, INK);
        for (int r = 0; r < Qr::N; r++)
            for (int k = 0; k < Qr::N; k++)
                if (code.dark[r][k]) c.box(left + (quiet + k) * unit, top + (quiet + r) * unit, unit, unit, BLACK);
    } else {
        c.text(N40, CENTRE, 170, "Setup", INK);
    }
    c.text(T18, CENTRE, 298, "scan, or join", DIM);
    c.text(T22, CENTRE, 324, network, INK);
    c.text(N34, CENTRE, 360, password, INK);
    c.text(T18, CENTRE, 386, "then open", DIM);
    c.text(T22, CENTRE, 412, address, INK);
}

void draw(Canvas& c, const Model& m, const char* version, Holding held) {
    Warn w = m.showing();
    if (w != Warn::COUNT) { drawWarning(c, m, w); return; }
    switch (m.page()) {
        case Page::Ride: drawRide(c, m); break;
        case Page::Mixture: drawMixture(c, m); break;
        case Page::Engine: drawEngine(c, m); break;
        default: drawLink(c, m, version, held); break;
    }
}

}  // namespace dash
