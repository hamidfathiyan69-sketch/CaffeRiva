#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>

namespace saynaa::hal {

// Extended special key codes (> 127) delivered through KeyboardQueue::getChar()
enum SpecialKey : int {
    kKeyArrowUp    = 0x101,
    kKeyArrowDown  = 0x102,
    kKeyArrowLeft  = 0x103,
    kKeyArrowRight = 0x104,
    kKeyHome       = 0x105,
    kKeyEnd        = 0x106,
    kKeyDelete     = 0x107,
    kKeyEof        = -1
};

class KeyboardQueue {
public:
    void pushChar(int ch);
    void pushString(const char* str);
    void close();
    void reset();

    // Blocking read (returns kKeyEof if closed and empty)
    [[nodiscard]] int getChar();

    // Non-blocking poll (returns 0 if empty)
    [[nodiscard]] int tryGetChar();

private:
    std::deque<int> queue_;
    bool closed_{false};
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

} // namespace saynaa::hal
