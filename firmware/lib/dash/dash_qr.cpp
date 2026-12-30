#include "dash_qr.h"

#include <algorithm>
#include <cstring>

namespace dash {

namespace {
constexpr int DATA = 44, EC = 26, N = Qr::N;

uint8_t mul(uint8_t a, uint8_t b) {                 // in GF(256) with QR's polynomial, 0x11D
    int r = 0;
    for (int i = 7; i >= 0; i--) {
        r = (r << 1) ^ ((r >> 7) * 0x11D);
        r ^= ((b >> i) & 1) * a;
    }
    return uint8_t(r);
}
}  // namespace

bool Qr::make(const char* text) {
    size_t len = std::strlen(text);
    if (len == 0 || len > size_t(MAX_BYTES)) return false;

    // byte mode (0100), an 8-bit length, the bytes, then the terminator and padding
    uint8_t word[DATA + EC] = {};
    int at = 0;
    auto put = [&](unsigned v, int bits) { for (int i = bits - 1; i >= 0; i--, at++) word[at / 8] |= uint8_t(((v >> i) & 1) << (7 - at % 8)); };
    put(4, 4);
    put(unsigned(len), 8);
    for (size_t i = 0; i < len; i++) put(uint8_t(text[i]), 8);
    put(0, 4);
    for (int i = at / 8, k = 0; i < DATA; i++, k++) word[i] = k % 2 ? 0x11 : 0xEC;

    // Reed-Solomon: the generator, then the remainder
    uint8_t gen[EC] = {};
    gen[EC - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < EC; i++) {
        for (int j = 0; j < EC; j++) {
            gen[j] = mul(gen[j], root);
            if (j + 1 < EC) gen[j] ^= gen[j + 1];
        }
        root = mul(root, 2);
    }
    uint8_t* rem = word + DATA;
    for (int i = 0; i < DATA; i++) {
        uint8_t f = word[i] ^ rem[0];
        std::memmove(rem, rem + 1, EC - 1);
        rem[EC - 1] = 0;
        for (int j = 0; j < EC; j++) rem[j] ^= mul(gen[j], f);
    }

    // the fixed parts
    bool fixed[N][N] = {};
    std::memset(dark, 0, sizeof dark);
    auto set = [&](int r, int c, bool d) { if (r >= 0 && c >= 0 && r < N && c < N) { dark[r][c] = d; fixed[r][c] = true; } };
    for (int i = 0; i < N; i++) { set(6, i, i % 2 == 0); set(i, 6, i % 2 == 0); }
    const int eye[3][2] = {{3, 3}, {3, N - 4}, {N - 4, 3}};
    for (auto& e : eye)
        for (int r = -4; r <= 4; r++)
            for (int c = -4; c <= 4; c++) {
                int d = std::max(r < 0 ? -r : r, c < 0 ? -c : c);
                set(e[0] + r, e[1] + c, d != 2 && d != 4);
            }
    for (int r = -2; r <= 2; r++)
        for (int c = -2; c <= 2; c++) set(22 + r, 22 + c, std::max(r < 0 ? -r : r, c < 0 ? -c : c) != 1);

    // error correction M is 00 and the mask is 0, so the format word is the standard's constant
    const unsigned format = 0x5412;
    auto bit = [&](int i) { return ((format >> i) & 1) != 0; };
    for (int i = 0; i <= 5; i++) set(i, 8, bit(i));
    set(7, 8, bit(6)); set(8, 8, bit(7)); set(8, 7, bit(8));
    for (int i = 9; i < 15; i++) set(8, 14 - i, bit(i));
    for (int i = 0; i < 8; i++) set(8, N - 1 - i, bit(i));
    for (int i = 8; i < 15; i++) set(N - 15 + i, 8, bit(i));
    set(N - 8, 8, true);

    // the data, in pairs of columns from the right, up and down in turn, under mask 0
    int k = 0;
    for (int right = N - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int v = 0; v < N; v++)
            for (int j = 0; j < 2; j++) {
                int c = right - j;
                int r = ((right + 1) & 2) == 0 ? N - 1 - v : v;
                if (fixed[r][c]) continue;
                bool d = k < (DATA + EC) * 8 && ((word[k / 8] >> (7 - k % 8)) & 1);
                k++;
                dark[r][c] = d != ((r + c) % 2 == 0);
            }
    }
    return true;
}

bool wifiText(char* out, int cap, const char* network, const char* password) {
    int n = 0;
    auto put = [&](const char* s, bool escape) {
        for (; *s; s++) {
            if (escape && std::strchr("\\;,:\"", *s)) { if (n + 1 >= cap) return false; out[n++] = '\\'; }
            if (n + 1 >= cap) return false;
            out[n++] = *s;
        }
        return true;
    };
    bool ok = cap > 0 && put("WIFI:T:WPA;S:", false) && put(network, true) && put(";P:", false) && put(password, true) && put(";;", false);
    if (cap > 0) out[ok ? n : 0] = 0;
    return ok;
}

}  // namespace dash
