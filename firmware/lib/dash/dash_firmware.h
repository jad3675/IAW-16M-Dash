// Looks at a firmware file as it arrives and says whether it is this display's. No hardware here.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dash {

/**
 * Two mistakes are easy to make on the setup page: sending the "-full" file, which also holds the
 * loader and is only for USB, and sending the 16M Box's firmware. Both start like a good file, so the
 * loader would take them. Every version of this firmware holds the words in MARK, so a file without
 * them is not ours, and only a plain file has the application's own mark 32 bytes in.
 */
class FirmwareCheck {
public:
    enum class Verdict : uint8_t { Ok, NotFirmware, NotPlain, NotDash };
    void reset() { *this = FirmwareCheck(); }
    void push(const uint8_t* data, size_t n);
    /** Known after the first 36 bytes: false means there is no point in going on. */
    bool startsWell() const { return at < HEAD || (magic && app); }
    Verdict verdict() const;

private:
    static constexpr size_t HEAD = 36;
    uint8_t head[HEAD] = {};
    size_t at = 0, matched = 0;
    bool magic = false, app = false, mark = false;
};

const char* words(FirmwareCheck::Verdict v);

}  // namespace dash
