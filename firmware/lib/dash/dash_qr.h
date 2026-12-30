// A QR code just big enough for joining a wifi network: version 3 (29 x 29), error correction M,
// up to 42 bytes. One size and one mask, so it stays small. Any reader takes any mask.
#pragma once
#include <cstdint>

namespace dash {

struct Qr {
    static constexpr int N = 29;
    static constexpr int MAX_BYTES = 42;
    bool dark[N][N];
    /** False if the text is empty or too long; the code is then not usable. */
    bool make(const char* text);
};

/** The text a phone's camera understands as "join this network". False if it does not fit. */
bool wifiText(char* out, int cap, const char* network, const char* password);

}  // namespace dash
