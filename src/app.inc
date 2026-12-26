/* ============================================================================
 * app.inc — main() 初始化与主循环
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 主函数 ======================= */
void main(void)
{
    uint32_t now;
    uint32_t last_rx;
    uint8_t  k, saved_mode;

    /* 复位取证要最先做：读走复位原因，再把标志位全部置回"未发生"。
     * 低 6 位是 1=未发生；堆栈上下溢两位是 1=发生，未发生应为 0 */
    rst_pcon0 = PCON0;
    PCON0 = 0x3F;
    if (rst_magic == RST_MAGIC) {
        rst_info_valid = 1;
        rst_info_up    = rst_prev_up;
        rst_info_pcon  = rst_prev_pcon;
        rst_info_req   = rst_prev_req;
        rst_info_boots = (uint8_t)((rst_boots < 255u) ? rst_boots + 1u : 255u);
    } else {
        rst_info_valid = 0;
        rst_info_boots = 1;
    }
    rst_magic     = RST_MAGIC;
    rst_boots     = rst_info_boots;
    rst_prev_pcon = rst_pcon0;
    rst_prev_req  = 0;

    /* RA0/RA2 保留给 ADC，其余全部数字 */
    ANSELA = 0x05;
    ANSELB = 0x00;
    ANSELC = 0x00;

    /* 声音与马达相关的输出：第一时间输出低电平（上电静默）。
     * RC2/RA3 的 PPS 映射留给 sound_init() 只写一次 */
    LATC2 = 0; TRISC2 = 0;                      /* SP1 */
    LATA3 = 0; TRISA3 = 0;                      /* SP2 */
    LATB5 = 0; TRISB5 = 0; RB5PPS = 0x00;      /* 马达 */
    LATA4 = 1; TRISA4 = 0;                     /* LED1 灭 */

    keys_init();
    i2c_init();
    /* 上电模式选择：按住 AN2 开机 → UART 并记住；按住 RA7 开机 → ENC 并记住；
     * 都不按 → 沿用外部 EEPROM 记忆的模式（无有效记录默认 UART）。AN2 优先于 RA7。
     * keys_init() 已配好三键弱上拉，稍作延时待上拉稳定后读一次即可。 */
    __delay_ms(5);
    k = keys_read();
    saved_mode = UART_MODE_USB;
    (void)mode_load(&saved_mode);
    if (k & 0x10u) {                     /* AN2：UART */
        uart_mode = UART_MODE_USB;
        mode_save(uart_mode);
    } else if (k & 0x01u) {              /* RA7：ENC(J6) */
        uart_mode = UART_MODE_J6;
        mode_save(uart_mode);
    } else {
        uart_mode = saved_mode;
    }
    ir_init();
    dev_n = i2c_collect(dev_list, (uint8_t)sizeof(dev_list));   /* 上电点一次名，HELLO 用 */
    sram_init();
    sound_init();
    led_init();
    adc_init();
    uart_init(BAUD_DEFAULT_IDX);
    tick_init();
    pwr_init();

    INTCONbits.PEIE = 1;
    INTCONbits.GIE  = 1;

    blink_period = 1000u;
    blink_last = now_ms();
    led_set(1023u);

    oled_init();                   /* 上电把屏复位、清屏、点亮：显存从干净的状态开始 */
    ui_init();                     /* 显示启动画面，2 秒后切主界面 */

    WDTCON0bits.SEN = 1;           /* 初始化都做完了再开看门狗（约 2 秒）；主循环每圈清零 */

    for (;;) {
        asm("CLRWDT");
        rx_task();
        tx_task();

        /* 先取"最后一字节时刻"，再取"现在"。顺序反过来时，两次取样之间若有新字节到达，
         * 差值为负、按无符号解释成 42 亿，会被当成超时 */
        last_rx = rx_last_ms();
        now = now_ms();
        rst_prev_up = now;                        /* 复位现场：时刻更新"最后活着"的时刻 */

        /* 载荷超时：连续 500ms 没有新字节就放弃，恢复到命令态。
         * 半行超时放宽到 2s（串口终端里人工敲命令会有停顿），超时明确回错；
         * SDK 握手不依赖它，握手先发换行即可冲掉错波特率留下的残行 */
        if (pay_kind != PAY_NONE) {
            if ((now - last_rx) > 500u) {
                /* 现场数据用于分辨"载荷真的断了"和"计时出了问题" */
                out("ERR 5 payload timeout now=");
                put_u32(now);
                out(" rx=");
                put_u32(last_rx);
                out(" t0=");
                put_u32(pay_t0);
                out(" t1=");
                put_u32(pay_t1);
                out(" got=");
                put_u32(pay_got);
                nl();
                payload_abort();
            }
        } else if (line_len) {
            if ((now - last_rx) > 2000u) {
                line_drop += line_len;
                line_len = 0;
                out("ERR 7 line timeout\r\n");
            }
        }

        /* 收包出过错（溢出 / 帧错 / 环形缓冲满）：丢过字节，数据已不完整。
         * 载荷进行中必须立刻放弃；随后进入"重同步"——把还在路上的字节全部丢掉，直到线路安静 30ms，
         * 才回一条错误。这样电脑收到错误时，流已经重新对齐。
         * 460800 下八页流水推送时环形缓冲可能填满 */
        rx_fault_begin();
        if (rx_resync && rx_tail == rx_head && (now - last_rx) > 30u) {
            rx_resync = 0;
            out(rx_err_msg);
        }

        /* 声音到点自停 */
        if (tone_until[1] && (int32_t)(now - tone_until[1]) >= 0) sp_stop(1);
        if (tone_until[2] && (int32_t)(now - tone_until[2]) >= 0) sp_stop(2);
        /* 马达到点自停 */
        if (motor_until && (int32_t)(now - motor_until) >= 0) motor_off();
        /* 旋律逐音符推进。有载荷在往 SRAM 里流的时候不动（那期间片选被流式写占着） */
        if (pay_kind == PAY_NONE) melody_step(now);

        /* 心跳闪灯：每周期亮 50ms，表示固件在跑 */
        if (blink_period && (uint32_t)(now - blink_last) >= blink_period) {
            blink_last = now;
            led_set(0u);
            blink_lit = 1;
            led_since = now;
        }
        if (blink_lit && (uint32_t)(now - led_since) >= 50u) {
            led_set(1023u);
            blink_lit = 0;
        }

        /* 供电状态监测与欠压保护 */
        pwr_tick();

        /* 板上本地界面（无串口通信时刷新） */
        ui_tick();

        /* 周期心跳上报 */
        if (hb_period && (uint32_t)(now - hb_last) >= hb_period) {
            hb_last = now;
            out("HB ");
            put_u32(now);
            nl();
        }
    }
}
