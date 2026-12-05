#include "usbptt/control.hpp"

namespace usbptt {
void Control::update(bool down, uint32_t now) {
    if (!initialized_) {
        initialized_ = true;
        raw_ = stable_ = down;
        ready_ = !down; // 启动时按住的键须先释放，避免意外开麦。
        changed_ = now;
        return;
    }
    if (pending_ && now - released_ > double_ms)
        pending_ = false;
    if (down != raw_) {
        raw_ = down;
        changed_ = now;
    }
    if (raw_ == stable_ || now - changed_ < debounce_ms)
        return;
    stable_ = raw_;
    if (!ready_) {
        if (!stable_)
            ready_ = true;
        return;
    }
    if (stable_) {
        pressed_ = now;
        return;
    }
    if (now - pressed_ <= click_ms) {
        if (pending_ && now - released_ <= double_ms) {
            latched_ = !latched_;
            pending_ = false;
        } else {
            pending_ = true;
            released_ = now;
        }
    } else {
        pending_ = false;
    }
}
} // namespace usbptt
