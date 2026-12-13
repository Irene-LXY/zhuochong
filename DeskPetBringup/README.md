# 桌宠无硬件准备工程

新增：可将虚拟外设测试烧到ESP32运行，见[ESP32板上模拟测试操作说明](ESP32板上模拟测试操作说明.md)。构建环境为`board_sim`；截至2026-12-13已编译与电脑测试通过，本次仍待接入正确设备烧录，不能作为板上已通过结果。

初次了解项目可先阅读[底层驱动与联网配置架构详解](底层驱动与联网配置架构详解.md)：按术语、引脚、启动、各模块调用、配网状态机和实物联调顺序说明，区分当前实现与后续设计。

这是**首板验收工具和仿真目录**，不是四功能成品。根据用户后续要求，联网测试固件已导入原 Chappie-Core 工程，新增默认 `network_only` 环境，原显示 Demo 保留。

2026-12-06 已在 COM5 的借用板上实测：ESP32-S3、16 MiB Flash；`network_only` 烧录校验通过，启动后串口 `info` 正常回复，设备热点已经开启。测试不依赖 PSRAM，显示 PSRAM=0 是主动关闭初始化，不代表芯片实际没有 PSRAM。

**当前优先使用原工程的 `network_only`。** 本目录独立的 `bringup/no_psram` 是基础参考环境；它们不是此次借用板的验收入口。

目标硬件：ESP32-S3-WROOM-1-N16R2（16 MiB Flash + 2 MiB Quad PSRAM）。首次/重新配网使用手机浏览器，小屏幕以后只负责显示热点和入口。

## 现在可以做什么

1. 确认工具：VS Code + PlatformIO 插件已经安装；ESP32 平台、编译器、Arduino 框架和 esptool 由 PlatformIO 管理。
2. 查看 `硬件引脚与待确认项.md`，将最后一段清单发给硬件同学。**GPIO表来自原理图，不是凭开发板名字猜的。**
3. 双击 `打开配网仿真.cmd`，按窗口提示在电脑浏览器访问 `http://127.0.0.1:8765`。
4. 点击扫描，选择 `DemoHome-2.4G`，输入测试密码 `deskpet123`，查看成功过程；重新启动仿真后试错误密码，20秒后显示失败。
5. 编译原工程的 `network_only` 镜像，检查分区、内存模式和镜像信息。

仿真中网络列表、路由器应答、NVS写入是假的；配网页面和 C++ 配网状态机与下位机共用。不要在仿真里输入真实密码。本地网页仅绑定 127.0.0.1，供当前电脑预览。

## 工程目录

```text
include/board_pins.h     GPIO 集中配置
include/network_flow.h  固件与 Windows 仿真共用的配网状态机
include/portal.h        手机网页（编入 Flash，不需要 SD 卡）
src/main.cpp            USB诊断、I²C探测、SoftAP、WebServer、NVS
platformio.ini          固定 ESP32 平台与 N16R2 参数
partitions.csv          16MiB芯片内的分区；单应用，不支持 OTA
sim/                    C++逻辑仿真、HTTP网页预览与测试
tools/                  编译辅助脚本
build/                  生成的固件、仿真程序与日志
evidence/               原理图依据和测试记录
```

## 编译方式

在本目录的 PowerShell 执行：

```powershell
python -X utf8 tools\build_firmware.py --env network_only
python -X utf8 tools\flash.py --env network_only
```

脚本自动将原工程源文件复制到 `%TEMP%\DeskPetOriginalBuild` 的英文路径中编译，再将产物复制回 `build\network_only`。这样避免 Windows 下中文路径导致旧 ESP32 工具链出错。源文件以原工程为准，请不要编辑临时副本。第二条命令只检查文件和地址，不会打开串口。

电脑如果有多个 Python，不必重新安装 Python：PlatformIO 自带独立 Python 和 pySerial。当前普通终端的 `python` 指向 Miniconda，普通终端找不到 `pio` 不代表 PlatformIO 没安装；可使用 PlatformIO Terminal 或完整路径。

## 拿到板子后的烧录

1. 先让硬件组测量主控3.3V、EN和屏幕电源。软件不能补救电源接错。
2. 插支持数据传输的 USB-C 线。在设备管理器查看 COM 口。
3. 如没有进入下载：按住 SW3/BOOT → 按一下 SW2/RESET → 松开 RESET → 松开 BOOT。
4. 本工程先编译，再执行（当前借用板实际为 COM5，重新插拔后需核对）：

```powershell
python -X utf8 tools\flash.py --env network_only --port COM5 --write
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor --port COM5 --baud 115200
```

如果 `pio` 不在 PATH，可将命令中的 `pio` 换成 `& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"`。

5. 上传后按 RESET，USB可能重新枚举，必要时重新选择 COM 口。不能把应用 `firmware.bin` 单独按 0x0 写入空芯片。
6. 在串口监视器发送 `info`（带换行）。本次 `network_only` 预期 Flash=16777216、PSRAM=0；可用内存小于总容量是正常的。
7. 后续确认借用板或正式板确实是 N16R2 后，再启用 `BOARD_HAS_PSRAM` 并检查是否读出 2097152 字节。当前配网测试不依赖它。

**这个基础固件暂不点亮屏幕。** 屏幕/触摸/蜂鸣器/SD的引脚已整理，但电压、共享复位和启动脚需要确认后再启用。即使它烧录成功，也不能据此断言整机功能已通过。

## 真机首次配网

1. 无保存配置时，设备建立 `DeskPet-XXXXXX` 热点。
2. 基础固件发送串口命令 `ap_info` 查看设备热点密码（首次随机生成并保存，重启保持不变）。未来屏幕调通后显示这组信息，日常使用不需要电脑。
3. 手机连接热点，若提示“没有互联网”，选择继续保持连接。
4. 浏览器打开 `http://192.168.4.1`。自动弹窗仅尽力支持，手动地址始终作为入口。
5. 在网页扫描或输入家里的 **2.4 GHz** Wi-Fi，输入密码，点击“测试并保存”。
6. 最多等待20秒；只有获得路由器 IP 且 NVS 保存成功才报告成功。Wi-Fi密码和SSID作为一个配置记录写入。
7. 成功后保留热点约5秒供手机查询结果，然后关闭热点。手机可切回正常网络。
8. 失败不覆盖旧凭据，热点保留，允许修改后重试。测试过程中 AP/STA 共用射频，切换信道可能导致手机短暂断开；重新连接设备热点查看结果。

已有配置的上电自动连接；断线后按5、10、20、40、60秒间隔重试，最大60秒。重新配网发送 `provision`，以后接到设备“设置→网络设置→重新配网”按钮。重新配网不等于清空旧配置。

本版只验证普通个人 Wi-Fi 的连接，不支持校园网网页认证或企业账号认证。获得 IP 只表示连接路由器，不表示互联网可达；天气/校时的成功失败由后续各服务分别判断。

## 串口命令

| 命令 | 用途 |
|---|---|
| `info` | 芯片、Flash、PSRAM、可用堆、网络状态 |
| `provision` | 开启重新配网，保留旧凭据 |
| `ap_info` | 本地查看临时设备热点凭据；不显示家庭 Wi-Fi 密码 |
| `scan` | 异步扫描并输出发现的2.4GHz网络数量 |
| `i2c` | 在 GPIO11/12 进行地址 ACK 探测，不写 PMU 配置寄存器 |

## 测试方式与边界

```powershell
cmd /c sim\build_sim.cmd
python -X utf8 sim\test_portal.py
python -X utf8 sim\drivers\run_tests.py
```

- 底层驱动直接编译实际固件中的 I²C、触摸、PWM 与显示适配代码，在模拟接口上运行 81 项断言，全部通过。覆盖外设缺失、通信失败、坐标越界及 PSRAM 分配失败等路径，详见[底层驱动仿真测试报告](底层驱动仿真测试报告.md)。
- `esp32s3box` 显示环境已使用实际 ESP32-S3 工具链交叉编译通过，可运行 `python -X utf8 tools\build_firmware.py --env esp32s3box` 复现。它尚未在连接显示外设的板上验收。
- C++状态机在 Windows 本机实际运行，包括超时、保存失败、断线重连和毫秒计数回绕。
- HTTP测试通过真实的本地网页服务器请求验证提交、查询和失败路径。
- 这不是 ESP32 指令级仿真，不验证射频、Flash实际读写、PSRAM真实容量、触摸、显示和 PMU 电压。
- 本机没有 Wokwi 扩展；本次逻辑验证无需登录云端仿真，也无需安装 Wokwi。以后即使使用 Wokwi，仍不能替代本板 AXP173 和屏幕电气验证。

## 后续开发顺序

1. 基础固件真机烧录、独立启动、内存识别、手机配网。
2. 根据最终硬件方案增加 PMU 初始化，再进行低速屏幕点亮和触摸测试。
3. 显示驱动已加入内部 RAM 小缓冲、局部刷新降级路径，接屏后验证 PSRAM 和实际显示效果。
4. 实现番茄钟、桌宠、日历页面；番茄钟使用单调计时，不依赖网络校时。
5. 接入 SNTP 和天气服务。日历月历本地计算，网络只提供当前日期/时间。
6. 最后按需要做电脑配置工具。没有必要先安装 Arduino IDE、Keil、CH340驱动或独立图形烧录工具。

基础联网固件已纳入原工程的独立环境；与 LVGL 显示/四功能应用尚未整合，不代表成品已经完成。

## 借用板的原程序备份

烧录前已保存前1 MiB：`backups/borrowed_before_test_first_1MiB.bin`，并校验传输MD5与芯片端Flash MD5一致。该区域包含本次写入的引导程序、分区表、应用程序和NVS；剩余15 MiB未写入。它是覆盖范围的备份，**不是完整16 MiB镜像**。首次使用esptool默认大窗口读取时发生数据损坏，随后用单包窗口完成了已校验备份。

需要归还恢复时，用 esptool 将这份备份按0x0写回，并保持原始头参数（`--flash_mode keep --flash_freq keep --flash_size keep`）；不要擦除整片。不要公开上传备份，其中可能有借用前的配置。
