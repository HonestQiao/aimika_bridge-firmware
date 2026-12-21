/* ============================================================================
 * encoder.c — 旋转编码器 A/B 相正交解码（J6 模式专用）
 * 详见 encoder.h。状态全部 file-static，编译进同一个 main.c 编译单元链接。
 * ==========================================================================*/
#include <xc.h>
#include <stdint.h>
#include "encoder.h"

static volatile int32_t enc_count_v;            /* 中断写、主循环读 */
static uint8_t enc_prev;                        /* 上次 (A<<1)|B 状态 */

/* 正交解码：index=(prev<<2)|cur，状态编码 (RB7=A<<1)|(RB6=B)。
 * 正相序 00→10→11→01→00 记 +1，反向记 -1，跳变/静止记 0（抗抖动误码）。 */
static const int8_t enc_tab[16] = {
     0, -1, +1,  0,                             /* prev=00 */
    +1,  0,  0, -1,                             /* prev=01 */
    -1,  0,  0, +1,                             /* prev=10 */
     0, +1, -1,  0                              /* prev=11 */
};

void encoder_init(void)
{
    /* RB7 = ENCA(A相)，RB6 = ENCB(B相)：数字输入、弱上拉（与板上 4.7k 并联无碍） */
    ANSELBbits.ANSELB7 = 0;
    TRISBbits.TRISB7   = 1;
    WPUBbits.WPUB7     = 1;
    ANSELBbits.ANSELB6 = 0;
    TRISBbits.TRISB6   = 1;
    WPUBbits.WPUB6     = 1;

    enc_prev    = (uint8_t)(((uint8_t)PORTBbits.RB7 << 1) | (uint8_t)PORTBbits.RB6);
    enc_count_v = 0;

    IOCBFbits.IOCBF7 = 0;                       /* 先清标志再使能，避免上电沿误触发 */
    IOCBFbits.IOCBF6 = 0;
    IOCBPbits.IOCBP7 = 1;                       /* 双边沿 */
    IOCBNbits.IOCBN7 = 1;
    IOCBPbits.IOCBP6 = 1;
    IOCBNbits.IOCBN6 = 1;
}

void encoder_isr_tick(void)
{
    uint8_t cur = (uint8_t)(((uint8_t)PORTBbits.RB7 << 1) | (uint8_t)PORTBbits.RB6);
    uint8_t idx = (uint8_t)((uint8_t)(enc_prev << 2) | cur);
    int8_t  d   = enc_tab[idx];

    IOCBFbits.IOCBF7 = 0;                       /* 读电平后清标志 */
    IOCBFbits.IOCBF6 = 0;

    if (d > 0) {
        enc_count_v++;
    } else if (d < 0) {
        enc_count_v--;
    }
    enc_prev = cur;
}

int32_t encoder_count(void)
{
    int32_t v;
    uint8_t g = INTCONbits.GIE;                 /* 32 位读要关中断，防读到半字 */
    INTCONbits.GIE = 0;
    v = enc_count_v;
    INTCONbits.GIE = g;
    return v;
}

int32_t encoder_take(void)
{
    int32_t v;
    uint8_t g = INTCONbits.GIE;
    INTCONbits.GIE = 0;
    v = enc_count_v;
    enc_count_v = 0;
    INTCONbits.GIE = g;
    return v;
}
