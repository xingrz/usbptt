#pragma once
#include <cstddef>
#include <cstdint>

namespace usb_audio {
void start();
void capture(const int16_t* samples, size_t count);
void set_local(bool speaking);
void button_edge();
void set_fault();
bool muted();
float level();
} // namespace usb_audio
