#pragma once
#include "usbptt/meter.hpp"
#include <cstddef>
#include <cstdint>

namespace board {
using Capture = void (*)(const int16_t*, size_t);
bool initialize(Capture capture);
bool button_down();
bool healthy();
void draw(const usbptt::Meter& meter);
} // namespace board
