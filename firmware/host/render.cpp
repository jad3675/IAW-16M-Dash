// Draws each page from made-up readings and writes it as a picture: pages/NAME.ppm.
// run_tests.py --pictures turns them into the PNGs in docs/screens.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "dash_canvas.h"
#include "dash_model.h"
#include "dash_pages.h"

using namespace dash;

static Colour px[SIZE * SIZE];

static void save(const std::string& dir, const char* name) {
    std::string path = dir + "/" + name + ".ppm";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::printf("cannot write %s\n", path.c_str()); std::exit(1); }
    std::fprintf(f, "P6\n%d %d\n255\n", SIZE, SIZE);
    for (int i = 0; i < SIZE * SIZE; i++) {
        Colour c = px[i];
        unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}

static Reading reading() {
    Reading r;
    r.rpm = 5200; r.throttleRaw = 41; r.throttleDeg = 9.2f; r.injectorMs = 2.81f; r.advanceDeg = 24.5f;
    r.waterC = 82; r.airC = 21; r.baroMmHg = 756; r.batteryV = 13.8f;
    r.hasLambda[0] = r.hasLambda[1] = true; r.lambda[0] = 0.91f; r.lambda[1] = 0.94f;
    return r;
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : ".";
    Canvas c(px);

    {   // a ride with two widebands: 40 seconds of it, with one lean moment, so the trace is full
        Settings s; Model m(s); uint32_t t = 1000;
        m.link(true, true, true, -58);
        m.status("polling");
        Reading r = reading();
        for (int i = 0; i < 1200; i++, t += 33) {
            float wobble = 0.012f * std::sin(i * 0.11f) + 0.008f * std::sin(i * 0.37f);
            r.lambda[0] = 0.90f + wobble + (i > 900 && i < 960 ? 0.07f * std::sin((i - 900) * 3.14159f / 60) : 0);
            m.tick(t); m.sample(r);
        }
        r = reading(); m.tick(t); m.sample(r);
        drawRide(c, m); save(dir, "ride");
        drawMixture(c, m); save(dir, "mixture");
        drawEngine(c, m); save(dir, "engine");
        r.batteryV = 15.4f;
        for (int i = 0; i < 40; i++, t += 33) { m.tick(t); m.sample(r); }
        draw(c, m, "0.3"); save(dir, "warning");
        m.press();
        m.tick(t); m.sample(r);
        drawRide(c, m); save(dir, "ride-put-away");
        r.rpm = 10300; r.batteryV = 13.8f;
        for (int i = 0; i < 80; i++, t += 33) { m.tick(t); m.sample(r); }
        t += 120 - t % 120;                             // a moment when the flash is on
        m.tick(t); m.sample(r);
        drawRide(c, m); save(dir, "ride-shift");
    }
    {   // no wideband: volts in the middle
        Settings s; Model m(s); uint32_t t = 1000;
        m.link(true, true, true, -58);
        Reading r = reading(); r.hasLambda[0] = r.hasLambda[1] = false; r.rpm = 1150; r.batteryV = 12.4f;
        for (int i = 0; i < 300; i++, t += 33) { m.tick(t); m.sample(r); }
        drawRide(c, m); save(dir, "ride-no-wideband");
        s.fahrenheit = true;
        drawEngine(c, m); save(dir, "engine-fahrenheit");
        m.tick(t += 1500);
        drawRide(c, m); save(dir, "ride-stale");
        r.waterC = 108; m.tick(t); m.sample(r);
        for (int i = 0; i < 40; i++, t += 33) { m.tick(t); m.sample(r); }
        draw(c, m, "0.3"); save(dir, "warning-amber");
    }
    {   // the link page in each state
        Settings s; Model m(s);
        m.tick(1000);
        drawLink(c, m, "0.3"); save(dir, "link-unset");
        m.link(true, false, false, 0);
        drawLink(c, m, "0.3"); save(dir, "link");
        m.link(true, true, true, -61); m.status("waiting for the ECU");
        drawLink(c, m, "0.3"); save(dir, "link-waiting");
        drawLink(c, m, "0.3", Holding::LetGo); save(dir, "link-let-go");
        m.sample(reading()); m.tick(1100);
        m.tick(5000); m.status("ECU lost"); m.tick(5100);
        draw(c, m, "0.3"); save(dir, "warning-ecu-lost");
    drawTrial(c, "0.3", true, 168); save(dir, "trial");
        drawSetup(c, "16M Dash", "4827-1946", "192.168.4.1"); save(dir, "setup");
    }
    return 0;
}
