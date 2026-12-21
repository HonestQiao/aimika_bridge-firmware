/* ============================================================================
 * uart.inc — EUSART1/2 双模式、环形缓冲、发送与格式化输出
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 串口 ======================= */
static void uart_set_baud(uint8_t idx)
{
    uint16_t sp = spbrg_tab[idx];
    if (uart_mode == UART_MODE_J6) {
        SP2BRGH = (uint8_t)(sp >> 8);
        SP2BRGL = (uint8_t)(sp & 0xFFu);
    } else {
        SP1BRGH = (uint8_t)(sp >> 8);
        SP1BRGL = (uint8_t)(sp & 0xFFu);
    }
    baud_idx = idx;
}

static void uart_init(uint8_t idx)
{
    if (uart_mode == UART_MODE_J6) {
        /* J6：RC6 → EUSART2 TX2（PPS 码 0x0B）；RC7 → EUSART2 RX2（PPS 码 0x17）。
         * RB6/RB7 不写 PPS（保持 LAT/GPIO），交给 encoder_init() 做编码器输入。 */
        ANSELCbits.ANSELC6 = 0;
        TRISCbits.TRISC6   = 0;
        RC6PPS = 0x0B;
        ANSELCbits.ANSELC7 = 0;
        TRISCbits.TRISC7   = 1;
        RX2PPS = 0x17;

        uart_set_baud(idx);
        BAUD2CON = 0x08;                        /* BRG16=1 */
        TX2STA   = 0x24;                        /* TXEN=1, BRGH=1 */
        RC2STA   = 0x90;                        /* SPEN=1, CREN=1 */

        PIR3bits.RC2IF = 0;
        PIE3bits.RC2IE = 1;
        encoder_init();                         /* RB6/RB7 = 编码器 A/B 相 + IOC */
    } else {
        /* USB：RB7 → EUSART1 TX1；RB6 → EUSART1 RX1（与官方 uart_self.c 一致） */
        ANSELBbits.ANSELB7 = 0;
        TRISBbits.TRISB7   = 0;
        RB7PPS = 0x09;
        ANSELBbits.ANSELB6 = 0;
        TRISBbits.TRISB6   = 1;
        RX1PPS = 0x0E;

        uart_set_baud(idx);
        BAUD1CON = 0x08;                        /* BRG16=1 */
        TX1STA   = 0x24;                        /* TXEN=1, BRGH=1 */
        RC1STA   = 0x90;                        /* SPEN=1, CREN=1 */

        PIR3bits.RC1IF = 0;
        PIE3bits.RC1IE = 1;
    }
}

static void tx_task(void)
{
    while (tx_tail != tx_head) {
        if (uart_mode == UART_MODE_J6) {
            if (!PIR3bits.TX2IF) break;
            TX2REG = tx_buf[tx_tail];
        } else {
            if (!PIR3bits.TX1IF) break;
            TX1REG = tx_buf[tx_tail];
        }
        tx_tail = (uint8_t)((tx_tail + 1u) & TX_MASK);
    }
}

static void tx_push(uint8_t c)
{
    uint8_t  next = (uint8_t)((tx_head + 1u) & TX_MASK);
    uint16_t guard = 60000u;

    while (next == tx_tail) {                   /* 满了：带超时地腾空间 */
        asm("CLRWDT");                          /* 低波特率下发大块数据要在这里等很久，顺手喂狗 */
        tx_task();
        if (--guard == 0u) {
            tx_drop++;
            return;
        }
    }
    tx_buf[tx_head] = c;
    tx_head = next;
}

static void tx_flush(void)
{
    uint16_t g1 = 60000u;
    uint16_t g2 = 60000u;

    while (tx_tail != tx_head) {
        tx_task();
        if (--g1 == 0u) break;
    }
    if (uart_mode == UART_MODE_J6) {
        while (!TX2STAbits.TRMT) {
            if (--g2 == 0u) break;
        }
    } else {
        while (!TX1STAbits.TRMT) {
            if (--g2 == 0u) break;
        }
    }
}

static void out(const char *s)
{
    while (*s) tx_push((uint8_t)*s++);
}

static void nl(void)
{
    tx_push('\r');
    tx_push('\n');
}

static const char hexd[] = "0123456789ABCDEF";

static void put_x2(uint8_t v)
{
    tx_push((uint8_t)hexd[(v >> 4) & 0x0Fu]);
    tx_push((uint8_t)hexd[v & 0x0Fu]);
}

static void put_x4(uint16_t v)
{
    put_x2((uint8_t)(v >> 8));
    put_x2((uint8_t)v);
}

static void put_u32(uint32_t v)
{
    char    b[10];
    uint8_t i = 0;

    if (v == 0u) {
        tx_push('0');
        return;
    }
    while (v) {
        b[i++] = (char)('0' + (v % 10u));
        v /= 10u;
    }
    while (i) tx_push((uint8_t)b[--i]);
}

