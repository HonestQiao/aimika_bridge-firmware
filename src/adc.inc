/* ============================================================================
 * adc.inc — ADC 采样
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= ADC（按规格书示例：ADCRC 时钟，右对齐，VDD/VSS 参考） ======================= */
static void adc_init(void)
{
    ADCON1 = 0x00;
    ADCON2 = 0x00;                              /* 传统模式，无滤波 */
    ADCON3 = 0x00;
    ADREF  = 0x00;                              /* VDD / VSS */
    ADPCH  = 0x00;                              /* RA0/AN0 */
    ADACQ  = 32u;                               /* 采集时间 */
    ADCAP  = 0x00;
    ADRPT  = 0x00;
    ADACT  = 0x00;
    ADCON0 = 0x94;                              /* ON=1，CS=1（ADCRC），FM=1（右对齐） */
    ANSELA0 = 1;                                /* 位名沿用官方 adc_self.c */
    TRISA0  = 1;
    ANSELAbits.ANSELA2 = 1;                     /* RA2/AN2：mikroBus 上的空闲模拟脚 */
    TRISAbits.TRISA2  = 1;
}

/* ch：0/2 = 外部 RA0/RA2；60 = VSS（应读 0）；61 = 片内温度指示器；
 *     62/63 = 内部固定参考 2.048V / 1.024V（读数 = 1024×Vref/VDD，可反推 VDD） */
static uint16_t adc_read(uint8_t ch)
{
    uint16_t guard = 20000u;

    if (ch == 62u || ch == 63u) {
        FVRCON = (ch == 63u) ? 0x81u : 0x82u;    /* FVREN=1，ADFVR=01(1.024V)/10(2.048V) */
        __delay_us(50);
        ADPCH = 0x3Fu;
    } else if (ch == 61u) {
        FVRCON = 0xA0;                           /* FVREN=1，TSEN=1，TSRNG=0 低范围 */
        __delay_us(250);                         /* 规格书：接入后至少等 200µs */
        ADPCH = 0x3Du;
    } else if (ch == 60u) {
        ADPCH = 0x3Cu;
    } else {
        ADPCH = ch;
    }
    ADCON0bits.GO = 1;
    while (ADCON0bits.GO) {
        if (--guard == 0u) return 0xFFFFu;
    }
    if (ch >= 60u) FVRCON = 0x00;                /* 用完关掉 */
    return (uint16_t)((ADRESH << 8) | ADRESL);
}

