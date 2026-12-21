/* ============================================================================
 * clock.inc — 毫秒时钟与节拍初始化
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 时间 ======================= */
static uint32_t now_ms(void)
{
    uint32_t t;
    INTCONbits.GIE = 0;
    t = ms_ticks;
    INTCONbits.GIE = 1;
    return t;
}

static uint32_t rx_last_ms(void)
{
    uint32_t t;
    INTCONbits.GIE = 0;
    t = rx_ms;
    INTCONbits.GIE = 1;
    return t;
}

static void tick_init(void)
{
    /* 与本项目播放器的 LED 配置相同：TMR6 = 16MHz/16/(255+1) ≈ 3906Hz */
    T6CLKCON = 0x01;
    T6HLT    = 0x00;
    T6RST    = 0x00;
    T6PR     = 255u;
    T6CON    = 0x40;                            /* 预分频 1:16，先不启动 */
    PIR4bits.TMR6IF = 0;
    PIE4bits.TMR6IE = 1;
    T6CONbits.TMR6ON = 1;
}

