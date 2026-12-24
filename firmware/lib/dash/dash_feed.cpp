#include "dash_feed.h"

#include <cstdlib>
#include <cstring>

namespace dash {

namespace {
constexpr int FIELDS = 15;

/** The whole of [s, s+n) as a plain decimal number: digits, at most one point, an optional leading minus. */
bool number(const char* s, size_t n, double& out) {
    if (n == 0 || n > 15) return false;
    char buf[16];
    size_t digits = 0, points = 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') digits++;
        else if (c == '.') points++;
        else if (!(c == '-' && i == 0)) return false;
        buf[i] = c;
    }
    if (!digits || points > 1) return false;
    buf[n] = 0;
    out = std::strtod(buf, nullptr);
    return true;
}

bool whole(const char* s, size_t n, int lo, int hi, int& out) {
    double v;
    if (!number(s, n, v) || std::memchr(s, '.', n) || v < lo || v > hi) return false;
    out = int(v);
    return true;
}

bool real(const char* s, size_t n, double lo, double hi, float& out) {
    double v;
    if (!number(s, n, v) || v < lo || v > hi) return false;
    out = float(v);
    return true;
}

int hexDigit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
}  // namespace

bool parseSample(const char* line, size_t len, Reading& out) {
    const char* at[FIELDS];
    size_t n[FIELDS];
    int count = 0;
    const char* start = line;
    for (size_t i = 0; i <= len; i++) {
        if (i < len && line[i] != ',') continue;
        if (count == FIELDS) return false;
        at[count] = start;
        n[count++] = size_t(line + i - start);
        start = line + i + 1;
    }
    if (count != FIELDS) return false;

    Reading r;
    double t;
    if (!number(at[0], n[0], t) || t < 0) return false;
    r.boxSeconds = t;
    if (!whole(at[1], n[1], 0, 20000, r.rpm)) return false;
    if (!whole(at[2], n[2], 0, 255, r.throttleRaw)) return false;
    if (!real(at[3], n[3], 0, 120, r.throttleDeg)) return false;
    if (!real(at[4], n[4], 0, 200, r.injectorMs)) return false;
    if (!real(at[5], n[5], 0, 130, r.advanceDeg)) return false;
    if (!whole(at[6], n[6], -55, 200, r.waterC)) return false;
    if (!whole(at[7], n[7], -55, 200, r.airC)) return false;
    if (!whole(at[8], n[8], 0, 900, r.baroMmHg)) return false;
    if (!real(at[9], n[9], 0, 20, r.batteryV)) return false;
    if (n[10] != 2 || hexDigit(at[10][0]) < 0 || hexDigit(at[10][1]) < 0) return false;
    r.status = uint8_t(hexDigit(at[10][0]) << 4 | hexDigit(at[10][1]));
    for (int ch = 0; ch < 2; ch++) {
        if (n[11 + ch]) {
            if (!real(at[11 + ch], n[11 + ch], 0.4, 2.5, r.lambda[ch])) return false;
            r.hasLambda[ch] = true;
        }
        if (n[13 + ch]) {
            if (!real(at[13 + ch], n[13 + ch], -1, 6, r.volts[ch])) return false;
            r.hasVolts[ch] = true;
        }
    }
    out = r;
    return true;
}

void Feed::reset() {
    used = dataLen = 0;
    tooLong = haveData = isStatus = bad = false;
}

void Feed::push(const char* bytes, size_t len) {
    for (size_t i = 0; i < len; i++) {
        char c = bytes[i];
        if (c == '\n') { endLine(); continue; }
        if (c == '\r') continue;
        if (used < sizeof line - 1) line[used++] = c; else tooLong = true;
    }
}

void Feed::endLine() {
    line[used] = 0;
    if (tooLong) bad = true;
    else if (used == 0) dispatch();
    else if (!std::strncmp(line, "event:", 6)) {
        const char* v = line + 6;
        while (*v == ' ') v++;
        isStatus = !std::strcmp(v, "status");
        if (!isStatus) bad = true;                  // an event this does not know: ignore its data
    } else if (!std::strncmp(line, "data:", 5)) {
        const char* v = line + 5;
        if (*v == ' ') v++;
        if (haveData) bad = true;                   // the box never sends two data lines in one event
        dataLen = std::strlen(v);
        std::memcpy(data, v, dataLen + 1);
        haveData = true;
    }                                               // retry:, id:, comments: nothing to do
    used = 0;
    tooLong = false;
}

void Feed::dispatch() {
    if (haveData && !bad) {
        if (isStatus) listener.status(data);
        else {
            Reading r;
            if (parseSample(data, dataLen, r)) { samples++; listener.sample(r); }
            else rejected++;
        }
    } else if (haveData || bad) rejected++;
    haveData = isStatus = bad = false;
    dataLen = 0;
}

}  // namespace dash
