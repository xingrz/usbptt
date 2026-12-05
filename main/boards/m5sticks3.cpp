#include "board.hpp"
#include "driver/gpio.h"
#include "esp_log.h"
#include "usbptt/audio.hpp"
#include <M5Unified.h>
#include <atomic>

namespace board {
namespace {
Capture on_capture;
std::atomic<bool> capture_ok{true};
int16_t buffers[2][usbptt::capture_samples];
uint16_t pixels[135 * 240];

void released(void*, void* data, size_t length) {
    on_capture(static_cast<int16_t*>(data), length);
    // 原采集任务中重新入队，双缓冲持续采集，USB 关闭时也不积压 DMA。
    if (!M5.Mic.record(static_cast<int16_t*>(data), length, usbptt::sample_rate))
        capture_ok.store(false);
}
} // namespace

bool initialize(Capture capture) {
    on_capture = capture;
    auto cfg = M5.config();
    cfg.fallback_board = m5::board_t::board_M5StickS3;
    cfg.internal_spk = false;
    cfg.internal_imu = false;
    cfg.internal_rtc = false;
    cfg.external_imu = cfg.external_rtc = false;
    cfg.external_spk = 0;
    cfg.external_display_value = 0;
    cfg.output_power = false;
    cfg.pmic_button = false;
    M5.begin(cfg);
    if (M5.getBoard() != m5::board_t::board_M5StickS3) {
        ESP_LOGE("board", "板型不匹配");
        return false;
    }
    M5.Display.setRotation(0);
    // 渲染缓冲保存本机字节序的 RGB565，pushImage 默认按屏幕传输字节序解释。
    M5.Display.setSwapBytes(true);
    M5.Display.setBrightness(100);
    if (M5.Display.width() != 135 || M5.Display.height() != 240)
        return false;
    auto mic = M5.Mic.config();
    mic.sample_rate = usbptt::sample_rate;
    mic.over_sampling = 1;
    mic.magnification = 2; // M5Unified 以 magnification / (2 * oversampling) 缩放。
    mic.noise_filter_level = 0;
    mic.task_priority = 6;
    M5.Mic.config(mic);
    if (!M5.Mic.begin())
        return false;
    // ES8311：模拟增益 30 dB，数字 0 dB，避免默认数字放大削顶。
    if (!M5.In_I2C.writeRegister8(0x18, 0x14, 0x1a, 400000) ||
        !M5.In_I2C.writeRegister8(0x18, 0x17, 0xbf, 400000))
        return false;
    M5.Mic.setBufferReleaseCallback(nullptr, released);
    return M5.Mic.record(buffers[0], usbptt::capture_samples, usbptt::sample_rate) &&
           M5.Mic.record(buffers[1], usbptt::capture_samples, usbptt::sample_rate);
}

bool button_down() {
    // 正面 KEY1 / BtnA；侧面键保留，不映射为开麦。
    return gpio_get_level(GPIO_NUM_11) == 0;
}

bool healthy() {
    return capture_ok.load();
}

void draw(const usbptt::Meter& meter) {
    meter.render(pixels, 135, 240);
    M5.Display.pushImage(0, 0, 135, 240, pixels);
}
} // namespace board
