# 固件工程

整机界面请用 `pio run -e catmate_n16r2`。此环境直接编译仓库内的 CatMate 应用与资源，运行原配网流程和实际 LVGL 驱动。需要完整的仓库目录，参见[整机接入说明](../../../../CatMate/docs/归总与对接说明.md)。

默认使用 `network_only`：只测试 USB 串口和手机浏览器配网，不初始化未接外设。具体见 `NETWORK_ONLY.md`。

显示环境 `esp32s3box` 使用项目自带的 `include/lv_conf.h`，无需修改 `.pio/libdeps`。首版关闭 FATFS、PNG、GIF，使用 C 数组资源。`src/ChappieCore/replacement/` 保留为原始模板，当前无需复制替换。

LVGL 固定官方仓库 v8.3.1 标签（9024b72），LovyanGFX 固定 0.4.18。显示环境排除 `network_only.cpp`，避免两套 setup/loop 同时参与链接。

底层逻辑仿真在工作区 `DeskPetBringup` 目录运行：

```powershell
python -X utf8 sim\drivers\run_tests.py
```

该测试编译本工程的实际 I2C、CST816、PWM、显示刷新及缓冲代码，外设接口由电脑模拟。实际接线、电压、触摸方向、SPI频率和声音效果仍需实物验证。


## On-board mock peripherals

`pio run -e board_sim` builds a separate firmware with real USB/Wi-Fi and mocked LCD, touch, PMU register operations and PWM. Send `sim help` over USB. No external peripheral GPIOs are driven by the simulation commands. The simulator is not a full LVGL UI or a validation of physical PSRAM or power rails. See the operation guide in the sibling DeskPetBringup folder.
