# ESP32-S3 测试

测试配置面向 ESP32-S3-N16R2（16 MiB Flash、2 MiB Quad PSRAM）。三个环境都从同一仓库的 ChappieCore 工程读取分区表，请勿只复制 CatMate 目录。整机请使用[单独的整机环境](../docs/归总与对接说明.md)。

安装 PlatformIO 后，在 `CatMate/` 下选择一种环境构建。下例生成串口逻辑测试的合并镜像和 SHA-256 校验文件。

```sh
pio run -e logic_s3 -t bench_image
```

| 构建环境 | board.py 烧录命令 | 启动测试 |
| --- | --- | --- |
| `logic_s3` | `flash-logic` | 电脑安装 pyserial，运行 `python3 bench/logic.py --port "$PORT"` |
| `headless_s3` | `flash` | 打开串口，输入 `bench` 跑一轮或 `bench20` 跑 20 轮 |
| `spi_s3` | `flash-spi` | 接好屏幕后输入 `spi5`，确认红绿蓝色条与白边，再输入 `bench` |

构建后镜像名带 `catmate-n16r2-` 前缀。旧版 N16R8 文件不能混用。确认实物模组型号，读出 16 MiB Flash 并不能确定 PSRAM 类型。`board.py` 的测试写入会跳过 NVS 区域。把合并镜像从零地址整段写入会覆盖该区域，`restore` 则仍会恢复完整备份。

## 连接和烧录

使用原生 USB 接口，按 `pio device list` 的结果替换端口。首次写入前备份原固件。以下命令逐行执行，确认芯片为 ESP32-S3、Flash 为 16 MB，备份成功后再烧录。

```sh
pio device list
PORT=/dev/cu.usbmodem1101
python3 bench/board.py info "$PORT"
python3 bench/board.py backup "$PORT"
python3 bench/board.py flash-logic "$PORT"
python3 bench/logic.py --port "$PORT"
```

无屏渲染和 SPI 测试使用 `python3 bench/board.py monitor "$PORT"` 打开串口。每次只开一个串口工具。首次备份保存在 `~/CatMate-board-backups/`，用 `python3 bench/board.py restore "$PORT"` 恢复。

逻辑测试使用虚拟时间。加 `--manual` 后，可输入 `tap 108 100` 和 `wait 400` 看摸猫反馈，或输入 `weather rain 15` 和 `wait 9100` 看雨天打盹。`probe 0x15` 仅在板端检查指定 I²C 地址是否应答。

SPI 测试按 ST7789T3、240 × 280 配置。先核对[引脚和供电](../docs/硬件资料与IO接口.csv)。测试固件需要外部供好屏电源，GPIO48 接背光驱动使能端。串口 fps 按每次 LVGL 刷新最后一块像素传完的时间计算。

## macOS 的 ROM 下载模式

若卡在 Stub running 后读不到 Flash ID，可准备独立的 esptool 环境，再给 info、backup 和烧录命令加 `--rom`。

```sh
python3 -m venv "$HOME/Library/Caches/CatMate/esptool-4.11"
"$HOME/Library/Caches/CatMate/esptool-4.11/bin/python" -m pip install esptool==4.11.0
```
