# M5Stack M5StickS3

## 硬件

- ESP32-S3，8 MB Flash、8 MB 八线 PSRAM。
- ES8311 模拟麦克风，固定模拟增益 30 dB、数字增益 0 dB。
- 135×240 LCD，以纵向声级表利用长条显示区域，仅留小边距与底部状态。
- 正面 KEY1（GPIO11）作为讲话键；侧面功能键没有开麦操作。
- 电源按键及电池行为沿用板载电源控制器。

驱动位于 `main/boards/m5sticks3.cpp`，使用 M5Unified 初始化硬件。

## 下载模式

连接 USB 数据线，按住电源键，待绿灯闪烁后释放，设备进入下载模式。
确认目标串口后按 [README](../../README.md#构建与烧录) 烧录固件。
烧录完成后单击一次电源键复位，启动固件。

运行时原生 USB 用于音频，不能通过同一根 USB 线使用串口 monitor。

硬件资料：[M5Stack StickS3](https://docs.m5stack.com/en/core/StickS3)。
