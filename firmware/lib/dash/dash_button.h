// Turns the one button's level into what it means. No hardware here, so it is tested on a computer.
#pragma once
#include <cstdint>

namespace dash {

enum class ButtonEvent : uint8_t { None, Press, Hold, Setup };

/** What a button still being held on the Link page will do when it is let go. */
enum class Holding : uint8_t { No, KeepGoing, LetGo };

/**
 * A short press, a long one, and on the Link page a very long one that asks for setup.
 *
 * Off the Link page a hold counts as soon as it is long enough. On the Link page it has to wait for
 * the release, because until then it could still be on its way to being a request for setup. Setup
 * waits for the release too: it restarts the board, and the BOOT button held through a restart may
 * put the chip in its loading mode.
 */
class Button {
public:
    static constexpr uint32_t BOUNCE_MS = 30, HOLD_MS = 700, SETUP_MS = 4000;

    ButtonEvent update(uint32_t now, bool down, bool onLinkPage) {
        if (down != was && now - changedAt < BOUNCE_MS) return ButtonEvent::None;
        ButtonEvent e = ButtonEvent::None;
        if (down && !was) { since = now; done = false; link = onLinkPage; }
        uint32_t held = now - since;
        if (down) {
            if (!onLinkPage) link = false;              // readings arrived while it was held
            if (!link && !done && held >= HOLD_MS) { done = true; e = ButtonEvent::Hold; }
        } else if (was && !done) {
            e = held < HOLD_MS ? ButtonEvent::Press : link && held >= SETUP_MS ? ButtonEvent::Setup : ButtonEvent::Hold;
        }
        if (down != was) changedAt = now;
        was = down;
        state = !down || !link || held < HOLD_MS ? Holding::No : held < SETUP_MS ? Holding::KeepGoing : Holding::LetGo;
        return e;
    }

    Holding holding() const { return state; }

private:
    bool was = false, done = false, link = false;
    uint32_t since = 0, changedAt = 0;
    Holding state = Holding::No;
};

}  // namespace dash
