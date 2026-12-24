// Reads the box's /events stream: server-sent events, one line of text for each sample and a
// status line once a second. See docs/firmware.md, and m16_text.h in the box's firmware, which
// writes what this reads.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dash {

struct Reading {
    double boxSeconds = 0;       // the box's clock
    int rpm = 0;
    int throttleRaw = 0;
    float throttleDeg = 0, injectorMs = 0, advanceDeg = 0;
    int waterC = 0, airC = 0, baroMmHg = 0;
    float batteryV = 0;
    uint8_t status = 0;          // the ECU's status byte
    bool hasLambda[2] = {false, false};
    float lambda[2] = {0, 0};
    bool hasVolts[2] = {false, false};
    float volts[2] = {0, 0};     // at the wideband controller's output
};

/** Turns one sample line into a reading. False, and `out` untouched, if anything about it is wrong. */
bool parseSample(const char* line, size_t len, Reading& out);

class FeedListener {
public:
    virtual ~FeedListener() = default;
    virtual void sample(const Reading& r) = 0;
    /** The box's own words for what it is doing, e.g. "waiting for the ECU". */
    virtual void status(const char* words) = 0;
};

class Feed {
public:
    explicit Feed(FeedListener& to) : listener(to) {}
    /** Bytes as they arrive, in any pieces. */
    void push(const char* data, size_t len);
    /** Forget a half-read event, e.g. after reconnecting. */
    void reset();

    uint32_t samples = 0, rejected = 0;

private:
    void endLine();
    void dispatch();
    FeedListener& listener;
    char line[256];
    size_t used = 0;
    bool tooLong = false;
    char data[256];
    size_t dataLen = 0;
    bool haveData = false, isStatus = false, bad = false;
};

}  // namespace dash
