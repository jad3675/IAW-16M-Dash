#include "dash_model.h"

#include <cmath>
#include <cstring>

namespace dash {

namespace {
constexpr uint32_t CLEAR_MS = 2000;       // a reading has to be back in range this long before its warning can return
constexpr int RUNNING_RPM = 500;
constexpr uint32_t SETTLE_MS = 5000;      // after the engine starts, before a low battery counts
}

bool Settings::repair() {
    Settings d;
    bool changed = false;
    auto fix = [&](bool bad, auto& field, auto value) { if (bad) { field = value; changed = true; } };
    fix(rpmTop < 4000 || rpmTop > 20000, rpmTop, d.rpmTop);
    fix(rpmShift < 2000 || rpmShift > rpmTop, rpmShift, rpmTop < d.rpmShift ? rpmTop : d.rpmShift);
    fix(waterAmberC < 60 || waterAmberC > 150, waterAmberC, d.waterAmberC);
    fix(waterRedC < waterAmberC || waterRedC > 160, waterRedC, int16_t(waterAmberC + 10));
    fix(!(leanAmber >= 0.8f && leanAmber <= 1.5f), leanAmber, d.leanAmber);
    fix(!(leanRed >= leanAmber && leanRed <= 1.6f), leanRed, leanAmber + 0.1f);
    fix(!(leanAboveDeg >= 0 && leanAboveDeg <= 90), leanAboveDeg, d.leanAboveDeg);
    fix(!(targetLow >= 0.6f && targetLow < 1.2f), targetLow, d.targetLow);
    fix(!(targetHigh > targetLow && targetHigh <= 1.3f), targetHigh, targetLow + 0.06f);
    fix(brightness > 2, brightness, d.brightness);
    fix(page >= uint8_t(Page::COUNT), page, d.page);
    return changed;
}

bool isRed(Warn w) { return w == Warn::BatteryHigh || w == Warn::BatteryFlat || w == Warn::WaterRed || w == Warn::LeanRed; }

void Model::link(bool c, bool j, bool s, int rssi) {
    chosen = c; joined = j; signal = rssi;
    if (streaming && !s) words[0] = 0;       // the stream closed: its last words are no longer true
    streaming = s;
}

Link Model::linkState() const {
    if (!chosen) return Link::Unset;
    if (!joined) return Link::Looking;
    if (!streaming) return Link::Joined;
    return alive() ? Link::Live : Link::Listening;
}

void Model::status(const char* w) {
    std::strncpy(words, w, sizeof words - 1);
    words[sizeof words - 1] = 0;
    wordsAt = now;
}

void Model::sample(const Reading& r) {
    last = r;
    got = true;
    lastAt = now;
    wasLive = true;
    for (int ch = 0; ch < 2; ch++)
        if (r.hasLambda[ch]) { everLambda[ch] = true; lambdaAt[ch] = now; }

    // the trace: the mean of input 1 over each half second
    if (!bucketOpen) { bucketOpen = true; bucketAt = now; bucketSum = 0; bucketN = 0; }
    if (r.hasLambda[0]) { bucketSum += r.lambda[0]; bucketN++; }

    bool nowRunning = r.rpm >= RUNNING_RPM;
    if (nowRunning && !running) runningSince = now;
    running = nowRunning;
    bool settled = running && now - runningSince >= SETTLE_MS;

    judge(Warn::BatteryHigh, r.batteryV > cfg.battHighRed(), 1000);
    judge(Warn::BatteryFlat, settled && r.batteryV < cfg.battLowRed(), 3000);
    judge(Warn::BatteryLow, settled && r.batteryV < cfg.battAmber() && r.batteryV >= cfg.battLowRed(), 5000);
    judge(Warn::WaterRed, r.waterC >= cfg.waterRedC, 1000);
    judge(Warn::WaterAmber, r.waterC >= cfg.waterAmberC && r.waterC < cfg.waterRedC, 1000);
    bool loaded = r.hasLambda[0] && r.throttleDeg >= cfg.leanAboveDeg;
    judge(Warn::LeanRed, loaded && r.lambda[0] > cfg.leanRed, 1000);
    judge(Warn::LeanAmber, loaded && r.lambda[0] > cfg.leanAmber && r.lambda[0] <= cfg.leanRed, 1000);
}

void Model::judge(Warn w, bool bad, uint32_t holdMs) {
    int i = int(w);
    if (bad) {
        if (!badNow[i]) { badNow[i] = true; badSince[i] = now; }
        if (state[i] == State::Clear && now - badSince[i] >= holdMs) state[i] = State::Up;
    } else {
        if (badNow[i]) { badNow[i] = false; goodSince[i] = now; }
        if (state[i] != State::Clear && now - goodSince[i] >= CLEAR_MS) state[i] = State::Clear;
    }
}

void Model::age() {
    if (bucketOpen && now - bucketAt >= 500) pushTrace();
    // the box says "ECU lost" in words; it counts only once readings have been seen
    bool lost = streaming && wasLive && !alive() && !std::strcmp(words, "ECU lost");
    judge(Warn::EcuLost, lost, 0);
    if (!alive()) {
        // nothing else can be judged without readings: let those warnings go
        for (int i = 0; i < int(Warn::COUNT); i++)
            if (Warn(i) != Warn::EcuLost) { state[i] = State::Clear; badNow[i] = false; }
        running = false;
        if (bucketOpen) pushTrace();
        bucketOpen = false;
    }
}

void Model::pushTrace() {
    float v = bucketN ? bucketSum / bucketN : NAN;
    Trace& t = lambdaTrace;
    if (t.count == Trace::POINTS) std::memmove(t.value, t.value + 1, sizeof(float) * (Trace::POINTS - 1));
    else t.count++;
    t.value[t.count - 1] = v;
    bucketAt = now;
    bucketSum = 0;
    bucketN = 0;
}

Warn Model::showing() const {
    Warn amber = Warn::COUNT;
    for (int i = 0; i < int(Warn::COUNT); i++) {
        if (state[i] != State::Up) continue;
        if (isRed(Warn(i))) return Warn(i);
        if (amber == Warn::COUNT) amber = Warn(i);
    }
    return amber;
}

bool Model::redDot() const {
    for (int i = 0; i < int(Warn::COUNT); i++)
        if (state[i] == State::Away && badNow[i] && isRed(Warn(i))) return true;
    return false;
}

Page Model::page() const {
    if (!alive()) return Page::Link;
    return Page(cfg.page);
}

void Model::press(bool back) {
    bool any = false;
    for (int i = 0; i < int(Warn::COUNT); i++)
        if (state[i] == State::Up) { state[i] = State::Away; any = true; }
    if (any) return;
    cfg.page = uint8_t((cfg.page + (back ? uint8_t(Page::COUNT) - 1 : 1)) % uint8_t(Page::COUNT));
    dirty = true;
}

void Model::hold(bool up) {
    cfg.brightness = uint8_t((cfg.brightness + (up ? 1 : 2)) % 3);    // down: full, middle, dim, full
    dirty = true;
}

}  // namespace dash
