#pragma once
#include <cstdint>

namespace usbptt {
// 先去抖，再识别两次短按；长按不会参与双击。
class Control {
  public:
    void update(bool down, uint32_t now);
    bool speaking() const { return ready_ && (latched_ || stable_); }
    bool latched() const { return latched_; }
    static constexpr uint32_t debounce_ms = 15;
    static constexpr uint32_t click_ms = 220;
    static constexpr uint32_t double_ms = 300;

  private:
    bool initialized_ = false, ready_ = false;
    bool raw_ = false, stable_ = false, latched_ = false;
    bool pending_ = false;
    uint32_t changed_ = 0, pressed_ = 0, released_ = 0;
};
} // namespace usbptt
