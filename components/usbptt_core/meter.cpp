#include "usbptt/meter.hpp"
#include <algorithm>
#include <cmath>

namespace usbptt {
namespace {
constexpr uint16_t rgb(int r, int g, int b) {
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}
// 仅包含状态标记需要的字形，避免在小屏上引入额外字体资源。
const uint8_t* glyph(char ch) {
    static const uint8_t font[][5] = {
        {0x7f, 0x02, 0x0c, 0x02, 0x7f}, // M
        {0x3f, 0x40, 0x40, 0x40, 0x3f}, // U
        {0x01, 0x01, 0x7f, 0x01, 0x01}, // T
        {0x7f, 0x49, 0x49, 0x49, 0x41}, // E
        {0x7f, 0x08, 0x08, 0x08, 0x7f}, // H
        {0x3e, 0x41, 0x41, 0x41, 0x3e}, // O
        {0x7f, 0x40, 0x40, 0x40, 0x40}, // L
        {0x7f, 0x41, 0x41, 0x22, 0x1c}, // D
        {0x00, 0x41, 0x7f, 0x41, 0x00}, // I
        {0x1f, 0x20, 0x40, 0x20, 0x1f}, // V
        {0x7f, 0x09, 0x09, 0x09, 0x01}, // F
        {0x7e, 0x09, 0x09, 0x09, 0x7e}, // A
    };
    const char* chars = "MUTEHOLDIVFA";
    for (int i = 0; chars[i]; ++i)
        if (ch == chars[i])
            return font[i];
    return font[0];
}
} // namespace

void Meter::update(float level, Status status, uint32_t now) {
    float dt = std::min<uint32_t>(now - last_, 100) / 1000.0f;
    last_ = now;
    status_ = status;
    if (status == Status::muted || status == Status::fault) {
        level_ = peak_ = 0;
        return;
    }
    level_ = std::max(std::clamp(level, 0.0f, 1.0f), level_ - dt * 1.6f);
    if (level_ >= peak_) {
        peak_ = level_;
        peak_at_ = now;
    } else if (now - peak_at_ > 650) {
        peak_ = std::max(level_, peak_ - dt * 0.8f);
    }
}

void Meter::render(uint16_t* pixels, int width, int height) const {
    std::fill_n(pixels, width * height, rgb(5, 8, 10));
    auto rect = [&](int x, int y, int w, int h, uint16_t color) {
        for (int row = std::max(0, y); row < std::min(height, y + h); ++row)
            for (int col = std::max(0, x); col < std::min(width, x + w); ++col)
                pixels[row * width + col] = color;
    };
    constexpr int margin = 6, rows = 28;
    const int meter_height = height - 20 - margin;
    const int active = static_cast<int>(std::ceil(level_ * rows));
    for (int i = 0; i < rows; ++i) {
        uint16_t color = i >= 25   ? rgb(255, 66, 72)
                         : i >= 20 ? rgb(249, 194, 58)
                                   : rgb(43, 220, 133);
        if (i >= active)
            color = rgb(20, 30, 32);
        const int top = margin + (rows - 1 - i) * meter_height / rows;
        const int bottom = margin + (rows - i) * meter_height / rows;
        rect(margin, top, width - 2 * margin, bottom - top - 2, color);
    }
    if (peak_ > 0) {
        rect(margin,
             margin + (rows - std::max(1, static_cast<int>(std::ceil(peak_ * rows)))) *
                          meter_height / rows,
             width - margin * 2, 2, rgb(225, 240, 234));
    }
    const char* text = status_ == Status::muted  ? "MUTE"
                       : status_ == Status::hold ? "HOLD"
                       : status_ == Status::live ? "LIVE"
                                                 : "FAULT";
    const uint16_t color = status_ == Status::muted || status_ == Status::fault
                               ? rgb(255, 89, 96)
                               : rgb(126, 238, 180);
    int len = 0;
    while (text[len])
        ++len;
    const int x = (width - len * 6 + 1) / 2;
    const int y = height - 14;
    for (int c = 0; c < len; ++c) {
        auto bits = glyph(text[c]);
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
                if (bits[col] & (1 << row))
                    rect(x + c * 6 + col, y + row, 1, 1, color);
    }
}
} // namespace usbptt
