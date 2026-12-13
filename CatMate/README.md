# CatMate · 桌宠与番茄钟

CatMate 使用 LVGL 8.3.1，界面大小为 240 × 280。开始专注后，小猫会陪你读书。单击摸摸、双击逗玩、滑动安抚，互动结束后小猫回到当前计时状态。专注到点后先庆祝，再进入休息。

![专注、摸猫与休息的界面过渡](docs/桌宠过渡.gif)

## 快速体验

下面的命令都在 `CatMate/` 目录运行。

- **HTML**　直接打开 [交互原型](ui_design/catmate_ui_demo_v3.html)。要联动仓库里的配网模拟器，运行 `python3 ui_design/catmate_preview.py --open`，需要 Python 3 和 C++ 编译器。
- **macOS**　安装 Apple 命令行开发工具后运行 `./十秒体验.command`，点击「番茄钟 → 开始专注」。运行 `./启动模拟器.command` 使用正式时长。
- **Windows**　使用支持 C++17 的编译器和 CMake 3.18 以上版本，依次运行 `cmake -S sim -B build/win` 和 `cmake --build build/win --config Release`，打开生成的 `CatMate.exe`。

桌面模拟器在终端输入 `wifidone` 后校准北京时间并查询武汉天气。按 W 可切换示例天气。正式模式默认专注 25 分钟、短休 5 分钟，每完成 4 轮长休 15 分钟。体验模式对应 10、5、8 秒。

## 代码与验证

| 位置 | 内容 |
| --- | --- |
| [src/ui.cpp](src/ui.cpp) | 首页、桌宠动作、手势、番茄钟页面、天气、日历与设置 |
| [src/pomodoro.hpp](src/pomodoro.hpp) | 计时、暂停、继续、跳过和完成轮数 |
| [src/ui.hpp](src/ui.hpp) | 时间、网络、天气、存储和提示音的对接接口 |
| [sim](sim) 和 [assets](assets) | 桌面模拟器、猫图、天气图标和中文字库 |
| [bench](bench/README.md) | ESP32-S3 的无屏渲染、串口输入和 SPI 实屏测试 |

在 Mac 运行 `python3 bench/logic.py` 可自动检查 8 组交互场景。加 `--manual` 可逐条输入手势和天气数据。板端测试使用模拟触摸和服务数据，真实触摸、供电及联网服务还需接入整机。

LVGL 源码与许可收录在 [vendor](vendor) 的固定版本归档中。中文字体使用 Noto Sans CJK SC 子集，见[字体许可](assets/OFL.txt)。


## 仓库 integration

See [integration notes](docs/归总与对接说明.md) for module ownership, Ports callbacks and Windows build steps. This source package is archived alongside the existing firmware; it is not yet a combined firmware. The supplied ESP32 environments target N16R8/OPI and must be adapted before use on the N16R2/QSPI course board.
