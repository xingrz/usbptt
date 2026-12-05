// 直接编译锁定版本的包长控制器，避免在测试里复制另一份算法。
#include "class/audio/audio_device.c"
uint16_t usbptt_packet_size(uint16_t count) {
    const uint16_t sizes[] = {94, 96, 98};
    return audiod_tx_packet_size(sizes, count, 1920, 98);
}
