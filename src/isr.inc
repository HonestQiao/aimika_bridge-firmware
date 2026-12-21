/* ============================================================================
 * isr.inc — 中断服务：TMR6 节拍 / IOC 红外+编码器 / UART 收发
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 中断 ======================= */
void __interrupt() isr(void)
{
    if (PIR4bits.TMR6IF) {
        uint8_t  tl, th;
        uint16_t t16;

        PIR4bits.TMR6IF = 0;
        t256++;
        us_acc += 256u;
        if (us_acc >= 1000u) {
            us_acc -= 1000u;
            ms_ticks++;
            keys_tick();                         /* 每 1ms 采样一次按键 */
        }
        /* 把 TMR1（2MHz 自由计数，32.8ms 回绕）接成 32 位的 0.5µs 计数。
         * 每 256µs 读一次，两次读数之间 TMR1 最多走 512 拍，取 16 位差值即可 */
        tl = TMR1L;                              /* RD16=1：先读低字节 */
        th = TMR1H;
        t16 = (uint16_t)(((uint16_t)th << 8) | tl);
        t32_ticks += (uint16_t)(t16 - t32_prev);
        t32_prev = t16;
        /* RX 线电平取证：连续 5 个节拍（1.28ms）以上为低才算"空闲拉低"，
         * 9600 波特下一个全零字节最长也只拉低 0.94ms */
        {
            uint8_t rxp = (uart_mode == UART_MODE_J6) ? (uint8_t)PORTCbits.RC7
                                                      : (uint8_t)PORTBbits.RB6;
            if (!rxp) {
                if (rx_low_run < 255u) rx_low_run++;
                if (rx_low_run >= 5u) rx_low_ticks++;
            } else {
                rx_low_run = 0;
            }
        }
    }

    if (PIR0bits.IOCIF) {
        if (IOCBFbits.IOCBF6 || IOCBFbits.IOCBF7) {
            if (uart_mode == UART_MODE_J6) {
                encoder_isr_tick();             /* 内部读 RB7/RB6 并清 IOCBF6/7 */
            } else {
                IOCBFbits.IOCBF6 = 0;           /* 防御：非 J6 模式不该有这两标志 */
                IOCBFbits.IOCBF7 = 0;
            }
        }
        if (IOCBFbits.IOCBF0) {
            uint8_t  lo, hi, nx;
            uint16_t t16;

            IOCBFbits.IOCBF0 = 0;
            lo = TMR1L;                         /* RD16=1：先读低字节 */
            hi = TMR1H;
            t16 = (uint16_t)(((uint16_t)hi << 8) | lo);
            nx = (uint8_t)((ir_head + 1u) & (IR_SIZE - 1u));
            if (nx != ir_tail) {
                /* 32 位时间戳 = 节拍中断维护的 32 位计数 + 距上次节拍的那一段（不足 32.8ms） */
                ir_t[ir_head]  = t32_ticks + (uint16_t)(t16 - t32_prev);
                ir_lv[ir_head] = PORTBbits.RB0;
                ir_head = nx;
            } else {
                ir_drop++;
            }
        }
    }

    if (PIR3bits.RC1IF || PIR3bits.RC2IF) {
        uint8_t sta, c, is2;
        uint8_t next;

        /* 按标志而不是按模式选，另一路若有杂散标志也能清掉，避免中断咬死。
         * 两模式互斥，运行时只有一路 SPEN=1 会真正收到数据。 */
        if (PIR3bits.RC2IF) {
            sta = RC2STA; c = RC2REG; is2 = 1;  /* 读 RC2REG 清 RC2IF */
        } else {
            sta = RC1STA; c = RC1REG; is2 = 0;  /* 读 RC1REG 清 RC1IF */
        }

        rx_total++;
        rx_ms = ms_ticks;                       /* 中断里读 32 位计数是安全的 */

        /* STA：FERR=bit2(0x04)，OERR=bit1(0x02)。
         * 溢出时必须清零 CREN 再置 1，否则接收器一直停摆、串口从此失聪 */
        if (sta & 0x02u) {                      /* OERR：复位接收器 */
            if (is2) { RC2STAbits.CREN = 0; RC2STAbits.CREN = 1; }
            else     { RC1STAbits.CREN = 0; RC1STAbits.CREN = 1; }
            rx_overrun++;
            rx_fault = 1;
        } else if (sta & 0x04u) {               /* FERR：丢弃 */
            rx_ferr++;
            rx_fault = 1;
        } else {
            next = (uint8_t)((rx_head + 1u) & RX_MASK);
            if (next != rx_tail) {
                rx_buf[rx_head] = c;
                rx_head = next;
            } else {
                rx_overrun++;
                rx_fault = 1;
            }
        }
    }
}

