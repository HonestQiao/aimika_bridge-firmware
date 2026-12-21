/* ============================================================================
 * ir.inc — 红外边沿捕获初始化
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 红外捕获 ======================= */
static void ir_init(void)
{
    ANSELBbits.ANSELB0 = 0;
    TRISBbits.TRISB0   = 1;
    WPUBbits.WPUB0     = 1;
    /* TMR1 自由计数，给红外边沿和音频自测提供 0.5µs 时间戳：
     * 时钟由 TMR1CLK 选 FOSC/4=16MHz（规格书表 22-4：00001），预分频 1:8 → 2MHz，RD16，常开 */
    TMR1H = 0; TMR1L = 0;
    TMR1CLK = 0x01;
    TMR1CON = 0x33;
    IOCBFbits.IOCBF0 = 0;
    IOCBPbits.IOCBP0 = 1;
    IOCBNbits.IOCBN0 = 1;
    PIR0bits.IOCIF = 0;
    PIE0bits.IOCIE = 1;
}

