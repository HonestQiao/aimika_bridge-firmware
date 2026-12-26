/* ============================================================================
 * aimika_bridge — AI 米卡（CN2710 / PIC18F27Q10）PC 桥接固件
 *   v0.4.0  协议 3
 *
 * 本文件是编译入口。实现按功能切分为同目录下的 .inc / .h，按依赖顺序 include：
 *   单编译单元（XC8 -O0），与原 2198 行单文件语义完全一致。
 *   encoder.c/.h 是独立的自包含模块（编码器正交解码）。
 * ==========================================================================*/
#include "board.h"
#include "isr.inc"
#include "clock.inc"
#include "uart.inc"
#include "util.inc"
#include "keys.inc"
#include "i2c.inc"
#include "mode.inc"
#include "oled.inc"
#include "boot_display.inc"
#include "sram.inc"
#include "adc.inc"
#include "sound.inc"
#include "power.inc"
#include "ui.inc"
#include "ir.inc"
#include "payload.inc"
#include "command.inc"
#include "rx.inc"
#include "app.inc"
