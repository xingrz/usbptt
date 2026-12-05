#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iostream>

extern "C" {
const uint8_t* tud_descriptor_device_cb();
const uint8_t* tud_descriptor_configuration_cb(uint8_t);
const uint16_t* tud_descriptor_string_cb(uint8_t, uint16_t);
uint16_t usbptt_packet_size(uint16_t);
}

uint16_t word(const uint8_t* p) {
    return p[0] | (p[1] << 8);
}

void descriptors() {
    auto device = tud_descriptor_device_cb();
    assert(device[0] == 18 && device[7] == 64);
    auto config = tud_descriptor_configuration_cb(0);
    assert(config && config[4] == 2);
    assert(!tud_descriptor_configuration_cb(1));
    const auto length = word(config + 2);
    int endpoints = 0, alts = 0, features = 0, terminals = 0, clocks = 0;
    int subclass = 0;
    for (unsigned offset = 0; offset < length;) {
        const uint8_t* p = config + offset;
        assert(p[0] >= 2 && offset + p[0] <= length);
        if (p[1] == 4) {
            assert(p[5] == 1 && p[7] == 0x20); // Audio / UAC2
            subclass = p[6];
            if (p[2] == 1) {
                ++alts;
                assert(p[3] <= 1 && p[4] == p[3]);
            }
        }
        if (p[1] == 5) {
            ++endpoints;
            assert(p[2] == 0x81 && p[3] == 5 && word(p + 4) == 98 && p[6] == 1);
        }
        if (p[1] == 0x24 && subclass == 1) {
            if (p[2] == 6) {
                ++features;
                assert(p[3] == 2 && p[4] == 1 && p[5] == 3); // master mute R/W
                for (int i = 6; i <= 12; ++i)
                    assert(p[i] == 0); // 没有虚假的音量控制
            }
            if (p[2] == 2) {
                ++terminals;
                assert(p[3] == 1 && word(p + 4) == 0x0201 && p[7] == 4 && p[8] == 1);
            }
            if (p[2] == 3) {
                ++terminals;
                assert(p[3] == 3 && word(p + 4) == 0x0101 && p[7] == 2);
            }
            if (p[2] == 0x0a) {
                ++clocks;
                assert(p[3] == 4 && p[4] == 1);
            }
        }
        if (p[1] == 0x24 && subclass == 2 && p[2] == 2)
            assert(p[4] == 2 && p[5] == 16);
        offset += p[0];
    }
    assert(endpoints == 1 && alts == 2 && features == 1 && terminals == 2 && clocks == 1);
    auto serial = tud_descriptor_string_cb(3, 0x0409);
    assert((serial[0] & 0xff) == 26 && serial[1] == '0' && serial[12] == '6');
    assert(!tud_descriptor_string_cb(0xee, 0));
}

void clock_drift(int ppm) {
    // 每 5 ms 交付一块采集数据，USB 每 1 ms 消费。使用真实 TinyUSB 包长控制器。
    std::deque<int16_t> fifo(480, 0);
    uint64_t produced = 0, consumed = 0;
    double next_capture = 0;
    const double capture_ms = 5.0 / (1.0 + ppm / 1000000.0);
    bool started = false;
    for (int ms = 0; ms < 120000; ++ms) {
        while (next_capture <= ms) {
            assert(fifo.size() + 240 <= 960);
            for (int i = 0; i < 240; ++i)
                fifo.push_back(1 + produced++ % 30000);
            next_capture += capture_ms;
        }
        const auto samples = usbptt_packet_size(fifo.size() * 2) / 2;
        assert(samples >= 47 && samples <= 49);
        assert(fifo.size() >= samples);
        for (int i = 0; i < samples; ++i) {
            auto value = fifo.front();
            fifo.pop_front();
            if (!started && value == 0)
                continue;
            started = true;
            assert(value == 1 + consumed++ % 30000);
        }
    }
    assert(produced - consumed == fifo.size());
    std::cout << ppm << " ppm：两分钟虚拟 USB 时钟无欠载、溢出或样本乱序\n";
}

int main() {
    descriptors();
    clock_drift(-500);
    clock_drift(0);
    clock_drift(500);
    std::cout << "USB 描述符、唯一输入端点和麦克风静音声明检查通过\n";
}
