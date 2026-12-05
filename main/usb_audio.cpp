#include "usb_audio.hpp"
#include "device/dcd.h"
#include "esp_check.h"
#include "esp_private/usb_phy.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tusb.h"
#include "usbptt/audio.hpp"
#include "usbptt/voice.hpp"
#include <algorithm>
#include <cstring>

namespace {
usbptt::Audio audio;
usbptt::Voice voice;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
bool local_speaking = false, host_mute = false, fault = false, streaming = false;
bool alternate_active = false; // 仅由 USB 任务访问，挂起时保留主机的 alternate setting。
uint32_t generation = 0;
usb_phy_handle_t phy;

void gate() {
    const bool enabled = local_speaking && !host_mute && !fault;
    if (enabled != audio.enabled()) {
        ++generation;
        voice.clear();
    }
    audio.enable(enabled);
}

void set_streaming(bool active) {
    portENTER_CRITICAL(&mux);
    streaming = active;
    audio.reset();
    voice.clear();
    ++generation;
    portEXIT_CRITICAL(&mux);
}

void prefill() {
    static const int16_t silence[usbptt::capture_samples] = {};
    // 异步输入 FIFO 的控制目标为半满，先填 10 ms，避免启动时欠载。
    tud_audio_write(silence, sizeof(silence));
    tud_audio_write(silence, sizeof(silence));
}

void usb_task(void*) {
    int16_t block[usbptt::capture_samples];
    uint32_t fifo_generation = 0;
    int64_t last_feed = esp_timer_get_time();
    for (;;) {
        tud_task_ext(1, false);
        auto fifo = tud_audio_get_ep_in_ff();
        if (!fifo)
            continue;
        portENTER_CRITICAL(&mux);
        const bool active = streaming;
        const uint32_t current_generation = generation;
        portEXIT_CRITICAL(&mux);
        if (!active) {
            last_feed = esp_timer_get_time();
            continue;
        }
        if (fifo_generation != current_generation) {
            // FIFO 只有本任务写入；短暂屏蔽其 ISR 读者后清空，静音边界不留旧声。
            dcd_int_disable(0);
            tud_audio_clear_ep_in_ff();
            dcd_int_enable(0);
            prefill();
            fifo_generation = current_generation;
            last_feed = esp_timer_get_time();
        }
        // 保留 PCM 的采样时钟；TinyUSB 通过 47/48/49 样本包吸收 USB 时钟偏差。
        while (tu_fifo_remaining(fifo) >= sizeof(block)) {
            portENTER_CRITICAL(&mux);
            const bool enabled = audio.enabled();
            const bool available = audio.pop(block, usbptt::capture_samples);
            portEXIT_CRITICAL(&mux);
            if (!available) {
                if (esp_timer_get_time() - last_feed < 10000)
                    break;
                memset(block, 0, sizeof(block));
            }
            // 静音以 USB 节奏发送零 PCM，避免循环把整个 FIFO 填满。
            if (!enabled && tu_fifo_count(fifo) >= sizeof(block) * 2)
                break;
            tud_audio_write(block, sizeof(block));
            last_feed = esp_timer_get_time();
        }
    }
}
} // namespace

namespace usb_audio {
void capture(const int16_t* samples, size_t count) {
    int16_t processed[usbptt::capture_samples];
    for (size_t offset = 0; offset < count;) {
        const size_t chunk = std::min(count - offset, usbptt::capture_samples);
        portENTER_CRITICAL(&mux);
        voice.process(samples + offset, processed, chunk, audio.enabled());
        audio.push(processed, chunk, streaming);
        portEXIT_CRITICAL(&mux);
        offset += chunk;
    }
}

void button_edge() {
    portENTER_CRITICAL(&mux);
    voice.button_edge();
    audio.silence_queued();
    portEXIT_CRITICAL(&mux);
}

void set_local(bool speaking) {
    portENTER_CRITICAL(&mux);
    local_speaking = speaking;
    gate();
    portEXIT_CRITICAL(&mux);
}

void set_fault() {
    portENTER_CRITICAL(&mux);
    fault = true;
    gate();
    portEXIT_CRITICAL(&mux);
}

bool muted() {
    portENTER_CRITICAL(&mux);
    bool result = !audio.enabled();
    portEXIT_CRITICAL(&mux);
    return result;
}

float level() {
    portENTER_CRITICAL(&mux);
    float result = audio.level();
    portEXIT_CRITICAL(&mux);
    return result;
}

void start() {
    usb_phy_config_t config = {};
    config.controller = USB_PHY_CTRL_OTG;
    config.target = USB_PHY_TARGET_INT;
    config.otg_mode = USB_OTG_MODE_DEVICE;
    config.otg_speed = USB_PHY_SPEED_FULL;
    ESP_ERROR_CHECK(usb_new_phy(&config, &phy));
    ESP_ERROR_CHECK(tusb_init() ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(xTaskCreatePinnedToCore(usb_task, "usb_audio", 4096, nullptr, 5, nullptr, 0) ==
                            pdPASS
                        ? ESP_OK
                        : ESP_ERR_NO_MEM);
}
} // namespace usb_audio

extern "C" {
void tud_mount_cb() {
    alternate_active = false;
    set_streaming(false);
    portENTER_CRITICAL(&mux);
    host_mute = false;
    gate();
    portEXIT_CRITICAL(&mux);
}
void tud_umount_cb() {
    alternate_active = false;
    set_streaming(false);
    portENTER_CRITICAL(&mux);
    host_mute = false;
    gate();
    portEXIT_CRITICAL(&mux);
}
void tud_suspend_cb(bool) {
    set_streaming(false);
}

void tud_resume_cb() {
    set_streaming(alternate_active);
}

bool tud_audio_set_itf_cb(uint8_t, const tusb_control_request_t* request) {
    if (tu_le16toh(request->wIndex) != 1 || tu_le16toh(request->wValue) > 1)
        return false;
    const bool active = tu_le16toh(request->wValue) == 1;
    alternate_active = active;
    set_streaming(active);
    if (active)
        prefill();
    return true;
}

bool tud_audio_set_itf_close_ep_cb(uint8_t, const tusb_control_request_t*) {
    alternate_active = false;
    set_streaming(false);
    return true;
}

bool tud_audio_get_req_entity_cb(uint8_t rhport, const tusb_control_request_t* request) {
    auto req = reinterpret_cast<const audio_control_request_t*>(request);
    if (req->bChannelNumber != 0)
        return false;
    if (req->bEntityID == 4) {
        if (req->bControlSelector == AUDIO_CS_CTRL_SAM_FREQ) {
            if (req->bRequest == AUDIO_CS_REQ_CUR) {
                uint32_t rate = tu_htole32(usbptt::sample_rate);
                return tud_audio_buffer_and_schedule_control_xfer(rhport, request, &rate,
                                                                  sizeof(rate));
            }
            if (req->bRequest == AUDIO_CS_REQ_RANGE) {
                audio_control_range_4_n_t(1) range = {};
                range.wNumSubRanges = tu_htole16(1);
                range.subrange[0].bMin = range.subrange[0].bMax = tu_htole32(usbptt::sample_rate);
                return tud_audio_buffer_and_schedule_control_xfer(rhport, request, &range,
                                                                  sizeof(range));
            }
        }
        if (req->bControlSelector == AUDIO_CS_CTRL_CLK_VALID && req->bRequest == AUDIO_CS_REQ_CUR) {
            uint8_t valid = 1;
            return tud_audio_buffer_and_schedule_control_xfer(rhport, request, &valid, 1);
        }
    }
    if (req->bEntityID == 2 && req->bControlSelector == AUDIO_FU_CTRL_MUTE &&
        req->bRequest == AUDIO_CS_REQ_CUR) {
        portENTER_CRITICAL(&mux);
        uint8_t muted = host_mute;
        portEXIT_CRITICAL(&mux);
        return tud_audio_buffer_and_schedule_control_xfer(rhport, request, &muted, 1);
    }
    return false;
}

bool tud_audio_set_req_entity_cb(uint8_t, const tusb_control_request_t* request, uint8_t* data) {
    auto req = reinterpret_cast<const audio_control_request_t*>(request);
    if (req->bEntityID != 2 || req->bChannelNumber != 0 ||
        req->bControlSelector != AUDIO_FU_CTRL_MUTE || req->bRequest != AUDIO_CS_REQ_CUR ||
        tu_le16toh(request->wLength) != 1 || data[0] > 1)
        return false;
    portENTER_CRITICAL(&mux);
    host_mute = data[0] != 0;
    gate();
    portEXIT_CRITICAL(&mux);
    return true;
}
}
