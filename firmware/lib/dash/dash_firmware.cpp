#include "dash_firmware.h"

namespace dash {

// Kept in two pieces, so that this line is not itself what is found in a file.
static const char A[] = "<h1>16M Dash", B[] = " setup</h1>";
static constexpr size_t LA = sizeof A - 1, LB = sizeof B - 1;
static uint8_t markAt(size_t i) { return uint8_t(i < LA ? A[i] : B[i - LA]); }

void FirmwareCheck::push(const uint8_t* d, size_t n) {
    for (size_t i = 0; i < n; i++, at++) {
        if (at < HEAD) {
            head[at] = d[i];
            if (at == HEAD - 1) {
                magic = head[0] == 0xE9;
                app = head[32] == 0x32 && head[33] == 0x54 && head[34] == 0xCD && head[35] == 0xAB;
            }
        }
        if (mark) continue;
        // the mark's only repeat of its first letter is '<', so a miss can start again at once
        if (d[i] == markAt(matched)) { if (++matched == LA + LB) mark = true; }
        else matched = d[i] == markAt(0) ? 1 : 0;
    }
}

FirmwareCheck::Verdict FirmwareCheck::verdict() const {
    if (at < HEAD || !magic) return Verdict::NotFirmware;
    if (!app) return Verdict::NotPlain;
    return mark ? Verdict::Ok : Verdict::NotDash;
}

const char* words(FirmwareCheck::Verdict v) {
    switch (v) {
        case FirmwareCheck::Verdict::Ok:          return "";
        case FirmwareCheck::Verdict::NotFirmware: return "That is not a firmware file.";
        case FirmwareCheck::Verdict::NotPlain:    return "That looks like the -full file, which is only for USB. Use the one without -full in its name.";
        case FirmwareCheck::Verdict::NotDash:     return "That is firmware for something else, not for the 16M Dash.";
    }
    return "";
}

}  // namespace dash
