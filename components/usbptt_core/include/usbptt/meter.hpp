#pragma once
#include <cstdint>

namespace usbptt {
enum class Status { muted, hold, live, fault };
class Meter {
  public:
    void update(float level, Status status, uint32_t now);
    void render(uint16_t* pixels, int width, int height) const;

  private:
    float level_ = 0, peak_ = 0;
    uint32_t last_ = 0, peak_at_ = 0;
    Status status_ = Status::muted;
};
} // namespace usbptt
