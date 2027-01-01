// Tests for everything that does not need the board. Built and run by run_tests.py.
// With -DM16_BOX, also checks the reader against the box's own code that writes the lines.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "dash_button.h"
#include "dash_canvas.h"
#include "dash_feed.h"
#include "dash_firmware.h"
#include "dash_model.h"
#include "dash_pages.h"
#include "dash_qr.h"

#ifdef M16_BOX
#include "m16_text.h"
#endif

using namespace dash;

static int failures = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { failures++; std::printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)
static bool near(double a, double b, double tol = 1e-3) { return std::fabs(a - b) <= tol; }

static const char* GOOD = "12.345,3450,41,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412,";

struct Catch : FeedListener {
    std::vector<Reading> samples;
    std::vector<std::string> words;
    void sample(const Reading& r) override { samples.push_back(r); }
    void status(const char* w) override { words.push_back(w); }
};

static void testParse() {
    std::printf("sample lines\n");
    Reading r;
    CHECK(parseSample(GOOD, std::strlen(GOOD), r));
    CHECK(near(r.boxSeconds, 12.345) && r.rpm == 3450 && r.throttleRaw == 41 && near(r.throttleDeg, 9.2));
    CHECK(near(r.injectorMs, 2.812) && near(r.advanceDeg, 24.5) && r.waterC == 82 && r.airC == 21 && r.baroMmHg == 756);
    CHECK(near(r.batteryV, 13.81) && r.status == 0);
    CHECK(r.hasLambda[0] && near(r.lambda[0], 0.912) && !r.hasLambda[1]);
    CHECK(r.hasVolts[0] && near(r.volts[0], 2.412) && !r.hasVolts[1]);

    const char* cold = "0.010,0,8,0.0,0.000,0.0,-12,-9,741,11.62,1F,,,-0.004,";
    CHECK(parseSample(cold, std::strlen(cold), r) && r.waterC == -12 && r.airC == -9 && r.status == 0x1F && near(r.volts[0], -0.004));

    // every way a line can be wrong leaves the reading alone
    Reading keep;
    keep.rpm = 777;
    const char* bad[] = {
        "", "12.345,3450", "12.345,3450,41,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412",            // short
        "12.345,3450,41,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412,,",                              // long
        "12.345,34x0,41,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412,",                               // a letter
        "12.345,3450,41,9.2,2.812,24.5,82,21,756,13.81,0,0.912,,2.412,",                                // status not two digits
        "12.345,3450,41,9.2,2.812,24.5,82,21,756,13.81,GG,0.912,,2.412,",
        "12.345,99999,41,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412,",                              // out of range
        "12.345,3450,41,9.2,2.812,24.5,82,21,756,31.81,00,0.912,,2.412,",
        "12.345,3450,41,9.2,2.812,24.5,82,21,756,13.81,00,9.912,,2.412,",
        "12.345,3450,41,9.2,2.812,24.5,82.5,21,756,13.81,00,0.912,,2.412,",                             // a whole number with a point
        "12.345,3450,,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412,",                                 // an empty column that may not be
        "12.345,3450,41,9.2,2.8.12,24.5,82,21,756,13.81,00,0.912,,2.412,",
        "1e3,3450,41,9.2,2.812,24.5,82,21,756,13.81,00,0.912,,2.412,",
    };
    for (const char* b : bad) { CHECK(!parseSample(b, std::strlen(b), keep)); CHECK(keep.rpm == 777); }
}

static void testFeed() {
    std::printf("event stream\n");
    Catch got;
    Feed feed(got);
    std::string stream = std::string("retry: 2000\n\n") + "data: " + GOOD + "\n\n" + "event: status\ndata: waiting for the ECU\n\n" +
                         "data: " + GOOD + "\r\n\r\n" + ": a comment\n\n" + "event: other\ndata: " + GOOD + "\n\n" + "data: rubbish\n\n";
    // the same bytes whole, and one at a time
    for (int pass = 0; pass < 2; pass++) {
        got.samples.clear(); got.words.clear();
        feed.reset(); feed.samples = feed.rejected = 0;
        if (pass == 0) feed.push(stream.data(), stream.size());
        else for (char c : stream) feed.push(&c, 1);
        CHECK(got.samples.size() == 2);
        CHECK(got.words.size() == 1 && got.words[0] == "waiting for the ECU");
        CHECK(feed.samples == 2 && feed.rejected == 2);
    }
    // a line far too long is dropped, and what follows still reads
    got.samples.clear();
    feed.reset();
    std::string longLine = "data: " + std::string(1000, '7') + "\n\n" + "data: " + GOOD + "\n\n";
    feed.push(longLine.data(), longLine.size());
    CHECK(got.samples.size() == 1);
    // half an event, then a reconnect
    feed.push("data: 12.3", 10);
    feed.reset();
    std::string again = std::string("data: ") + GOOD + "\n\n";
    feed.push(again.data(), again.size());
    CHECK(got.samples.size() == 2);
}

static Reading base() {
    Reading r;
    parseSample(GOOD, std::strlen(GOOD), r);
    return r;
}

/** Feeds `r` every 33 ms for `ms`. */
static void run(Model& m, uint32_t& t, const Reading& r, uint32_t ms) {
    for (uint32_t end = t + ms; t < end; t += 33) { m.tick(t); m.sample(r); }
    m.tick(t);
}

static void testModel() {
    std::printf("ages and link\n");
    Settings s;
    Model m(s);
    uint32_t t = 1000;
    m.tick(t);
    CHECK(m.linkState() == Link::Unset && m.page() == Page::Link && !m.alive());
    m.link(true, false, false, 0);
    CHECK(m.linkState() == Link::Looking);
    m.link(true, true, false, -60);
    CHECK(m.linkState() == Link::Joined);
    m.link(true, true, true, -60);
    m.status("waiting for the ECU");
    CHECK(m.linkState() == Link::Listening && !std::strcmp(m.boxWords(), "waiting for the ECU"));
    m.sample(base());
    CHECK(m.linkState() == Link::Live && m.fresh() && m.alive() && m.page() == Page::Ride);
    m.tick(t += 1001);
    CHECK(!m.fresh() && m.alive());
    m.tick(t += 2000);
    CHECK(!m.alive() && m.page() == Page::Link && m.linkState() == Link::Listening);
    m.link(true, true, false, -60);
    CHECK(m.boxWords()[0] == 0);                    // a closed stream's words are dropped

    std::printf("pages and brightness\n");
    m.link(true, true, true, -60);
    run(m, t, base(), 200);
    CHECK(m.page() == Page::Ride);
    m.press(); CHECK(m.page() == Page::Mixture && m.takeDirty() && !m.takeDirty());
    m.press(); CHECK(m.page() == Page::Engine);
    m.press(); CHECK(m.page() == Page::Link);
    m.press(); CHECK(m.page() == Page::Ride);
    CHECK(s.brightness == 2);
    m.hold(); CHECK(s.brightness == 1);
    m.hold(); CHECK(s.brightness == 0);
    m.hold(); CHECK(s.brightness == 2);
}

static void testWarnings() {
    std::printf("warnings\n");
    Settings s;
    Model m(s);
    uint32_t t = 1000;
    m.link(true, true, true, -60);
    Reading r = base();
    run(m, t, r, 6000);
    CHECK(m.showing() == Warn::COUNT);

    // over-voltage: up after a second, put away by a press, stays away while it lasts, returns after recovering
    r.batteryV = 15.4f;
    run(m, t, r, 500);
    CHECK(m.showing() == Warn::COUNT);
    run(m, t, r, 700);
    CHECK(m.showing() == Warn::BatteryHigh && isRed(m.showing()));
    uint8_t pageBefore = s.page;
    m.press();
    CHECK(m.showing() == Warn::COUNT && s.page == pageBefore && m.redDot());
    run(m, t, r, 5000);
    CHECK(m.showing() == Warn::COUNT && m.redDot());
    r.batteryV = 13.8f;
    run(m, t, r, 2500);
    CHECK(!m.redDot());
    r.batteryV = 15.4f;
    run(m, t, r, 1200);
    CHECK(m.showing() == Warn::BatteryHigh);
    r.batteryV = 13.8f;
    run(m, t, r, 2500);
    CHECK(m.showing() == Warn::COUNT);

    // a blip shorter than the hold time never shows
    r.batteryV = 15.4f; run(m, t, r, 300);
    r.batteryV = 13.8f; run(m, t, r, 3000);
    CHECK(m.showing() == Warn::COUNT);

    // low battery: amber, only with the engine running and settled; red wins over amber
    r.batteryV = 12.3f;
    run(m, t, r, 6000);
    CHECK(m.showing() == Warn::BatteryLow && !isRed(m.showing()));
    r.waterC = 118;
    run(m, t, r, 1200);
    CHECK(m.showing() == Warn::WaterRed);
    r.waterC = 82; r.batteryV = 13.8f;
    run(m, t, r, 3000);
    CHECK(m.showing() == Warn::COUNT);

    {   // engine stopped, key on, 11.9 V: no warning; and none in the first seconds after starting
        Settings s2; Model m2(s2); uint32_t t2 = 1000;
        m2.link(true, true, true, -60);
        Reading q = base(); q.rpm = 0; q.batteryV = 11.9f;
        run(m2, t2, q, 8000);
        CHECK(m2.showing() == Warn::COUNT);
        q.rpm = 1100; q.batteryV = 11.5f;
        run(m2, t2, q, 4000);
        CHECK(m2.showing() == Warn::COUNT);
        run(m2, t2, q, 5000);
        CHECK(m2.showing() == Warn::BatteryFlat);
    }

    // lithium has its own limits
    s.lithium = true;
    r.batteryV = 15.0f;
    run(m, t, r, 1200);
    CHECK(m.showing() == Warn::BatteryHigh);
    s.lithium = false;
    r.batteryV = 13.8f;
    run(m, t, r, 2500);

    // lean only counts with the throttle open
    r.lambda[0] = 1.20f; r.throttleDeg = 5;
    run(m, t, r, 3000);
    CHECK(m.showing() == Warn::COUNT);
    r.throttleDeg = 45;
    run(m, t, r, 1200);
    CHECK(m.showing() == Warn::LeanRed);
    r.hasLambda[0] = false;                         // no reading is not a lean reading
    run(m, t, r, 2500);
    CHECK(m.showing() == Warn::COUNT);
    r = base();

    // readings stop: the engine warnings go, and "ECU lost" comes up only if the box says so
    r.waterC = 120;
    run(m, t, r, 1200);
    CHECK(m.showing() == Warn::WaterRed);
    m.tick(t += 3500);
    CHECK(m.showing() == Warn::COUNT && m.page() == Page::Link);
    m.status("ECU lost");
    m.tick(t += 100);
    CHECK(m.showing() == Warn::EcuLost && !isRed(m.showing()));
    m.press();
    CHECK(m.showing() == Warn::COUNT);
    m.status("polling");
    run(m, t, base(), 2500);
    CHECK(m.showing() == Warn::COUNT && m.linkState() == Link::Live);

    std::printf("shift point and trace\n");
    r = base(); r.rpm = 9999; run(m, t, r, 100); CHECK(!m.shifting());
    r.rpm = 10000; run(m, t, r, 100); CHECK(m.shifting());
    Settings s3; Model m3(s3); uint32_t t3 = 1000;
    r = base(); r.lambda[0] = 0.90f;
    run(m3, t3, r, 40000);
    CHECK(m3.trace().count == Trace::POINTS && near(m3.trace().value[Trace::POINTS - 1], 0.90, 0.001));
    r.hasLambda[0] = false;
    run(m3, t3, r, 1200);
    CHECK(std::isnan(m3.trace().value[Trace::POINTS - 1]));
    CHECK(m3.everWideband(0) && !m3.everWideband(1));
    m3.tick(t3 += 4000);
    CHECK(!m3.wideband(0));
}

static void testSettings() {
    std::printf("settings\n");
    Settings s;
    CHECK(!s.repair());
    s.rpmTop = 100; s.rpmShift = 60000; s.waterAmberC = 300; s.waterRedC = 10; s.leanAmber = NAN; s.leanRed = 0.5f;
    s.targetLow = 5; s.targetHigh = 0; s.brightness = 9; s.page = 77; s.leanAboveDeg = -4;
    CHECK(s.repair());
    Settings d;
    CHECK(s.rpmTop == d.rpmTop && s.rpmShift == d.rpmShift && s.waterAmberC == d.waterAmberC && s.waterRedC > s.waterAmberC);
    CHECK(near(s.leanAmber, d.leanAmber) && s.leanRed > s.leanAmber && s.targetHigh > s.targetLow && s.brightness == 2 && s.page == 0);
    CHECK(!s.repair());
    CHECK(near(Settings().battAmber(), 12.6) && near(Settings().battHighRed(), 15.2));
    s = Settings(); s.lithium = true;
    CHECK(near(s.battAmber(), 12.8) && near(s.battHighRed(), 14.8));
}

static int lit(Colour* px, int x0, int y0, int x1, int y1) {
    int n = 0;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if (px[y * SIZE + x]) n++;
    return n;
}

static void testCanvas() {
    std::printf("drawing\n");
    static Colour px[SIZE * SIZE];
    Canvas c(px);
    c.clear();
    CHECK(lit(px, 0, 0, SIZE, SIZE) == 0);
    // text: width matches what is drawn, anchors move it, unknown characters are skipped
    int w = Canvas::width(N54, "13.8");
    CHECK(w > 40 && w < 120 && Canvas::width(N54, "13.8x") == w && Canvas::width(T18, "°C") > Canvas::width(T18, "C"));
    c.text(N54, 233, 233, "13.8", INK, Anchor::Start);
    CHECK(lit(px, 0, 0, 228, SIZE) == 0 && lit(px, 233, 180, 233 + w + 8, 240) > 300);
    c.clear();
    c.text(N54, 233, 233, "13.8", INK, Anchor::End);
    CHECK(lit(px, 240, 0, SIZE, SIZE) == 0 && lit(px, 233 - w - 8, 180, 233, 240) > 300);
    // an arc from three o'clock to six lights only the lower right quarter
    c.clear();
    c.arc(0, 90, 200, 10, INK);
    CHECK(lit(px, 0, 0, 230, SIZE) == 0 && lit(px, 0, 0, SIZE, 230) == 0 && lit(px, 233, 233, SIZE, SIZE) > 2500);
    // the rim's sweep leaves the bottom open
    c.clear();
    c.arc(135, 405, 214, 16, INK);
    CHECK(px[(233 + 214) * SIZE + 233] == 0 && px[(233 - 214) * SIZE + 233] != 0 && px[233 * SIZE + 233 - 214] != 0 && px[233 * SIZE + 233 + 214] != 0);
    // a full ring, and nothing drawn off the edge does harm
    c.clear();
    c.ring(226, 14, RED);
    CHECK(px[(233 + 226) * SIZE + 233] == RED);
    c.line(-50, -50, 600, 600, 9, INK);
    c.disc(470, 470, 30, INK);
    c.text(N170, 460, 30, "888", INK);
    c.box(-10, -10, 20, 20, GREEN, 128);
    // the burn-in shift moves the picture
    c.clear();
    c.shift(3, -2);
    c.disc(100, 100, 2, INK);
    CHECK(px[98 * SIZE + 103] == INK && px[100 * SIZE + 100] == 0);
    c.shift(0, 0);

    // every page draws from every state without touching memory it should not
    Settings s;
    Model m(s);
    uint32_t t = 1000;
    for (int state = 0; state < 4; state++) {
        m.link(state > 0, state > 1, state > 2, -55);
        m.tick(t += 500);
        draw(c, m, "0.3");
        CHECK(lit(px, 0, 0, SIZE, SIZE) > 1000);
    }
    Reading r = base();
    for (int p = 0; p < 4; p++) {
        run(m, t, r, 700);
        draw(c, m, "0.3");
        CHECK(lit(px, 0, 0, SIZE, SIZE) > 1500);
        m.press();
    }
    for (int w2 = 0; w2 < int(Warn::COUNT); w2++) { drawWarning(c, m, Warn(w2)); CHECK(px[(233 + 226) * SIZE + 233] != 0); }
    drawSetup(c, "16M Dash", "4827-1946", "192.168.4.1");
    CHECK(lit(px, 100, 240, 366, 275) > 500);
    // an old reading is never drawn in a warning colour
    r.waterC = 130; r.batteryV = 16;
    run(m, t, r, 100);
    m.tick(t += 1500);
    drawEngine(c, m);
    bool coloured = false;
    for (int i = 0; i < SIZE * SIZE; i++) if (px[i] == RED || px[i] == AMBER) coloured = true;
    CHECK(!coloured);
}

/** Holds the button for `ms`, sampled every 5 ms, and returns the events seen; `down` ones in `during`. */
static ButtonEvent hold(Button& b, uint32_t& t, uint32_t ms, bool link, ButtonEvent& during) {
    during = ButtonEvent::None;
    for (uint32_t end = t + ms; t < end; t += 5) { ButtonEvent e = b.update(t, true, link); if (e != ButtonEvent::None) during = e; }
    ButtonEvent after = ButtonEvent::None;
    for (uint32_t end = t + 200; t < end; t += 5) { ButtonEvent e = b.update(t, false, link); if (e != ButtonEvent::None) after = e; }
    return after;
}

static void testButton() {
    std::printf("button\n");
    Button b; uint32_t t = 1000; ButtonEvent d;
    CHECK(hold(b, t, 100, false, d) == ButtonEvent::Press && d == ButtonEvent::None);
    CHECK(hold(b, t, 900, false, d) == ButtonEvent::None && d == ButtonEvent::Hold);     // counts while still held
    CHECK(hold(b, t, 9000, false, d) == ButtonEvent::None && d == ButtonEvent::Hold);    // never setup off the Link page
    CHECK(hold(b, t, 100, true, d) == ButtonEvent::Press && d == ButtonEvent::None);
    CHECK(hold(b, t, 900, true, d) == ButtonEvent::Hold && d == ButtonEvent::None);      // waits for the release
    CHECK(hold(b, t, 3900, true, d) == ButtonEvent::Hold);
    CHECK(hold(b, t, 4100, true, d) == ButtonEvent::Setup && d == ButtonEvent::None);    // only once let go
    CHECK(b.holding() == Holding::No);
    b.update(t, true, true); CHECK(b.holding() == Holding::No);
    b.update(t + 1000, true, true); CHECK(b.holding() == Holding::KeepGoing);
    b.update(t + 4000, true, true); CHECK(b.holding() == Holding::LetGo);
    // readings arrive while it is held: it is an ordinary hold again
    CHECK(b.update(t + 4100, true, false) == ButtonEvent::Hold && b.holding() == Holding::No);
    CHECK(b.update(t + 4200, false, false) == ButtonEvent::None);
    // contact bounce is one press
    t += 10000; int presses = 0;
    for (int i = 0; i < 400; i++, t++) {
        bool down = i < 100 ? (i < 10 ? i % 2 == 0 : true) : i < 110 ? i % 2 == 1 : false;
        if (b.update(t, down, false) == ButtonEvent::Press) presses++;
    }
    CHECK(presses == 1);
}

static void testBothButtons() {
    std::printf("both buttons\n");
    Settings s; Model m(s); m.tick(1);
    m.press(true); CHECK(s.page == uint8_t(Page::Link));          // back from the first is the last
    m.press(true); CHECK(s.page == uint8_t(Page::Engine));
    m.press();     CHECK(s.page == uint8_t(Page::Link));
    m.press();     CHECK(s.page == uint8_t(Page::Ride));
    CHECK(s.brightness == 2);
    m.hold();      CHECK(s.brightness == 1);
    m.hold(true);  CHECK(s.brightness == 2);
    m.hold(true);  CHECK(s.brightness == 0);
    CHECK(m.takeDirty());
}

static void testFirmwareCheck() {
    std::printf("firmware file\n");
    using V = FirmwareCheck::Verdict;
    std::string good(4000, '\0');
    good[0] = char(0xE9); good[32] = 0x32; good[33] = 0x54; good[34] = char(0xCD); good[35] = char(0xAB);
    std::string other = good, full = good;
    good.replace(1500, 23, "<h1>16M Dash setup</h1>");
    full[32] = 0; full.replace(1500, 23, "<h1>16M Dash setup</h1>");
    auto judge = [](const std::string& f, size_t piece) {
        FirmwareCheck c;
        for (size_t i = 0; i < f.size(); i += piece) c.push(reinterpret_cast<const uint8_t*>(f.data()) + i, std::min(piece, f.size() - i));
        return c.verdict();
    };
    for (size_t piece : {1u, 7u, 1436u, 4000u}) {
        CHECK(judge(good, piece) == V::Ok);
        CHECK(judge(other, piece) == V::NotDash);
        CHECK(judge(full, piece) == V::NotPlain);
        CHECK(judge("<html>not firmware</html> and some more text after it", piece) == V::NotFirmware);
        CHECK(judge("", piece) == V::NotFirmware);
    }
    std::string twice = good; twice.replace(1488, 12, "<h1>16M Das<");   // a near miss right before it
    twice.replace(1499, 23, "<h1>16M Dash setup</h1>");
    CHECK(judge(twice, 11) == V::Ok);
}

static void testQr() {
    std::printf("wifi code\n");
    char out[43];
    CHECK(wifiText(out, sizeof out, "16M Dash", "4827-1946") && !std::strcmp(out, "WIFI:T:WPA;S:16M Dash;P:4827-1946;;"));
    CHECK(wifiText(out, sizeof out, "a;b", "c\\d") && !std::strcmp(out, "WIFI:T:WPA;S:a\\;b;P:c\\\\d;;"));
    CHECK(!wifiText(out, sizeof out, "a network name that is too long", "4827-1946"));
    Qr q;
    CHECK(!q.make("") && !q.make("0123456789012345678901234567890123456789012"));
    CHECK(q.make("012345678901234567890123456789012345678901"));
    // the whole pattern, as a checksum: it was compared square by square with another encoder's
    CHECK(q.make("WIFI:T:WPA;S:16M Dash;P:4827-1946;;"));
    uint32_t h = 2166136261u;
    for (auto& row : q.dark) for (bool d : row) h = (h ^ uint32_t(d)) * 16777619u;
    CHECK(h == 0xB73E56BFu);
}

#ifdef M16_BOX
/** The box's own code writes a line; this reads it back and gets the box's own scaled values. */
static void testAgainstBox() {
    std::printf("against the box's firmware\n");
    for (int k = 0; k < 400; k++) {
        m16::Snapshot s;
        s.polling = true;
        s.stampUs = uint64_t(k) * 33333 + 1234567;
        s.revWord = uint16_t(1200 + k * 37);
        s.injWord = uint16_t(500 + k * 11);
        s.tps = uint8_t(k * 3);
        s.advance = uint8_t(k);
        s.water = uint8_t(40 + k % 150);
        s.air = uint8_t(30 + k % 90);
        s.baro = uint8_t(200 + k % 50);
        s.battery = uint8_t(150 + k % 100);
        s.fgstat = uint8_t(k * 7);
        s.analogValid = uint8_t(k % 4);
        s.mv[0] = int16_t(k * 12 - 50); s.mv[1] = int16_t(4800 - k * 9);
        s.lambda1000[0] = uint16_t(k % 5 == 0 ? 0 : 700 + k); s.lambda1000[1] = uint16_t(1300 - k);
        char line[200];
        size_t n = m16::text::line(s, line, sizeof line);
        CHECK(n > 0);
        Reading r;
        bool ok = parseSample(line, n, r);
        CHECK(ok);
        if (!ok) { std::printf("    %s\n", line); continue; }
        CHECK(r.rpm == int(m16::scale::rpm(s.revWord)) && r.throttleRaw == s.tps);
        CHECK(near(r.throttleDeg, m16::scale::throttleTenthsDeg(s.tps) / 10.0, 0.051));
        CHECK(near(r.injectorMs, m16::scale::injectorUs(s.injWord) / 1000.0));
        CHECK(near(r.advanceDeg, m16::scale::advanceTenths(s.advance) / 10.0, 0.051));
        CHECK(r.waterC == m16::scale::tempC(s.water) && r.airC == m16::scale::tempC(s.air) && r.baroMmHg == int(m16::scale::baroMmHg(s.baro)));
        CHECK(near(r.batteryV, m16::scale::batteryMv(s.battery) / 1000.0, 0.0101) && r.status == s.fgstat);
        for (int ch = 0; ch < 2; ch++) {
            bool have = (s.analogValid >> ch) & 1;
            CHECK(r.hasVolts[ch] == have);
            CHECK(r.hasLambda[ch] == (have && s.lambda1000[ch] != 0));
            if (r.hasLambda[ch]) CHECK(near(r.lambda[ch], s.lambda1000[ch] / 1000.0));
            if (r.hasVolts[ch]) CHECK(near(r.volts[ch], s.mv[ch] / 1000.0));
        }
    }
    // the status words the Link page and the "ECU lost" warning depend on
    CHECK(std::string(m16::text::COLUMNS) == "time_s,rpm,tps_raw,tps_deg,inj_ms,advance_deg,water_c,air_c,baro_mmhg,battery_v,fgstat_hex,lambda_1,lambda_2,wb1_v,wb2_v");
}
#endif

int main() {
    testParse();
    testFeed();
    testModel();
    testWarnings();
    testSettings();
    testCanvas();
    testButton();
    testBothButtons();
    testFirmwareCheck();
    testQr();
#ifdef M16_BOX
    testAgainstBox();
#else
    std::printf("against the box's firmware: SKIPPED, no box repo given\n");
#endif
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
