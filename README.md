# aimika_bridge 固件

> 让AI米卡成为AI时代第一快全功能的小小开发板

威芯米 AI 米卡（PIC18F27Q10 / CN2710）上的**串口桥接固件**：电脑上位机通过串口发命令，固件执行 OLED、按键、蜂鸣器、扬声器、LED、马达、I²C 传感器、红外与 SRAM 等操作。上位机可生成画面与音乐，固件本身也内置启动画面、本地状态界面与电源监测。

**这份文档给谁看**：普通使用者直接用 [SDK](https://github.com/HonestQiao/aimika_bridge-sdk) 即可，不必烧录固件（固件已预烧在板上；需要重新烧录时从本仓库获取发布版 hex，SDK 不再随包附带固件）。本 README 面向需要**自行烧录、了解双模式硬件、或改动固件**的人。

- 固件版本：**v1.2.0**，协议版本 **1**
- 编译配置：XC8 v4.00，`-O0`，DFP `PIC18F-Q_DFP/1.31.492`，发布版 `AIMIKA_BRIDGE_DIAG=0`
- 配套 SDK：<https://github.com/HonestQiao/aimika_bridge-sdk>（SDK 不随包附带固件，发布版 hex 统一由本仓库提供）

仓库提供两份同一版本的应用固件，按板上是否已烧入 [bootloader](https://github.com/HonestQiao/aimika-bootloader) 选择：

| 固件 | 地址 | 烧录方式 | 说明 |
| --- | --- | --- | --- |
| `firmware/aimika_bridge_v1.2.0.hex` | `0x0000` 起 | MPLAB SNAP | 默认发布版，与 bootloader 无关，md5 `07be2618dc906fb138c5a73915be83a4` |
| `firmware/aimika_bridge_v1.2.0_app.hex` | `0x0800` 起 | Type-C 串口 | 需先烧入引导块，用 `-mcodeoffset=0x800` 编译，md5 `81d04a0d4c558854123d70059ddf85a8` |

两份固件功能、命令集与版本号完全一致，仅链接起始地址不同。

![AI 米卡开发板全貌（USB 模式，OLED 显示本地状态界面与时钟）](docs/board_overview.jpg)

## 快速上手

1. **烧录**：按 [烧录](#烧录) 一节选择 SNAP 或 Type-C 串口方式，烧入对应版本的 hex（SNAP 用 `./flash.sh firmware/aimika_bridge_v1.2.0.hex`，串口用 `./flash_app.py --hex firmware/aimika_bridge_v1.2.0_app.hex`）。
2. **开机看屏**：OLED 先播放约 2 秒启动画面，再进入本地状态界面，显示串口模式、连接方式、SW2 拨位与电池状态，见 [启动画面与主界面](#启动画面与主界面)。
3. **验证**：电脑串口 115200 8N1，发 `HELLO`，应回 `OK AIMIKA_BRIDGE fw=1.2.0 proto=1 ... mode=USB boot=DIRECT`（`boot=` 经引导块启动时为 `BOOTLOADER`；J6 模式下 `mode=J6`）。

日常使用请转到 SDK 仓库；本固件只负责执行底层命令。

## 启动模式

板上 **RB6/RB7 一对引脚被 USB 串口（MCP2221）和旋转编码器经 SW2 物理复用**，二者不能同时占用。v1.2.0 用一个固件支持两种场景：**上电按住 RA7 或 AN2 显式选择并记住，不按键沿用上次模式**。

| 模式 | 进入方式 | 串口通道 | 引脚 | SW2 | 编码器 |
| --- | --- | --- | --- | --- | --- |
| **USB**（默认） | **按住 AN2 开机**，或沿用记忆且无有效记录 | EUSART1 → MCP2221 → Type-C | RB7=TX / RB6=RX | 拨上位 UART | 不可用（引脚被串口占用） |
| **J6** | **按住 RA7 开机**，或沿用记忆 | EUSART2 → J6 外接 USB2TTL | RC6=TX / RC7=RX | 拨下位编码器 | 可用（RB7=A相 / RB6=B相） |

- RA7 是编码器按压键，与五向键"上"共用；AN2 是五向键"确认"（RB4）。上电按住 RA7 或 AN2 会把模式写入外部 24C128 EEPROM（`0x00F0`，带魔数与校验），不按键沿用记忆，中途复位或重新烧录都不会退回默认模式；两者同时按住时 AN2 优先。SW2 仍须手动拨到对应位置。
- 两种模式运行时只有一路 UART 工作，共用同一套收发缓冲与命令处理器，命令集完全一致。
- **当前模式怎么确认**：`HELLO` 应答带 `mode=USB` 或 `mode=J6`；也可用 `MODE` 命令单独查询。另带 `boot=BOOTLOADER`（经引导块启动）或 `boot=DIRECT`（直接启动），与主界面 `BL` 标记一致。

### 启动画面与主界面

上电后 OLED 先显示约 2 秒启动画面（官方威芯米 LOGO 图标 +「威芯米 / AI米卡」，中英文统一 16×16 点阵），随后自动进入卡片式主界面：顶栏为小图标、`AIMIKA_BRIDGE`、可选 `BL` 标记与 3×5 小号版本号，左卡片为反白 `USB` / `J6` 徽章，右卡片为连接方式（`TYPE-C` 或 `TX-C6 RX-C7`）与 `115200 BPS`，底栏为 SW2 拨位（`↑ UART` / `↓ ENC`）与电池状态区。

仅当本次是经 [bootloader](https://github.com/HonestQiao/aimika-bootloader) 引导启动（串口版应用）时，顶栏 `AIMIKA_BRIDGE` 右上角（版本号左侧）才显示 3×5 的 `BL` 标记；直接启动（SNAP 版应用，无引导块）时不显示任何标记。应用通过表读比对 `0x0008` 处的引导块向量签名得出该状态，无需引导块配合；`HELLO` 应答以 `boot=BOOTLOADER` / `boot=DIRECT` 返回同一结果（`aimika_bridge info` 的“启动模式”即来自该字段）。

**经 bootloader 启动的完整链路**（串口版 `aimika_bridge_v1.2.0_app.hex`）：

1. 复位进入引导块（`0x0000–0x07FF`），串口（115200 8N1）先输出一行启动横幅 `aimika_bootloader v1.0.0`；
2. 进入约 250 ms 同步窗口等待上位机握手：`flash_app.py` 默认先提示按一下 AN1 复位键，复位后引导块进入该窗口，脚本循环发送的同步序列在窗口内命中即停留烧录；普通启动（无握手）则超时；
3. 引导块跳转 `0x0800` 运行应用，应用照常播放约 2 秒启动画面，随后进入主界面并显示 `BL` 标记。

**经 bootloader 启动的主界面**（顶栏显示 `BL`，USB 模式）：

![经 bootloader 启动的 USB 模式主界面](docs/oled_main_usb_bl.png)

**直接启动（SNAP 版 `aimika_bridge_v1.2.0.hex`）**：应用从 `0x0000` 直接运行，不经引导块、串口无启动横幅，顶栏不显示任何标记。

**USB 模式主界面**（Type-C 供电，右下角 `USB PWR`）：

![USB 模式主界面](docs/oled_main_usb.png)

**J6 模式主界面**（按住 RA7 记住 ENC，电池供电，右下角 `BAT 82%`）：

![J6 模式主界面](docs/oled_main_j6.png)

无上位机 OLED 控制时，本地界面自行刷新：按键按下时左卡片切为 `KEY` 面板（`L U R / OK D AN3`），J6 模式下旋转编码器切为 `ENCODER` 界面（中间圆圈反映按压状态、括号底部箭头指示方向），松开后保持 5 秒恢复；连续 30 秒无串口通讯时右卡片切为板载 RTC 醒目时钟（大号 `HH:MM` + 日期 + 反白秒）。一旦上位机做过 OLED 屏幕操作，本地自动刷新与时钟即停止，屏幕完全交由上位机控制，直到复位或重新上电（低电保护仍保留）。

## 硬件连接

### SNAP 烧录接线

ICSP 接口 **J4↔J5 1–5 顺序直连**（一一对应，不交叉）。板子须先经 Type-C 上电——SNAP 不供电。

### Tyep-C 串口接线

板子 Tyep-C 口连接到电脑即可。

### J6 模式接线（USB2TTL）

J6 是 mikroBus 插座，供电为 **3.3V**（MCU VDD），**不要用 5V TTL 电平**。按下表连接 USB2TTL：

![J6 与 USB2TTL 接线示意](docs/j6_wiring.png)

| USB2TTL | J6 引脚 | 网络 | 说明 |
| --- | --- | --- | --- |
| TXD | pin 3 | RC7_RX1 | 电脑发 → 板子 RX |
| RXD | pin 4 | RC6_TX1 | 板子 TX → 电脑收 |
| GND | pin 8 | GND | 必须共地 |
| — | pin 5/6 | I²C SCL/SDA | 不接 |
| — | pin 1/2 | 音频 / 红外 | 不接 |

接线步骤：SW2 拨下位（编码器）→ 按住 RA7 复位并记住 ENC → 松开 RA7 → USB2TTL 接入电脑，打开串口工具（115200 8N1）→ 发 `HELLO` 应看到 `mode=J6`。要切回 USB 模式，按住 AN2 复位并把 SW2 拨上位。

## 烧录

两种方式按板子是否已烧入引导块选择，互不相混：

### 方式 A：MPLAB SNAP

接线：ICSP 接口 J4↔J5 1–5 顺序直连；板子先经 Type-C 上电，SNAP 不供电。LVP 编程，器件 18F27Q10，读器件 ID 应为 `0x7100`。

标准流程是**读 ID → 烧录 → 再烧一次（作为 SNAP 二次复位）→ 读回校验**。两次烧录是硬性要求，不可省略——SNAP 经 ICSP 的 MCLR 接管复位，烧录结束释放后芯片可能仍钳在复位态，须再次烧录才能从复位向量执行。

```bash
./flash.sh firmware/aimika_bridge_v1.2.0.hex   # 用仓库内默认固件
./flash.sh /路径/to/其它.hex                    # 指定 hex
```

脚本默认调用本机 MPLAB IPE 的 `ipecmd.sh`；若安装路径不同，用环境变量 `IPE` 覆盖。若未检测到 MPLAB SNAP 编程器，脚本会在第 1 步（读 ID）提示 `Programmer not found.` 并立即中止，退出码为 9——请检查 SNAP 的 USB 连接/驱动（拔插一次试试）后重试。Windows 用户用 MPLAB X IPE 图形界面导入 hex，Program 两次再 Verify。

> SNAP 烧录会整片批量擦除。若板上此前已烧入引导块，此操作会一并抹掉引导块并回到「仅 SNAP 更新」布局；需要恢复 Type-C 更新时，重新烧入引导块即可。

### 方式 B：Type-C 串口

前提：已按 [aimika-bootloader](https://github.com/HonestQiao/aimika-bootloader) 说明用 SNAP 烧入引导块一次（`WRTB=ON` 写保护）；SW2 拨上位 UART，Type-C 供电。此后日常更新只需一条 Type-C 线，在本仓库根目录执行 `flash_app.py`（与 bootloader 仓库同一份脚本，默认烧录串口版主固件）：

```bash
python3 flash_app.py --hex firmware/aimika_bridge_v1.2.0_app.hex             # 烧录串口版主固件（按提示按 AN1）
python3 flash_app.py --port COM3 --hex firmware/aimika_bridge_v1.2.0_app.hex  # Windows 指定串口
python3 flash_app.py --hex /路径/to/custom_app.hex                           # 指定其它应用 hex
python3 flash_app.py --reset --hex firmware/aimika_bridge_v1.2.0_app.hex     # 应用已实现 RESET 命令时
```

`flash.sh` 与 `flash_app.py` 不带参数运行会显示帮助。`flash_app.py` 默认等待用户按 AN1 复位键进入烧录模式：启动后循环发送同步序列并提示「请按一下板子上的 AN1 复位键」，按一下 AN1 即命中 250 ms 同步窗口完成握手（不依赖应用实现 `RESET` 命令；若应用已明确实现，可加 `--reset` 改为发送 ASCII `RESET`）；握手前会清空接收缓冲，引导块启动横幅不影响结果。随后逐扇区写入 `0x0800` 起的应用区并回读校验，完成后跳转应用。全程约 18 秒，不接触引导块与配置字。

> 串口版 hex 不能单独用 SNAP 烧录启动：SNAP 的批量擦除会抹掉 `0x0000` 处的引导块，而串口版不含引导块代码。SNAP 请始终使用 `aimika_bridge_v1.2.0.hex`。

## 固件能力

固件提供 **40+ 条串口命令**，由 SDK 封装成 Python API，普通用户无需直接发命令。按功能分组：

| 类别 | 命令（示例） | 能力 |
| --- | --- | --- |
| 握手与状态 | `HELLO` `MODE` `PING` `RSTINFO` `RXCOUNT` `PWR` | 版本/串口模式/启动模式/复位原因/往返延迟/错误计数、供电状态与电池电压/电量快照 |
| 显示 | `OLEDPAGE` `OLEDFRAME` `OLEDCLR` `OLEDON` `OLEDOFF` `OLEDCON` `OLEDINV` | 128×64 OLED 页刷屏、亮度、反显、开关 |
| 按键 | `KEYS` `PINS` | 按键边沿锁存、引脚电平 |
| 声音 | `TONE` `TONEM` `MELODY` | 蜂鸣器 SP1 / 扬声器 SP2 单音与旋律 |
| 马达与 LED | `MOTOR` `LED` `BLINK` `HB` | 震动马达、PWM LED |
| 传感器 | `I2CSCAN` `I2CTR` `ADC` | I²C 器件扫描/读写、ADC 采样 |
| 存储 | `SRAMW` `SRAMR` `SRAMTEST` | 板载 SRAM 23LC1024 读写 |
| 红外 | `IRSTART` `IRREAD` | 红外边沿捕获 |
| 编码器 | `ENC` | 正交解码计数（J6 模式） |
| 串口配置 | `BAUD` `ECHO` | 波特率切换、回显 |

命令的完整参数与返回值见 SDK 源码与 `aimika_bridge raw <命令>`；`PWR` 输出 `src=USB|BAT`、`bat`、`pct`、`low`、`lowcnt`，`PWR RAW` 附带 PAC1954 寄存器读数。外部供电时 `bat=0 pct=0` 表示电池电压不可测，充电中/充满由 LED2 指示；诊断类命令（`RD` `WR` `WDTTEST` `OLEDSTAT` 等）在发布版下返回 `ERR 1`。

### 编码器命令

仅 J6 模式有效（USB 模式下 RB6/RB7 是串口，计数恒为 0）：

| 命令 | 返回 | 说明 |
| --- | --- | --- |
| `ENC` | `OK ENC <n>` | 读累计步数，正/负对应两个旋转方向 |
| `ENC R` | `OK ENC <n>` | 读并清零。`n` 是清零前的值 |

方向的正负取决于实际接线，可先执行 `ENC R` 清零，再手动转一格观察符号。SDK 用户可用 `aimika_bridge raw ENC` 直接调用。

## 开发固件

### 编译

同一份源码加不加 `-mcodeoffset=0x800` 即可分别产出两份固件；仓库脚本已封装好，无需关心本机路径：

```bash
./build.sh                    # 无参数编译当前项目：SNAP 版 → firmware/aimika_bridge_v1.2.0.hex（0x0000 起）
./build_app.sh                # 无参数编译当前项目：串口版 → firmware/aimika_bridge_v1.2.0_app.hex（0x0800 起）
./build.sh /路径/out.hex      # 可指定输出 hex 路径；-h 查看帮助
./build_app.sh src /路径/out.hex  # build_app.sh 也可指定源码目录/输出，与 bootloader 的同名脚本同一套参数
```

> `build_app.sh` 与 bootloader 的同名脚本参数完全一致，仅无参数行为不同：本仓库无参数时编译当前项目（`src/`）；bootloader 仓库无参数时显示帮助（需传入应用源码路径）。

默认输出文件名里的版本号自动取自 `src/board.h` 的 `FW_VERSION`（升级版本只改这一处，脚本无需改动）；`flash.sh` 帮助中的示例、`flash_app.py` 的默认 hex 也会自动选取 `firmware/` 下最新的对应 hex，不写死版本号。

在装有 XC8 v4.00 与上述 DFP 的环境里，对应命令为：

```bash
xc8-cc -mcpu=18F27Q10 -mdfp="$DFP" -O0 -I src src/main.c -o firmware/aimika_bridge_v1.2.0.hex
xc8-cc -mcpu=18F27Q10 -mdfp="$DFP" -O0 -mcodeoffset=0x800 "-mrom=0x0800-0x0FFF,0x1600-0x1FFFF" -I src src/main.c -o firmware/aimika_bridge_v1.2.0_app.hex
```

串口版应用区中的 `0x1000–0x15FF` 为保留扇区（预留给后续扩展；实测该区不稳定，引导块与烧录工具统一跳过），编译时须用 `-mrom=0x0800-0x0FFF,0x1600-0x1FFFF` 排除（`build_app.sh` 已内置）。

若 `xc8-cc` 不在 PATH，用环境变量指定，例如 `XC8=/path/to/xc8-cc ./build.sh`。脚本会自动在 `~/.mchp_packs/Microchip/PIC18F-Q_DFP`、MPLAB X `packs` 目录中查找最新的 `PIC18F-Q_DFP` 并传给 `-mdfp`；如需指定特定版本，设置 `DFP=/path/to/PIC18F-Q_DFP/1.31.492/xc8`。

Windows 用户：在 MPLAB X IDE 中建项目，Device 选 `PIC18F27Q10`，Compiler 选 `XC8`，把 `src/main.c` 加入 Source Files，并在 Project Properties → XC8 Compiler → Include Directories 加入 `src`；编译串口版时，再在 Additional options 中加入 `-mcodeoffset=0x800` 与 `-mrom=0x0800-0x0FFF,0x1600-0x1FFFF`。也可用「MPLAB XC8 Command Prompt」执行上述两条命令（把 `-mdfp` 路径指向本机安装的 `PIC18F-Q_DFP/1.31.492/xc8`）。

`src/board.h` 中的 `AIMIKA_BRIDGE_DIAG` 必须为 `0` 才是发布版；诊断命令在发布版下返回 `ERR 1`。

### 源码结构

源码按功能切分为多个 `.inc`，`main.c` 只按依赖顺序 include——单编译单元、XC8 `-O0`，切分前后生成的 hex 字节级一致。旋转编码器也统一为 `encoder.inc`。

| 文件 | 职责 |
| --- | --- |
| `src/main.c` | 编译入口：仅按序 include 各功能块（28 行） |
| `src/board.h` | 配置位、全局状态、波特率表、版本宏 |
| `src/isr.inc` | 中断：TMR6 节拍 / IOC 红外与编码器 / UART 收发 |
| `src/uart.inc` | EUSART1/2 双模式、环形缓冲、发送与格式化输出 |
| `src/clock.inc` `util.inc` `keys.inc` | 时钟、解析工具、按键 |
| `src/i2c.inc` `oled.inc` `boot_display.inc` | I²C、OLED 刷屏、启动画面、主界面与点阵字库 |
| `src/sram.inc` `adc.inc` `sound.inc` `ir.inc` | 存储、ADC、声音/马达/LED、红外 |
| `src/payload.inc` `command.inc` `rx.inc` `app.inc` | 载荷、命令处理、接收、主循环 |
| `src/power.inc` `mode.inc` `ui.inc` | 电源监测与欠压保护、串口模式记忆、本地状态界面 |
| `src/encoder.inc` | 旋转编码器正交解码（J6 模式用） |

### 测试脚本

实测与回归脚本在 **SDK 仓库的 `tests/hardware/`**（`v3_regress.py`、`v2_basic.py`、`rx_resync.py` 等）。

## 相关链接

### aimika-bootloader 仓库

- GitHub：<https://github.com/HonestQiao/aimika-bootloader>
- Gitee：<https://gitee.com/honestqiao/aimika-bootloader>
- 说明：通用引导块 v1.0.0（`aimika_bootloader_v1.0.0.hex`，SNAP 首次烧录，之后可经 Type-C 串口更新应用）

### aimika_bridge-firmware 仓库（本仓库）

- GitHub：<https://github.com/HonestQiao/aimika_bridge-firmware>
- Gitee：<https://gitee.com/honestqiao/aimika_bridge-firmware>
- 说明：固件 v1.2.0，协议 1；含 SNAP 版 `aimika_bridge_v1.2.0.hex` 与串口版 `aimika_bridge_v1.2.0_app.hex`

### aimika_bridge-sdk 仓库

- GitHub：<https://github.com/HonestQiao/aimika_bridge-sdk>
- Gitee：<https://gitee.com/honestqiao/aimika_bridge-sdk>
- 说明：Python SDK 与命令行工具，当前版本 1.2.0（含 MCP 服务器与 Skill）

### aimika_bridge-docs 仓库

- GitHub：<https://github.com/HonestQiao/aimika_bridge-docs>
- Gitee：<https://gitee.com/honestqiao/aimika_bridge-docs>
- 说明：19 篇使用文档与配套示例代码，入口 `README.md`，重点看 `02-flashing.md`、`03-cli.md`、`04-sdk-quickstart.md`

### aimika-flasher 仓库

- GitHub：<https://github.com/HonestQiao/aimika-flasher>
- Gitee：<https://gitee.com/honestqiao/aimika-flasher>
- 说明：Electron 图形化烧录工具 v1.0.0，支持 Windows / macOS / Linux，兼容 MPLAB SNAP 与 Type-C 串口烧录

### 其他资料

- 实践分享帖：<https://forum.eepw.com.cn/thread/402951/1>
