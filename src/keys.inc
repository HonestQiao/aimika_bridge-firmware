/* ============================================================================
 * keys.inc — 按键消抖与边沿锁存
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 按键 ======================= */
/* 位图：bit0 上RA7  bit1 下RA6  bit2 左RC1  bit3 右RC0  bit4 确认RB4(AN2)  bit5 AN3(RA1) */
static void keys_init(void)
{
    ANSELAbits.ANSELA1 = 0; TRISAbits.TRISA1 = 1; WPUAbits.WPUA1 = 1;
    ANSELBbits.ANSELB4 = 0; TRISBbits.TRISB4 = 1; WPUBbits.WPUB4 = 1;
    ANSELAbits.ANSELA7 = 0; TRISAbits.TRISA7 = 1; WPUAbits.WPUA7 = 1;
    ANSELAbits.ANSELA6 = 0; TRISAbits.TRISA6 = 1; WPUAbits.WPUA6 = 1;
    ANSELCbits.ANSELC1 = 0; TRISCbits.TRISC1 = 1; WPUCbits.WPUC1 = 1;
    ANSELCbits.ANSELC0 = 0; TRISCbits.TRISC0 = 1; WPUCbits.WPUC0 = 1;
}

static uint8_t keys_read(void)
{
    uint8_t m = 0;

    if (!PORTAbits.RA7) m |= 0x01;
    if (!PORTAbits.RA6) m |= 0x02;
    if (!PORTCbits.RC1) m |= 0x04;
    if (!PORTCbits.RC0) m |= 0x08;
    if (!PORTBbits.RB4) m |= 0x10;
    if (!PORTAbits.RA1) m |= 0x20;
    return m;
}

/* 1ms 一次的按键消抖 + 边沿锁存。六个键放在一个字节里按位并行处理，整个函数几十条指令。
 * 连续三个采样都按下才算按下，连续三个都松开才算松开；状态一变就锁存进 key_press / key_rel，
 * KEYS 命令读走。这样很快的一下也不会漏，电脑端不必高频轮询 */
static void keys_tick(void)
{
    uint8_t raw = keys_read();
    uint8_t all1 = (uint8_t)(raw & key_s1 & key_s2);          /* 连续三次按下 */
    uint8_t all0 = (uint8_t)(~(raw | key_s1 | key_s2) & 0x3Fu); /* 连续三次松开 */
    uint8_t next = (uint8_t)((key_cur | all1) & (uint8_t)~all0);

    key_s2 = key_s1;
    key_s1 = raw;
    if (next != key_cur) {
        key_press |= (uint8_t)(next & (uint8_t)~key_cur);
        key_rel   |= (uint8_t)(key_cur & (uint8_t)~next);
        key_cur = next;
    }
}

