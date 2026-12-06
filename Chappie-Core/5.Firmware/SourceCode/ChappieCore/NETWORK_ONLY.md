# 只测试主控板的烧录和 Wi-Fi

当前默认环境为 `network_only`。用于借来的 ESP32-S3 主控板，不要求连接屏幕、触摸、蜂鸣器、PMU或TF卡。

- 固定 espressif32 6.9.0 / Arduino-ESP32 2.0.17。
- 配置为16 MiB Quad Flash；COM5借用板已实际读出这一容量。
- 不初始化PSRAM；借用板的PSRAM型号尚未实测。
- `build_src_filter` 仅编译 `src/network_only.cpp`，排除原LVGL演示和硬件驱动初始化。
- USB CDC 日志和手机浏览器配网正常工作后，再逐项接入外设。
- 原 `esp32s3box` 显示环境保留，并补充N16R2配置；当前无屏幕时不要烧录该环境。

Windows中文路径下推荐从工作区的 `DeskPetBringup` 目录执行：

```powershell
python -X utf8 tools\build_firmware.py --env network_only
python -X utf8 tools\flash.py --env network_only
```

第二条只检查镜像与烧录地址。确认目标 COM 后实际烧录：

```powershell
python -X utf8 tools\flash.py --env network_only --port COM5 --write
```

如直接在英文路径的原工程中用 PlatformIO：

```powershell
pio run -e network_only
pio run -e network_only -t upload --upload-port COM5
pio device monitor --port COM5 --baud 115200
```

串口命令：`info`查询状态，`scan`测试2.4 GHz无线扫描，`ap_info`显示临时设备热点信息，`provision`重新进入配网。

手机连接设备热点后访问 http://192.168.4.1，选择家中Wi-Fi并输入密码。密码不必发给开发者，也不编译进源代码。

说明：`network_only.cpp`及三个配置头文件是本次从`DeskPetBringup`基础工程导入的实际源码副本，后续在本工程修改即可。电脑仿真对应此次导入版本；修改状态机后应同步更新仿真版本重新验证。
