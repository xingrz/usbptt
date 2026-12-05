# USB PTT

基于 ESP32 的 USB 按键麦克风固件，支持按住讲话与双击持续讲话。
通过标准 USB 音频接口接入电脑，屏幕实时显示声级与麦克风状态。
音频传输、按键交互和板级驱动分离，便于适配不同的原生 USB 板型。

## 使用

使用 USB 数据线连接电脑，在系统或录音软件中选择 **USB PTT** 作为输入。
设备通过 UAC 2.0 提供 48 kHz、16 位单声道音频，只有麦克风输入。

- 开机默认静音。
- 按住讲话键开麦，松开恢复静音。
- 双击切换持续讲话与静音；持续讲话时松开按键仍会传音。
- 再次双击关闭持续讲话；重启后恢复静音。
- 电脑端静音优先生效，按住或双击均不能绕过电脑端静音。

双击为两次不超过 220 ms 的短按，两次释放相隔不超过 300 ms。
静音时 USB 保持连接并传送零音频，切换时清空待发送缓冲。
按键去抖为 15 ms，采集、USB 和电脑录音缓冲还会带来少量延迟。

屏幕显示由绿至黄、红的声级条及峰值保持线。`MUTE` 表示静音，
`HOLD` 表示按住讲话，`LIVE` 表示持续讲话，`FAULT` 表示音频初始化
或采集失败。静音或故障时声级归零。

以下预览直接由固件的屏幕渲染代码生成：

| 持续讲话 | 静音 |
| :---: | :---: |
| ![持续讲话](docs/images/live.png) | ![静音](docs/images/muted.png) |

## 构建与烧录

安装 ESP-IDF **6.1.1** 及目标芯片的工具链，然后加载该环境：

```sh
source <esp-idf>/export.sh
bash tools/test.sh
bash tools/build.sh
bash tools/test-usb.sh
```

首次构建需要网络下载锁定的依赖。板型可在 `idf.py menuconfig` 的
`USB PTT` 菜单选择，支持范围见下表。

固件产物位于 `build/`。`usbptt-firmware.bin` 是包含 Bootloader、分区表
和应用的完整镜像，烧录地址为 `0x0`；`usbptt.bin` 是单独的应用分区。

按板级说明进入下载模式，确认目标串口后烧录：

```sh
idf.py -p <serial-port> flash
```

烧录完成后复位设备，USB 将重新枚举为麦克风。运行时 USB 用于音频，
日志输出至 UART；需要再次烧录时重新进入下载模式。

## 当前支持

| 板型 | 芯片 | 硬件与操作说明 |
| --- | --- | --- |
| M5Stack M5StickS3 | ESP32-S3 | [板级说明](docs/boards/m5sticks3.md) |

新增板型通过 `main/board.hpp` 适配采集、按键和显示，并在 Kconfig 与
CMake 中注册。尚未列出的板型需要提供相应驱动。

## 兼容性与限制

- 适用于带 UAC2 类驱动的 macOS、Linux 和 Windows 10/11；各系统的实测
  范围见[验证记录](docs/validation.md)。
- 不提供主机音量调节，麦克风增益由板级驱动设置。
- 当前 USB VID/PID 为开发标识 `CAFE:4011`，正式产品需分配合适的标识。

## 许可证

[MIT License](LICENSE) © 2026 XiNGRZ。
