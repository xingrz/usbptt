#pragma once
#include "usbptt/audio.hpp"
#include <array>

namespace usbptt {
// 固定内存的语音处理。按键原始边沿到达时清掉前瞻数据，避免接点动作声先送到主机。
class Voice {
  public:
    void clear();
    void button_edge();
    void process(const int16_t* input, int16_t* output, size_t count, bool enabled);
    static constexpr size_t lookahead_samples = sample_rate * 30 / 1000;
    static constexpr size_t guard_samples = sample_rate * 50 / 1000;
    static constexpr float gain = 4.0f;
    static constexpr float ceiling = 23170.0f; // -3 dBFS

  private:
    struct Peak {
        float magnitude;
        uint32_t index;
    };
    static constexpr size_t peak_capacity = lookahead_samples + 1;
    std::array<float, lookahead_samples> delay_{};
    std::array<Peak, peak_capacity> peaks_{};
    size_t position_ = 0, peak_read_ = 0, peak_size_ = 0, guard_ = 0;
    uint32_t index_ = 0;
    float z1_ = 0, z2_ = 0, limiter_ = 1, fade_ = 0;
};
} // namespace usbptt
