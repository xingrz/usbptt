#include "usbptt/voice.hpp"
#include <algorithm>
#include <cmath>

namespace usbptt {
void Voice::clear() {
    delay_.fill(0);
    position_ = peak_read_ = peak_size_ = 0;
    index_ = 0;
    z1_ = z2_ = fade_ = 0;
    limiter_ = 1;
    // 保留按键保护剩余时长，开麦或 USB 重启不能绕过刚发生的动作声。
}

void Voice::button_edge() {
    clear();
    guard_ = guard_samples;
}

void Voice::process(const int16_t* input, int16_t* output, size_t count, bool enabled) {
    // 二阶 Butterworth 高通，120 Hz / 48 kHz，转置直接 II 型。
    constexpr float b0 = 0.9889542481f, b1 = -1.9779084961f, b2 = b0;
    constexpr float a1 = -1.9777864838f, a2 = 0.9780305085f;
    constexpr float release = 0.0002603828f; // 80 ms
    constexpr float fade_step = 1.0f / (sample_rate * 0.008f);
    for (size_t i = 0; i < count; ++i) {
        const float raw = input[i];
        float value = b0 * raw + z1_;
        z1_ = b1 * raw - a1 * value + z2_;
        z2_ = b2 * raw - a2 * value;
        const bool blocked = !enabled || guard_ != 0;
        if (guard_)
            --guard_;
        if (blocked) {
            value = fade_ = 0;
        } else {
            fade_ = std::min(1.0f, fade_ + fade_step);
            value *= gain * fade_;
        }

        const float delayed = delay_[position_];
        delay_[position_] = value;
        position_ = (position_ + 1) % lookahead_samples;

        // 单调队列取前瞻窗口的最大值，确保限幅覆盖将要发出的样本，而非仅看当前输入。
        while (peak_size_ && index_ - peaks_[peak_read_].index > lookahead_samples) {
            peak_read_ = (peak_read_ + 1) % peak_capacity;
            --peak_size_;
        }
        const float magnitude = std::abs(value);
        while (peak_size_ &&
               peaks_[(peak_read_ + peak_size_ - 1) % peak_capacity].magnitude <= magnitude)
            --peak_size_;
        peaks_[(peak_read_ + peak_size_) % peak_capacity] = {magnitude, index_++};
        ++peak_size_;
        const float peak = peaks_[peak_read_].magnitude;
        const float target = peak > ceiling ? ceiling / peak : 1.0f;
        limiter_ = target < limiter_ ? target : limiter_ + (target - limiter_) * release;
        output[i] =
            enabled ? static_cast<int16_t>(std::clamp(delayed * limiter_, -ceiling, ceiling)) : 0;
    }
}
} // namespace usbptt
