#include "usbptt/audio.hpp"
#include <algorithm>
#include <cmath>

namespace usbptt {
void Audio::reset() {
    read_ = size_ = 0;
    level_ = 0;
}

void Audio::enable(bool enabled) {
    if (enabled_ == enabled)
        return;
    enabled_ = enabled;
    reset();
}

void Audio::silence_queued() {
    for (size_t i = 0; i < size_; ++i)
        data_[(read_ + i) % capacity] = 0;
    level_ = 0;
}

void Audio::push(const int16_t* samples, size_t count, bool streaming) {
    if (!enabled_ || count == 0)
        return;
    double squares = 0;
    for (size_t i = 0; i < count; ++i) {
        const double value = samples[i];
        squares += value * value;
        if (!streaming)
            continue;
        if (size_ == capacity) {
            read_ = (read_ + 1) % capacity;
            --size_;
            ++overruns_;
        }
        data_[(read_ + size_) % capacity] = samples[i];
        ++size_;
    }
    const float rms = std::sqrt(squares / count) / 32768.0;
    level_ = rms > 0.001f ? std::clamp((20 * std::log10(rms) + 60) / 60, 0.0f, 1.0f) : 0;
}

bool Audio::pop(int16_t* samples, size_t count) {
    if (!enabled_) {
        std::fill_n(samples, count, 0);
        return true;
    }
    if (size_ < count)
        return false;
    for (size_t i = 0; i < count; ++i) {
        samples[i] = data_[read_];
        read_ = (read_ + 1) % capacity;
    }
    size_ -= count;
    return true;
}
} // namespace usbptt
