#include "usbptt/audio.hpp"
#include "usbptt/control.hpp"
#include "usbptt/meter.hpp"
#include "usbptt/voice.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <climits>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace usbptt;

struct Button {
    Control control;
    uint32_t now;
    explicit Button(uint32_t start = 0, bool held = false) : now(start) {
        control.update(held, now);
    }
    void edge(bool held, uint32_t duration = 50) {
        control.update(held, now);
        if (duration >= Control::debounce_ms) {
            now += Control::debounce_ms;
            control.update(held, now);
            duration -= Control::debounce_ms;
        }
        now += duration;
        control.update(held, now);
    }
    void click() {
        edge(true);
        edge(false);
    }
};

void test_control(uint32_t start) {
    Button b(start);
    assert(!b.control.speaking());
    b.edge(true, 10);
    assert(!b.control.speaking());
    b.edge(false, 20);
    assert(!b.control.speaking());
    b.edge(true, 1000);
    assert(b.control.speaking());
    b.edge(false);
    assert(!b.control.speaking());
    assert(!b.control.latched());
    b.click();
    b.click();
    assert(b.control.speaking() && b.control.latched());
    b.edge(true, 1000);
    b.edge(false);
    assert(b.control.speaking() && b.control.latched());
    b.click();
    b.click();
    assert(!b.control.speaking() && !b.control.latched());
    b.now += 500;
    b.click();
    b.now += 500;
    b.click();
    assert(!b.control.latched());
    // 三击只切换一次，不把第二次释放重复作为下一组首击。
    b.now += 500;
    b.click();
    b.click();
    b.click();
    assert(b.control.latched());
    Button held(start, true);
    held.edge(true, 1000);
    assert(!held.control.speaking());
    held.edge(false);
    held.edge(true);
    assert(held.control.speaking());
    held.edge(false, 1000);
    assert(!held.control.speaking());
}

void test_audio() {
    Audio audio;
    std::array<int16_t, capture_samples> in, out;
    in.fill(12000);
    audio.push(in.data(), in.size());
    assert(audio.pop(out.data(), out.size()));
    assert(std::all_of(out.begin(), out.end(), [](int16_t x) { return x == 0; }));
    audio.enable(true);
    assert(!audio.pop(out.data(), out.size()));
    // 环形缓冲多次回绕仍保持样本顺序。
    for (int n = 0; n < 10000; ++n) {
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = (n * in.size() + i) % 32000;
        audio.push(in.data(), in.size());
        assert(audio.pop(out.data(), out.size()));
        assert(out == in);
    }
    audio.push(in.data(), in.size());
    audio.enable(false);
    assert(audio.size() == 0 && audio.level() == 0);
    audio.push(in.data(), in.size());
    audio.enable(true);
    assert(!audio.pop(out.data(), out.size()));
    // 没有主机读取时更新表头，不保存待发送声音。
    in.fill(16384);
    audio.push(in.data(), in.size(), false);
    assert(audio.size() == 0 && audio.level() > 0.89f && audio.level() < 0.91f);
    std::vector<int16_t> burst(Audio::capacity + 100);
    for (size_t i = 0; i < burst.size(); ++i)
        burst[i] = i;
    audio.push(burst.data(), burst.size());
    assert(audio.overruns() == 100 && audio.size() == Audio::capacity);
    std::vector<int16_t> received(Audio::capacity);
    assert(audio.pop(received.data(), received.size()));
    assert(std::equal(received.begin(), received.end(), burst.begin() + 100));
    in.fill(INT16_MIN);
    audio.push(in.data(), in.size());
    assert(audio.level() == 1);
    audio.reset();
    assert(audio.size() == 0 && audio.level() == 0);
    audio.push(in.data(), in.size());
    audio.silence_queued();
    assert(audio.pop(out.data(), out.size()));
    assert(std::all_of(out.begin(), out.end(), [](int16_t x) { return x == 0; }));
}

double rms(const std::vector<int16_t>& values, size_t from) {
    double sum = 0;
    for (size_t i = from; i < values.size(); ++i)
        sum += static_cast<double>(values[i]) * values[i];
    return std::sqrt(sum / (values.size() - from));
}

std::vector<int16_t> tone(float frequency, float amplitude, size_t count) {
    std::vector<int16_t> result(count);
    for (size_t i = 0; i < count; ++i)
        result[i] = static_cast<int16_t>(
            amplitude * std::sin(2 * 3.141592653589793 * frequency * i / sample_rate));
    return result;
}

void test_voice() {
    Voice voice;
    auto input = tone(1000, 1000, sample_rate);
    std::vector<int16_t> output(input.size());
    voice.process(input.data(), output.data(), input.size(), true);
    assert(std::all_of(output.begin(), output.begin() + Voice::lookahead_samples,
                       [](int16_t x) { return x == 0; }));
    const double speech = rms(output, sample_rate / 2);
    assert(speech > 2790 && speech < 2850); // 1 kHz 保持波形并增加约 12 dB。

    voice.clear();
    input = tone(20, 1000, sample_rate);
    voice.process(input.data(), output.data(), input.size(), true);
    assert(rms(output, sample_rate / 2) < speech / 20);
    input.assign(sample_rate, 1000);
    voice.clear();
    voice.process(input.data(), output.data(), input.size(), true);
    assert(rms(output, sample_rate / 2) < 2); // 去除直流，不放大低频机身振动。

    // 强信号、瞬态及逐渐减小的输入检查前瞻峰值队列和最大输出。
    input = tone(800, 30000, sample_rate);
    for (size_t i = 0; i < input.size(); ++i)
        input[i] =
            static_cast<int16_t>(static_cast<int64_t>(input[i]) * (sample_rate - i) / sample_rate);
    input[sample_rate / 2] = INT16_MIN;
    voice.clear();
    voice.process(input.data(), output.data(), input.size(), true);
    assert(std::all_of(output.begin(), output.end(),
                       [](int16_t x) { return std::abs(static_cast<int>(x)) <= Voice::ceiling; }));
    assert(*std::max_element(output.begin(), output.end()) > 22000);

    voice.clear();
    input.assign(sample_rate, 0);
    voice.process(input.data(), output.data(), input.size(), false);
    assert(std::all_of(output.begin(), output.end(), [](int16_t x) { return x == 0; }));

    // 接点动作前 20 ms 出现冲击，原始边沿通知仍能在送出前撤掉它。
    input.assign(Voice::lookahead_samples, 0);
    input[0] = 30000;
    output.resize(input.size());
    voice.clear();
    voice.process(input.data(), output.data(), sample_rate * 20 / 1000, true);
    assert(std::all_of(output.begin(), output.begin() + sample_rate * 20 / 1000,
                       [](int16_t x) { return x == 0; }));
    voice.button_edge();
    const size_t blocked = Voice::guard_samples + Voice::lookahead_samples;
    input = tone(1000, 1000, blocked + sample_rate / 2);
    output.resize(input.size());
    // 模拟 5 ms 采集块，途中模式切换不能清除剩余的按键保护。
    for (size_t i = 0; i < input.size(); i += capture_samples) {
        if (i == capture_samples)
            voice.clear();
        voice.process(input.data() + i, output.data() + i,
                      std::min(capture_samples, input.size() - i), true);
    }
    assert(std::all_of(output.begin(), output.begin() + blocked, [](int16_t x) { return x == 0; }));
    assert(rms(output, output.size() - sample_rate / 4) > 2790);

    // 开麦、静音、重新开麦后，不允许历史音频从前瞻延迟线中重新出现。
    voice.process(input.data(), output.data(), input.size(), false);
    voice.clear();
    input.assign(input.size(), 0);
    voice.process(input.data(), output.data(), input.size(), true);
    assert(std::all_of(output.begin(), output.end(), [](int16_t x) { return x == 0; }));
}

void preview(const std::string& path, Status status, float level) {
    Meter meter;
    meter.update(level, status, 1000);
    // 前后哨兵由 ASan 一并检查，验证图形不会越过面板边界。
    std::vector<uint16_t> pixels(135 * 240);
    meter.render(pixels.data(), 135, 240);
    std::ofstream file(path, std::ios::binary);
    file << "P6\n135 240\n255\n";
    for (uint16_t pixel : pixels) {
        const char rgb[] = {static_cast<char>(((pixel >> 11) & 31) * 255 / 31),
                            static_cast<char>(((pixel >> 5) & 63) * 255 / 63),
                            static_cast<char>((pixel & 31) * 255 / 31)};
        file.write(rgb, 3);
    }
    assert(file.good());
    meter.update(1, Status::live, UINT32_MAX - 20);
    meter.update(0, Status::muted, 5);
    meter.render(pixels.data(), 135, 240);
    // 静音必须立即清掉已点亮的条及峰值。
    assert(pixels[6 * 135 + 6] == pixels[213 * 135 + 6]);
}

int main(int argc, char** argv) {
    test_control(0);
    test_control(UINT32_MAX - 100);
    test_audio();
    test_voice();
    if (argc == 2) {
        preview(std::string(argv[1]) + "/live.ppm", Status::live, 0.94f);
        preview(std::string(argv[1]) + "/hold.ppm", Status::hold, 0.68f);
        preview(std::string(argv[1]) + "/muted.ppm", Status::muted, 1);
        preview(std::string(argv[1]) + "/fault.ppm", Status::fault, 1);
    }
    std::cout << "按键、音频缓冲、语音增益/限幅、按键声保护和屏幕渲染通过\n";
}
