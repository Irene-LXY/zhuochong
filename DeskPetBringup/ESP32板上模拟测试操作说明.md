# ESP32 板上模拟测试操作说明

更新日期：2026-12-13。

这套 `board_sim` 固件用于没有屏幕、触摸、电源模块和蜂鸣器时，把虚拟数据交给 ESP32 上的处理代码，再通过 USB 串口查看结果。保留真实 Wi-Fi 配网；模拟命令不会操作外接器件引脚。

**当前状态：代码和测试工具已完成，ESP32 固件已编译通过，电脑端验证已通过；本次尚未烧录或完成板上验收。当前未识别到先前借用板的原生 USB 接口，仅看到另一设备的 COM6，不能直接向 COM6 烧录。**

## 1 先理解哪些是真实的，哪些是模拟的

```mermaid
flowchart LR
    A[电脑输入命令或自动测试脚本] -->|真实USB| B[ESP32运行固件]
    B --> C[实际I²C、触摸、PWM和显示适配源码]
    C --> D[模拟总线和模拟显示接口]
    D -->|操作记录| B
    B -->|真实USB| E[电脑查看SIM_JSON结果]
    B -->|真实Wi-Fi| F[路由器或手机配网]
```

屏幕和触摸的驱动源码被隔离到专用编译单元，在其中将总线、PWM、SPI显示接口、延时和PSRAM申请替换成模拟对象。其他编译单元使用真实USB和Wi-Fi。模拟触摸等待3秒时推进的是虚拟计时，不会让Wi-Fi停住3秒。

显示缓冲使用小型代用句柄，不真的分配两块全屏PSRAM，更不会证明真实PSRAM容量。虚拟点击后的“开始按钮”是坐标范围模型，不是已经完成LVGL实屏页面。天气输入验证的是注入JSON和状态显示，不包含真实天气HTTP请求；虚拟时间也不会修改系统真实时钟。

| 模块 | 输入 | 输出 | 不能由此证明什么 |
|---|---|---|---|
| 电源算法 | 正常、无应答、短读、回读不一致 | 寄存器新值、写入次数、是否允许继续显示初始化 | 实物电压；尚不是接入正式启动流程的PMU驱动 |
| 触摸 | 坐标、按下或松开、缺失或短读 | 有效坐标、按下状态、是否触发演示按钮 | 实屏方向、触摸灵敏度；未使用真实触摸中断 |
| 显示 | 全缓冲、无PSRAM、部分分配失败 | 缓冲容量、局部/全屏模式、像素数量、刷新完成次数 | 屏幕颜色、界面外观、SPI波形 |
| 背光 | 0～100百分比 | 对应0～255占空比 | 实际亮度 |
| 蜂鸣器 | 提示请求、静音开关 | 请求、100ms后停止、静音时不发声的模拟事件 | 实际声音、PWM频率波形 |
| 日期时间 | 指定日期，推进秒数，模拟校时失败 | 跨日、跨月、闰年及待校时状态 | 真实SNTP或RTC表现 |
| 天气 | 天气文字和温度JSON、请求失败 | 数据更新、输入错误、保留且标记旧结果 | 真实天气API可访问性 |
| 演示倒计时 | 开始、暂停、继续、到时 | 剩余毫秒、完成、桌宠庆祝状态、提示事件 | 最终番茄钟页面、轮次和完整专注休息策略 |

SD卡不包含在本套模拟中，第一版核心功能不依赖SD卡。

## 2 新增文件在哪里

固件根目录：`Chappie-Core/5.Firmware/SourceCode/ChappieCore/`。

| 文件 | 用途 |
|---|---|
| `platformio.ini` 的 `board_sim` 环境 | 独立编译模拟版，默认仍是普通联网版 |
| `src/board_sim_drivers.cpp` | 实际驱动源码与模拟接口的隔离封装 |
| `include/board_sim/mocks/` | 模拟I²C、GPIO/PWM、显示与分配接口 |
| `include/board_sim/models.h` | 虚拟日期和演示倒计时 |
| `src/board_sim_cli.cpp` | 命令解析、天气JSON、模拟事件和自检 |
| `DeskPetBringup/tools/onboard_console.py` | 电脑交互终端 |
| `DeskPetBringup/tools/test_onboard_sim.py` | 真实设备上的自动验收脚本，必须指定正确端口 |
| `DeskPetBringup/sim/onboard/` | 在电脑先验证同份适配代码与命令代码 |

## 3 编译和检查烧录文件

如果当前PowerShell在 `嵌入式课设\Chappie-Core`，先执行：

```powershell
cd ..\DeskPetBringup
python -X utf8 tools\build_firmware.py --env board_sim
python -X utf8 tools\flash.py --env board_sim
```

最后一条是检查镜像和地址，**不会烧录**。产物位于 `build/board_sim/`。脚本使用英文临时路径编译，避免中文路径工具链问题。ArduinoJson固定6.21.5，构建时由PlatformIO安装；模拟固件无需下载真实屏幕依赖。

联网版、显示版、板上模拟版是三个不同构建环境，不能混着烧。不能把单独 `firmware.bin` 当作从0地址开始的整片镜像。

## 4 接上正确的板子后烧录

先用数据线连接之前确认过的ESP32-S3板子，查看设备管理器及端口列表：

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -X utf8 tools\onboard_console.py --list
```

之前借用板原生USB标识为 `303A:1001`，当时端口为COM5，重新插拔后可能变化。USB串口转换器也可能连接某块板子，但不能只看到一个端口就认定型号正确。

确定端口后，将下面 `COMx` 替换为实际值，再执行：

```powershell
python -X utf8 tools\flash.py --env board_sim --port COMx --write
```

串口监视器、交互终端和测试脚本一次只打开一个，烧录前先关闭。不能进入下载时：按住BOOT → 短按RESET → 松开RESET → 松开BOOT。

这次烧录沿用原分区，不执行整片擦除，保留NVS中的Wi-Fi。开机仍可能连接原网络或创建配网热点；`sim reset` 只重置模拟状态，不删除Wi-Fi配置，不重启芯片。

## 5 打开交互终端

在 `DeskPetBringup` 目录执行：

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -X utf8 tools\onboard_console.py --port COMx
```

采用PlatformIO自带Python，避免当前Miniconda没有pySerial的问题。打开后输入：

```text
sim help
sim status
sim test
```

输入 `exit` 退出。每条命令最后按回车，不要加反斜线。结果前缀为 `[SIM_JSON]`，每条结果都有 `mode: simulation` 和 `physical_peripherals_driven: false`，避免与实物验收混淆。

`sim test` 的设计预期为19项检查全部通过，需在实际烧入后观察；目前该自检仅在电脑宿主环境执行通过，不能提前填成板上结果。

## 6 逐项演示输入和输出

### 6.1 电源寄存器算法

```text
sim power ok
sim power nack
sim power short
sim power mismatch
```

正常测试预置 `0x28=0xA5`、`0x12=0x81`。LDO2目标字段修改后预期为 `0xC5` 和 `0x85`，说明保留了相邻控制位。JSON显示十进制197、133，`writes=2`。

`nack` 表示器件不回应，`short` 表示读不到完整数据：预期 `ok=false`、`writes=0`。`mismatch` 模拟写入后回读不一致，预期只尝试一次写入，不继续打开LDO2。

这是按对接文档寄存器定义执行的算法检查，不能声称测到了3.0V。

### 6.2 显示和PSRAM异常

```text
sim display full
sim display missing
sim display partial
```

预期：

- `full`：`full_refresh=true`，单块容量 `buffer_pixels=67200`。
- `missing`：局部刷新，单块容量5760像素，即240×24。
- `partial`：局部刷新，释放已申请的那一块，`partial_frees=1`。
- 每种情况都刷新一个4×3矩形：`rectangle_pixels=12`；暂停刷新不写像素，但仍回报完成，因此 `flush_acks=2`。

命令打印的是画面发送记录，不会在电脑生成真实桌宠页面，也不会驱动屏幕引脚。

### 6.3 点击和松手

```text
sim reset
sim touch 120 200 down
sim touch 120 200 down
sim touch 120 200 up
sim touch 240 200 down
sim touch 120 200 missing
sim touch 120 200 short
```

演示按钮范围：`80 <= X < 160`，`180 <= Y < 240`。

第一次按下预期 `demo_start_clicked=true`，启动5秒演示倒计时；连续保持按下不会再次触发，需先松手再按。`X=240`超过屏幕边界，拒绝；芯片缺失时返回无按下，并显示 `virtual_wait_ms=3000`；短读不触发点击。

这里复用了实际触摸驱动的数据读取和坐标解析，但按钮命中是本套演示模型，不代表完整LVGL页面已经验收。

### 6.4 背光与提示音

```text
sim brightness 50
sim brightness 100
sim sound on
sim beep
sim sound off
sim beep
```

亮度50%预期输出 `duty=127`。开声音时出现 `beep_requested_100ms`，到时输出 `beep_stopped`；关声音时输出 `beep_muted`。

模拟蜂鸣器用通道0，背光通道7，避免选到同一对定时器通道；所有操作都在模拟接口里，不产生真实PWM。

### 6.5 日期和校时失败

```text
sim time 2028-02-28 23:59:59
sim advance 1
sim status
sim time 2026-02-29 12:00:00
sim time fail
sim time reset
sim status
```

闰年跨日后预期显示2028-02-29；2026不是闰年，拒绝2月29日。`fail`仅报告校时失败并保留已有时间；`reset`让虚拟时间回到待校时状态。

时间是演示用本地日期，未执行真实网络校时。`sim advance`只推进虚拟日期，不会加速番茄钟、Wi-Fi重试或提示音截止时间。

### 6.6 天气数据

```text
sim weather {"weather":"Sunny","temperature":25}
sim status
sim weather {"weather":"Rain"}
sim weather fail
sim status
```

正常数据更新天气；缺少温度返回错误，不覆盖已有数据；模拟请求失败后保留旧天气，但标记 `weather_cached=true` 和错误原因，避免把旧结果当成刚刷新成功。温度必须是数字，范围为-100到100；天气文字为1～64字节，可使用中文。

这套注入格式是演示内部数据格式，不是某家天气供应商完整接口格式。

### 6.7 倒计时与联动

```text
sim reset
sim sound off
sim pomo start 5
sim pomo pause
sim status
sim pomo resume
```

倒计时按ESP32真实经过时间推进，暂停后剩余毫秒保持不变。继续并到时后输出完成事件，`pet`变成 `celebrate`；静音时依然有这个视觉状态。允许1～3600秒的演示时长，不代表完整番茄钟参数与轮次业务已完成。

## 7 一条命令运行自动验收

先退出交互终端，再运行：

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -X utf8 tools\test_onboard_sim.py --port COMx
```

脚本会验证自检明细、故障输入、点击边界、天气字段、闰年、暂停/继续、静音和超长串口命令等。结果保存到 `evidence/onboard_device_results.json`。只有真实打开端口、收到正确响应并通过检查后，才能标记板上模拟验收通过。

脚本不会烧录、不修改Wi-Fi，也不发送 `ap_info`，避免记录热点密码。若报无响应，先检查是否烧的是 `board_sim`、端口是否正确、是否被其他程序占用。

## 8 已完成与待完成的检查

截至本文编写：

| 检查 | 状态 |
|---|---|
| 原底层驱动回归 | 81项通过；PWM检查已改用与背光不同定时器对的通道0 |
| 新板上模拟适配层的电脑检查 | 42项通过，直接编译同一份适配源码 |
| 新命令代码的电脑检查 | 12项检查通过，包含内置19项自检；这些数字有包含关系，不应相加当成独立功能数 |
| 模拟固件实际ESP32编译 | 通过 |
| 模拟驱动对象物理I/O符号检查 | 通过，没有对真实I²C、SPI或PWM硬件操作函数的引用 |
| 本次板上模拟固件烧录 | 待连接并确认正确的ESP32-S3 |
| 本次板上命令与自动验收 | 尚未执行 |
| 屏幕、电源、触摸和声音实物效果 | 尚无这些外设，未验证 |

电脑检查复现命令，在 `DeskPetBringup` 目录：

```powershell
python -X utf8 sim\onboard\run_tests.py
python -X utf8 sim\onboard\host\compile_run.py
```

第二条需要先构建过 `board_sim`，以取得固定版本ArduinoJson的头文件。它运行真实命令处理代码，但USB由电脑输入输出代替，仍不是ESP32实机测试。

## 9 恢复普通联网固件

不需要模拟时，关闭串口工具，重新烧录普通联网版：

```powershell
python -X utf8 tools\build_firmware.py --env network_only
python -X utf8 tools\flash.py --env network_only --port COMx --write
```

沿用分区、不整片擦除，原Wi-Fi配置可以继续读取。恢复后不再支持 `sim ...` 命令，`info`、`scan`、`provision` 等基础命令仍保留。