/* ============================================================================
 * encoder.h — 旋转编码器 A/B 相正交解码（J6 模式专用）
 *
 * 前提：按住 RA7 开机 → 固件走 EUSART2(RC6/RC7)，RB6/RB7 让给编码器。
 * 引脚：RB7 = ENCA(A 相)，RB6 = ENCB(B 相)，各带 4.7k 上拉。
 * 实现：端口 B 电平变化中断(IOC)双边沿触发，读两相电平查格雷码表判方向。
 *
 * 本模块自包含：状态全部 file-static，只暴露接口给 main.c。
 * ==========================================================================*/
#ifndef ENCODER_H
#define ENCODER_H

#include <stdint.h>

/* 上电只调用一次：把 RB6/RB7 配成编码器输入 + IOC 双边沿。
 * 调用前 main.c 必须已确认走 J6 模式（EUSART1 的 PPS 已让出 RB6/RB7）。 */
void encoder_init(void);

/* IOC 中断里调用：读当前 A/B 相电平，更新计数。必须极短、无阻塞。 */
void encoder_isr_tick(void);

/* 主循环读：累计步数（正=顺时针，负=逆时针，掉电归零）。 */
int32_t encoder_count(void);

/* 主循环读并清零，返回清零前的计数值。 */
int32_t encoder_take(void);

#endif
