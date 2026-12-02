#include "saynaa/hal/keyboard.hpp"

namespace saynaa::hal {

void KeyboardQueue::pushChar(int ch) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            return;
        }
        queue_.push_back(ch);
    }
    cv_.notify_one();
}

void KeyboardQueue::pushString(const char* str) {
    if (!str) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            return;
        }
        for (const char* p = str; *p != '\0'; ++p) {
            queue_.push_back(static_cast<unsigned char>(*p));
        }
    }
    cv_.notify_all();
}

void KeyboardQueue::close() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    cv_.notify_all();
}

void KeyboardQueue::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
    closed_ = false;
}

int KeyboardQueue::getChar() {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [this]() { return !queue_.empty() || closed_; });
    if (queue_.empty()) {
        return kKeyEof;
    }
    const int ch = queue_.front();
    queue_.pop_front();
    return ch;
}

int KeyboardQueue::tryGetChar() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty()) {
        return 0;
    }
    const int ch = queue_.front();
    queue_.pop_front();
    return ch;
}

} // namespace saynaa::hal
