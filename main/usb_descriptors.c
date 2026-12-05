#include "esp_mac.h"
#include "tusb.h"
#include <stdio.h>
#include <string.h>

static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = 64,
    // 开发用标识，可在产品分配到正式 VID/PID 后替换。
    .idVendor = 0xcafe,
    .idProduct = 0x4011,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

// 固定 48 kHz 的异步 UAC2 输入，仅主音量通道提供静音，不声明音量控制。
static const uint8_t configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_AUDIO_MIC_ONE_CH_DESC_LEN, 0, 500),
    TUD_AUDIO_DESC_IAD(0, 2, 0),
    TUD_AUDIO_DESC_STD_AC(0, 0, 4),
    TUD_AUDIO_DESC_CS_AC(0x0200, AUDIO_FUNC_MICROPHONE,
                         TUD_AUDIO_DESC_CLK_SRC_LEN + TUD_AUDIO_DESC_INPUT_TERM_LEN +
                             TUD_AUDIO_DESC_OUTPUT_TERM_LEN +
                             TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL_LEN,
                         0),
    TUD_AUDIO_DESC_CLK_SRC(4, AUDIO_CLOCK_SOURCE_ATT_INT_FIX_CLK,
                           AUDIO_CTRL_R << AUDIO_CLOCK_SOURCE_CTRL_CLK_FRQ_POS, 1, 0),
    TUD_AUDIO_DESC_INPUT_TERM(1, AUDIO_TERM_TYPE_IN_GENERIC_MIC, 0, 4, 1,
                              AUDIO_CHANNEL_CONFIG_FRONT_CENTER, 0, 0, 0),
    TUD_AUDIO_DESC_OUTPUT_TERM(3, AUDIO_TERM_TYPE_USB_STREAMING, 0, 2, 4, 0, 0),
    TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL(2, 1, AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS,
                                            0, 0),
    TUD_AUDIO_DESC_STD_AS_INT(1, 0, 0, 4),
    TUD_AUDIO_DESC_STD_AS_INT(1, 1, 1, 4),
    TUD_AUDIO_DESC_CS_AS_INT(3, 0, AUDIO_FORMAT_TYPE_I, AUDIO_DATA_FORMAT_TYPE_I_PCM, 1,
                             AUDIO_CHANNEL_CONFIG_FRONT_CENTER, 0),
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2, 16),
    TUD_AUDIO_DESC_STD_AS_ISO_EP(
        0x81, TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ASYNCHRONOUS | TUSB_ISO_EP_ATT_DATA, 98, 1),
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK, 0, 0, 0),
};
_Static_assert(sizeof(configuration) == TUD_CONFIG_DESC_LEN + TUD_AUDIO_MIC_ONE_CH_DESC_LEN,
               "UAC 描述符长度不一致");

const uint8_t* tud_descriptor_device_cb(void) {
    return (const uint8_t*)&device;
}

const uint8_t* tud_descriptor_configuration_cb(uint8_t index) {
    return index == 0 ? configuration : NULL;
}

const uint16_t* tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    static uint16_t result[33];
    static char serial[13];
    const char* strings[] = {NULL, "XiNGRZ", "USB PTT", serial, "Microphone"};
    size_t length;
    if (index == 0) {
        result[1] = 0x0409;
        length = 1;
    } else {
        if (index >= sizeof(strings) / sizeof(strings[0]))
            return NULL;
        if (index == 3 && !serial[0]) {
            uint8_t mac[6];
            if (esp_read_mac(mac, ESP_MAC_WIFI_STA) != ESP_OK)
                return NULL;
            snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2],
                     mac[3], mac[4], mac[5]);
        }
        length = strlen(strings[index]);
        if (length > 32)
            length = 32;
        for (size_t i = 0; i < length; ++i)
            result[1 + i] = strings[index][i];
    }
    result[0] = (TUSB_DESC_STRING << 8) | (2 * length + 2);
    return result;
}
