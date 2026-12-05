#include "board.hpp"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usb_audio.hpp"
#include "usbptt/control.hpp"
#include "usbptt/meter.hpp"

extern "C" void app_main() {
    const bool initialized = board::initialize(usb_audio::capture);
    if (!initialized)
        usb_audio::set_fault();
    usb_audio::start();
    usbptt::Control control;
    usbptt::Meter meter;
    uint32_t drawn = 0;
    bool previous_button = board::button_down();
    for (;;) {
        uint32_t now = esp_timer_get_time() / 1000;
        const bool down = board::button_down();
        if (down != previous_button) {
            usb_audio::button_edge();
            previous_button = down;
        }
        control.update(down, now);
        if (!board::healthy())
            usb_audio::set_fault();
        usb_audio::set_local(control.speaking());
        if (now - drawn >= 33) {
            auto status = !initialized || !board::healthy() ? usbptt::Status::fault
                          : usb_audio::muted()              ? usbptt::Status::muted
                          : control.latched()               ? usbptt::Status::live
                                                            : usbptt::Status::hold;
            meter.update(usb_audio::level(), status, now);
            board::draw(meter);
            drawn = now;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
