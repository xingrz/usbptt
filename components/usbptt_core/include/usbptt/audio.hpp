#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace usbptt {
constexpr uint32_t sample_rate = 48000;
constexpr size_t capture_samples = 240; // 5 ms

// 调用方负责跨任务同步。仅保存当前允许传送的 PCM，状态变化时丢弃旧样本。
class Audio {
  public:
    void enable(bool enabled);
    void reset();
    void silence_queued();
    void push(const int16_t* samples, size_t count, bool streaming = true);
    bool pop(int16_t* samples, size_t count);
    size_t size() const { return size_; }
    uint32_t overruns() const { return overruns_; }
    bool enabled() const { return enabled_; }
    float level() const { return enabled_ ? level_ : 0; }
    static constexpr size_t capacity = capture_samples * 8;

  private:
    std::array<int16_t, capacity> data_{};
    size_t read_ = 0, size_ = 0;
    bool enabled_ = false;
    float level_ = 0;
    uint32_t overruns_ = 0;
};
} // namespace usbptt
