# ESP32-S3 桌宠

当前完成主控板的固件烧录、USB串口通信和手机浏览器Wi-Fi配网。测试不需要连接屏幕、触摸、蜂鸣器、PMU或SD卡。

最终业务范围为桌宠互动、天气、番茄钟和日历；这些业务尚未全部实现。

首次了解各模块的引脚、启动次序、驱动调用链及配网状态机，可阅读[底层驱动与联网配置架构详解](DeskPetBringup/底层驱动与联网配置架构详解.md)。文档区分当前已验证内容与后续设计。

## 已验证的功能

| 项目 | 结果 |
|---|---|
| 主控识别 | 实测 ESP32-S3 revision v0.2，16 MiB Quad Flash |
| 编译与烧录 | PlatformIO编译成功；真机写入校验通过 |
| USB串口 | 连续20次查询均完整回复，测试期间无重启 |
| 手机配网 | 设备建立SoftAP热点，手机浏览器打开配置页并连接目标路由器 |
| 配置保存 | 连接取得IP后保存NVS；重启后能读取并自动重连 |
| 热点密码 | 首次生成后保存；实测重启保持不变 |
| 无线扫描 | 真机扫描到附近2.4 GHz网络 |
| 局域网通信 | 电脑Ping设备4次全部收到回复 |
| 软件逻辑测试 | 22项共用C++状态机检查、13项本地HTTP检查通过 |
| 底层驱动模拟检查 | 81项断言通过，覆盖I²C、触摸、PWM和显示缓冲降级 |
| 显示固件编译 | `esp32s3box` 实际ESP32-S3交叉编译通过，未进行屏幕实物验收 |

重启实测中第一次连接超时，自动重试后约46秒时确认连接成功。上述结果不代表已验证外网访问、SNTP、天气API、PSRAM容量或显示触摸硬件。

## 目录

```text
Chappie-Core/5.Firmware/SourceCode/ChappieCore/
  platformio.ini          默认 network_only 环境
  src/network_only.cpp   目前实际烧录的联网测试固件
  src/ChappieCore/        保留的显示、触摸等底层代码
  include/               配网状态机、网页及硬件引脚
  NETWORK_ONLY.md        联网测试说明
DeskPetBringup/
  tools/                 编译、烧录、串口诊断辅助工具
  sim/                   共用状态机的电脑仿真与网页预览
  evidence/              不含凭据的测试记录
  README.md              详细实施说明
```

## 编译

安装 VS Code 和 PlatformIO IDE 扩展。框架及工具链由PlatformIO安装；无需Arduino IDE或Keil。

固定平台版本 `espressif32@6.9.0`，Arduino-ESP32 2.0.17。原生USB使用CDC串口。`network_only` 配置16 MiB Flash，暂不启用PSRAM。

在英文路径打开固件目录，用PlatformIO Terminal执行：

```powershell
pio run -e network_only
pio run -e network_only -t upload --upload-port COM5
pio device monitor --port COM5 --baud 115200
```

COM5是此次实测端口，其他电脑请按设备管理器修改。当前显示的开发板模板名称可能包含N8，但工程显式覆盖为16MB Flash；借用板容量已实际读取确认，不应把本配置直接烧到未知容量的板子。

Windows中文路径推荐在`DeskPetBringup`目录使用暂存构建脚本：

```powershell
python -X utf8 tools\build_firmware.py --env network_only
python -X utf8 tools\flash.py --env network_only
python -X utf8 tools\flash.py --env network_only --port COM5 --write
```

第二条仅检查镜像文件与地址，第三条才写入设备。编译产物在本机生成，不上传借用板Flash备份。无自动下载时，按住BOOT、短按RESET、松开RESET、松开BOOT。

## 手机配网

1. 无配置时设备创建 `DeskPet-XXXXXX` 热点。
2. 在串口发送 `ap_info`（以换行结束），查看本设备的热点密码。
3. 手机连接该热点，出现“无互联网”时保持连接。
4. 浏览器访问 `http://192.168.4.1`。
5. 扫描或输入目标2.4 GHz Wi-Fi，填写该Wi-Fi密码，点击“测试并保存”。
6. 成功后设备保存配置并关闭临时热点；以后开机自动连接。

家庭Wi-Fi密码不写入源代码，也不会由查询接口返回。设备热点密码与家庭Wi-Fi密码不同。配置页关闭后旧地址不可访问是正常现象。本版不支持校园网网页认证或企业Wi-Fi账号认证。

可用串口命令：`info`查询状态；`scan`扫描网络数量；`ap_info`查看设备热点信息；`provision`重新配网。日常连接失败会自动重试，不会直接清空已有凭据。

## 无硬件仿真

Windows安装Visual Studio 2022 C++桌面开发工具后，在`DeskPetBringup`运行：

```powershell
cmd /c sim\build_sim.cmd
python -X utf8 sim\test_portal.py
python -X utf8 sim\drivers\run_tests.py
python -X utf8 sim\portal_sim.py
```

浏览器打开 `http://127.0.0.1:8765`，模拟网络为 `DemoHome-2.4G`，公开测试密码为 `deskpet123`。仿真采用与本次固件一致的C++状态机，射频、DHCP和NVS由模拟结果替代；不等于整板电气仿真。无需在模拟网页填写真实凭据。

底层测试编译实际驱动源码，以模拟接口覆盖设备缺失、总线错误、触摸坐标边界、PSRAM缺失与分配失败。已修复触摸无限等待、I²C错误数据及显示缓冲降级等问题，详见[测试报告](DeskPetBringup/底层驱动仿真测试报告.md)。81为各场景累计断言数。AXP173电源驱动尚未实现，SD卡未纳入本次测试。

显示环境可在 `DeskPetBringup` 中运行 `python -X utf8 tools\build_firmware.py --env esp32s3box` 复现编译；屏幕供电和接线确认后再进行实物验证。LVGL固定官方Git标签v8.3.1，配置文件位于工程include目录。

## 后续工作

先确认屏幕供电和共享复位时序，再逐项接入显示、触摸、番茄钟、桌宠、校时、日历和天气。原`esp32s3box`环境保留供显示适配使用，尚未完成整板验收；当前只使用`network_only`。

## 来源与许可

底层参考 [Forairaaaaa/Chappie-Core](https://github.com/Forairaaaaa/Chappie-Core)，保留MIT许可证和原有版权声明。本仓库补充了主控板联网验收环境、手机网页配网、NVS配置管理及测试工具。LovyanGFX、LVGL和Arduino-ESP32等依赖遵循各自许可证。


## On-board simulation firmware

The `board_sim` environment runs virtual-peripheral tests on the ESP32 while retaining real USB and Wi-Fi. It never drives external LCD/touch/PMU/PWM pins. Build and host checks are complete; this revision has not yet been flashed or accepted on the borrowed board. See [operation guide](DeskPetBringup/ESP32板上模拟测试操作说明.md) for commands and actual validation scope.


## CatMate application source

User-supplied teammate code is now collected under [CatMate](CatMate/README.md): LVGL UI, pet gestures, Pomodoro logic, calendar/weather/settings pages, desktop simulators and resources. See [integration notes](CatMate/docs/归总与对接说明.md). It is not yet connected to the existing board firmware. Earlier application-progress statements describe the original firmware; receipt of CatMate adds application sources but does not establish hardware integration or acceptance. Supplied ESP32 settings target N16R8, while the course board targets N16R2.
