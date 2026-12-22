# aimika_bridge 固件

> 让AI米卡成为AI时代第一快全功能的小小开发板

威芯米 AI 米卡（PIC18F27Q10 / CN2710）上的**串口桥接固件**：电脑上位机通过串口发命令，固件执行 OLED、按键、蜂鸣器、扬声器、LED、马达、I²C 传感器、红外与 SRAM 等操作。画面和音乐都在电脑端生成，不占单片机字库与存储。

**这份文档给谁看**：普通使用者直接用 [SDK](https://github.com/HonestQiao/aimika_bridge-sdk) 即可，不必烧录固件（SDK 已随包附带同一份 hex）。本 README 面向需要**自行烧录、了解双模式硬件、或改动固件**的人。

- 固件版本：**v1.0.0**，协议版本 **1**
- 发布版 hex：`firmware/aimika_bridge_v1.0.0.hex`（67,046 字节，md5 `e3db4f759c0938f7428cbba2e7fe0879`）
- 编译配置：XC8 v4.00，`-O0`，DFP `PIC18F-Q_DFP/1.31.492`，发布版 `AIMIKA_BRIDGE_DIAG=0`
- 配套 SDK：<https://github.com/HonestQiao/aimika_bridge-sdk>（本 hex 与 SDK 随包固件是同一份）

![AI 米卡开发板全貌（J6 模式，OLED 显示开机状态屏）](docs/board_overview.jpg)

## 快速上手

1. **烧录**：按 [烧录](#烧录) 一节接线，用 MPLAB SNAP 把 `firmware/aimika_bridge_v1.0.0.hex` 烧进板子（脚本 `./flash.sh`）。
2. **开机看屏**：OLED 立即显示当前配置——名称、固件版本、串口模式、SW2 位置、编码器状态，见 [开机状态屏](#开机状态屏)。
3. **验证**：电脑串口 115200 8N1，发 `HELLO`，应回 `OK AIMIKA_BRIDGE fw=1.0.0 proto=1 ... mode=USB`（或 `mode=J6`）。

日常使用请转到 SDK 仓库；本固件只负责执行底层命令。

## 串口与旋转编码器

板上 **RB6/RB7 一对引脚被 USB 串口（MCP2221）和旋转编码器经 SW2 物理复用**，二者不能同时占用。v1.0.0 用一个固件支持两种场景：**上电时按住/不按住 RA7 选择一次，运行中不切换**。

| 模式 | 进入方式 | 串口通道 | 引脚 | SW2 | 编码器 |
| --- | --- | --- | --- | --- | --- |
| **USB**（默认） | 开机不按任何键 | EUSART1 → MCP2221 → Type-C | RB7=TX / RB6=RX | 拨上位 UART | 不可用（引脚被串口占用） |
| **J6** | **按住 RA7 开机** | EUSART2 → J6 外接 USB2TTL | RC6=TX / RC7=RX | 拨下位编码器 | 可用（RB7=A相 / RB6=B相） |

- RA7 是编码器按压键，与五向键"上"共用。按住它开机即声明"已把 SW2 拨到编码器、J6 已接好 USB2TTL"——这是显式的配置约定，不需要额外开关或存储。
- 两种模式运行时只有一路 UART 工作，共用同一套收发缓冲与命令处理器，命令集完全一致。
- **当前模式怎么确认**：`HELLO` 应答带 `mode=USB` 或 `mode=J6`；也可用 `MODE` 命令单独查询。

### 开机状态屏

上电 OLED 立即显示当前配置（全英文，5 行）：

```
AIMIKA_BRIDGE        AIMIKA_BRIDGE
FW 1.0.0  P1         FW 1.0.0  P1
UART USB 115200      UART J6 115200
SW2 ↑ UART           SW2 ↓ ENCODER
ENC  OFF             ENC  READY
   （USB 模式）           （J6 模式）
```

`P1` = 协议版本 1；`↑`/`↓` 指示 SW2 拨位（上=UART / 下=ENCODER）。字库为固件内置 5×7 点阵，不依赖电脑端渲染。

**USB 模式实拍**（默认，SW2 拨上位）：

![USB 模式开机状态屏](docs/oled_status_usb.png)

**J6 模式实拍**（按住 RA7 开机，SW2 拨下位）：

![J6 模式开机状态屏](docs/oled_status_j6.png)

## 硬件连接

### SNAP 烧录接线

ICSP 接口 **J4↔J5 1–5 顺序直连**（一一对应，不交叉）。板子须先经 Type-C 上电——SNAP 不供电。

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

接线步骤：SW2 拨下位（编码器）→ 按住 RA7 → 上电开机 → 松开 RA7 → USB2TTL 接入电脑，打开串口工具（115200 8N1）→ 发 `HELLO` 应看到 `mode=J6`。

## 烧录

硬件：MPLAB SNAP，LVP 编程，器件 18F27Q10，读器件 ID 应为 `0x7100`。

标准流程是**读 ID → 烧录 → 再烧一次（作为 SNAP 二次复位）→ 读回校验**。两次烧录是硬性要求，不可省略——SNAP 经 ICSP 的 MCLR 接管复位，烧录结束释放后芯片可能仍钳在复位态，须再次烧录才能从复位向量执行。

```bash
./flash.sh                          # 用仓库内 firmware/aimika_bridge_v1.0.0.hex
./flash.sh /路径/to/其它.hex         # 指定 hex
```

脚本默认调用本机 MPLAB IPE 的 `ipecmd.sh`；若安装路径不同，用环境变量 `IPE` 覆盖。

## 固件能力

固件提供 **40+ 条串口命令**，由 SDK 封装成 Python API，普通用户无需直接发命令。按功能分组：

| 类别 | 命令（示例） | 能力 |
| --- | --- | --- |
| 握手与状态 | `HELLO` `MODE` `PING` `RSTINFO` `RXCOUNT` | 版本/模式/复位原因/往返延迟/错误计数 |
| 显示 | `OLEDPAGE` `OLEDFRAME` `OLEDCLR` `OLEDON` `OLEDOFF` `OLEDCON` `OLEDINV` | 128×64 OLED 页刷屏、亮度、反显、开关 |
| 按键 | `KEYS` `PINS` | 按键边沿锁存、引脚电平 |
| 声音 | `TONE` `TONEM` `MELODY` | 蜂鸣器 SP1 / 扬声器 SP2 单音与旋律 |
| 马达与 LED | `MOTOR` `LED` `BLINK` `HB` | 震动马达、PWM LED |
| 传感器 | `I2CSCAN` `I2CTR` `ADC` | I²C 器件扫描/读写、ADC 采样 |
| 存储 | `SRAMW` `SRAMR` `SRAMTEST` | 板载 SRAM 23LC1024 读写 |
| 红外 | `IRSTART` `IRREAD` | 红外边沿捕获 |
| 编码器 | `ENC` | 正交解码计数（J6 模式） |
| 串口配置 | `BAUD` `ECHO` | 波特率切换、回显 |

命令的完整参数与返回值见 SDK 源码与 `aimika_bridge raw <命令>`；诊断类命令（`RD` `WR` `WDTTEST` `OLEDSTAT` 等）在发布版下返回 `ERR 1`。

### 编码器命令

仅 J6 模式有效（USB 模式下 RB6/RB7 是串口，计数恒为 0）：

| 命令 | 返回 | 说明 |
| --- | --- | --- |
| `ENC` | `OK ENC <n>` | 读累计步数，正/负对应两个旋转方向 |
| `ENC R` | `OK ENC <n>` | 读并清零。`n` 是清零前的值 |

方向的正负取决于实际接线，可先执行 `ENC R` 清零，再手动转一格观察符号。SDK 用户可用 `aimika_bridge raw ENC` 直接调用。

## 开发固件

### 编译

在装有 XC8 v4.00 与上述 DFP 的环境里执行（两个源文件都参与编译）：

```bash
xc8-cc -mcpu=18F27Q10 -mdfp="$DFP" -O0 -I src src/main.c src/encoder.c -o firmware/aimika_bridge_v1.0.0.hex
```

`src/board.h` 中的 `AIMIKA_BRIDGE_DIAG` 必须为 `0` 才是发布版；诊断命令在发布版下返回 `ERR 1`。

### 源码结构

源码按功能切分为多个 `.inc`，`main.c` 只按依赖顺序 include——单编译单元、XC8 `-O0`，切分前后生成的 hex 字节级一致。`encoder.c/.h` 是独立的自包含模块。

| 文件 | 职责 |
| --- | --- |
| `src/main.c` | 编译入口：仅按序 include 各功能块（24 行） |
| `src/board.h` | 配置位、全局状态、波特率表、版本宏 |
| `src/isr.inc` | 中断：TMR6 节拍 / IOC 红外与编码器 / UART 收发 |
| `src/uart.inc` | EUSART1/2 双模式、环形缓冲、发送与格式化输出 |
| `src/clock.inc` `util.inc` `keys.inc` | 时钟、解析工具、按键 |
| `src/i2c.inc` `oled.inc` `boot_display.inc` | I²C、OLED 刷屏、开机状态屏与 5×7 字库 |
| `src/sram.inc` `adc.inc` `sound.inc` `ir.inc` | 存储、ADC、声音/马达/LED、红外 |
| `src/payload.inc` `command.inc` `rx.inc` `app.inc` | 载荷、命令处理、接收、主循环 |
| `src/encoder.c` `src/encoder.h` | 旋转编码器正交解码（J6 模式用） |

### 测试脚本

实测与回归脚本在 **SDK 仓库的 `tests/hardware/`**（`v3_regress.py`、`v2_basic.py`、`rx_resync.py` 等）。

## 相关链接

- 固件仓库（本仓库）：
  - GitHub：<https://github.com/HonestQiao/aimika_bridge-firmware>
  - Gitee：<https://gitee.com/honestqiao/aimika_bridge-firmware>
- SDK 仓库：
  - GitHub：<https://github.com/HonestQiao/aimika_bridge-sdk>
  - Gitee：<https://gitee.com/honestqiao/aimika_bridge-sdk>
- 文档仓库：
  - GitHub：<https://github.com/HonestQiao/aimika_bridge-docs>
  - Gitee：<https://gitee.com/honestqiao/aimika_bridge-docs>
- 实践分享帖：<https://forum.eepw.com.cn/thread/402951/1>
