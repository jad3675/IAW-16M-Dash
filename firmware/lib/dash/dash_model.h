// What the display knows right now: the latest readings and how old they are, what the link is
// doing, the lambda trace, and which warnings are up. No drawing and no hardware.
#pragma once
#include <cstdint>
#include "dash_feed.h"

namespace dash {

struct Settings {
    bool lithium = false;            // battery limits: AGM or lithium, as the voltage light has them
    bool fahrenheit = false;
    uint16_t rpmTop = 11000;         // end of the rim's scale
    uint16_t rpmShift = 10000;       // the rim flashes from here
    int16_t waterAmberC = 105, waterRedC = 115;
    float leanAmber = 1.05f, leanRed = 1.15f;
    float leanAboveDeg = 30;         // lean only counts with the throttle open at least this far
    float targetLow = 0.86f, targetHigh = 0.92f;   // the green band on the Mixture page
    uint8_t brightness = 2;          // 0 dim, 1 middle, 2 full
    uint8_t page = 0;                // Page the rider last chose

    float battAmber() const { return lithium ? 12.8f : 12.6f; }
    float battLowRed() const { return 12.0f; }
    float battHighRed() const { return lithium ? 14.8f : 15.2f; }
    /** Puts anything out of range back to its default. True if it changed something. */
    bool repair();
};

enum class Page : uint8_t { Ride, Mixture, Engine, Link, COUNT };

enum class Link : uint8_t {
    Unset,       // no box chosen yet
    Looking,     // not on the box's wifi
    Joined,      // on its wifi, no stream yet
    Listening,   // stream open, the box is not polling the ECU
    Live,        // readings arriving
};

enum class Warn : uint8_t { BatteryHigh, BatteryFlat, BatteryLow, WaterRed, WaterAmber, LeanRed, LeanAmber, EcuLost, COUNT };
bool isRed(Warn w);

struct Trace {
    static constexpr int POINTS = 60;          // half a second each: 30 seconds
    float value[POINTS];                       // oldest first; NAN where there was no reading
    int count = 0;
};

class Model : public FeedListener {
public:
    explicit Model(Settings& s) : cfg(s) {}

    // --- what happens to it -------------------------------------------------------------------
    void tick(uint32_t nowMs) { now = nowMs; age(); }
    void sample(const Reading& r) override;
    void status(const char* words) override;
    /** From the wifi side: whether a box is chosen, joined, and the stream is open. */
    void link(bool chosen, bool joined, bool streaming, int rssi);
    /** Short press. Puts warnings away if any are up; otherwise goes on a page, or back one. */
    void press(bool back = false);
    /** Long press. Steps the brightness down, or up, and round again. */
    void hold(bool up = false);
    /** True once, after a press or hold changed a setting that should be stored. */
    bool takeDirty() { bool d = dirty; dirty = false; return d; }

    // --- what the pages read ------------------------------------------------------------------
    const Reading& reading() const { return last; }
    bool haveReading() const { return got; }
    /** Milliseconds since the last sample. */
    uint32_t ageMs() const { return got ? now - lastAt : UINT32_MAX; }
    bool fresh() const { return ageMs() <= 1000; }     // draw it white
    bool alive() const { return ageMs() <= 3000; }     // draw it at all
    Link linkState() const;
    const char* boxWords() const { return words; }
    int rssi() const { return signal; }
    bool wideband(int ch) const { return ch >= 0 && ch < 2 && now - lambdaAt[ch] <= 3000 && everLambda[ch]; }
    bool everWideband(int ch) const { return everLambda[ch]; }
    const Trace& trace() const { return lambdaTrace; }
    bool shifting() const { return alive() && last.rpm >= cfg.rpmShift; }
    /** The warning to show full screen, or COUNT for none. Red before amber. */
    Warn showing() const;
    /** A red warning has been put away and is still true. */
    bool redDot() const;
    /** The page to draw: the rider's choice, unless there is nothing to show on it. */
    Page page() const;
    const Settings& settings() const { return cfg; }
    uint32_t nowMs() const { return now; }

private:
    enum class State : uint8_t { Clear, Up, Away };
    void age();
    void judge(Warn w, bool bad, uint32_t holdMs);
    void pushTrace();

    Settings& cfg;
    uint32_t now = 0;
    Reading last;
    bool got = false;
    uint32_t lastAt = 0;
    bool chosen = false, joined = false, streaming = false;
    int signal = 0;
    char words[64] = "";
    uint32_t wordsAt = 0;
    bool wasLive = false;

    bool everLambda[2] = {false, false};
    uint32_t lambdaAt[2] = {0, 0};
    Trace lambdaTrace;
    uint32_t bucketAt = 0;
    float bucketSum = 0;
    int bucketN = 0;
    bool bucketOpen = false;

    State state[int(Warn::COUNT)] = {};
    uint32_t badSince[int(Warn::COUNT)] = {};
    bool badNow[int(Warn::COUNT)] = {};
    uint32_t goodSince[int(Warn::COUNT)] = {};
    uint32_t runningSince = 0;
    bool running = false;
    bool dirty = false;
};

}  // namespace dash
