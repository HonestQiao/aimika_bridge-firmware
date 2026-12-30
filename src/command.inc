/* ============================================================================
 * command.inc — 命令解析与执行（handle_line）
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 命令处理 ======================= */
static void handle_line(char *s)
{
    char    *cmd, *arg, *a;
    uint32_t v, v2, v3;
    char    *star;
    uint32_t plen;
    bool     has_pay = false;

    star = strchr(s, '*');
    if (star) {
        *star = 0;
        has_pay = parse_u32(star + 1, &plen);
    }

    arg = s;
    cmd = tok(&arg);

    if (*cmd == 0) return;                      /* 空行不回话 */

    if (eq_ci(cmd, "PING")) {
        out("OK PONG ");
        put_u32(now_ms());
        nl();
    } else if (eq_ci(cmd, "HELLO")) {
        uint8_t di;

        out("OK AIMIKA_BRIDGE fw=" FW_VERSION " proto=");
        put_u32(PROTO_VERSION);
        out(" baud=");
        put_u32(baud_tab[baud_idx]);
        out(" up=");
        put_u32(now_ms());
        out(" dev=");                            /* 上电时扫到的器件（I2CSCAN 是现扫） */
        for (di = 0; di < dev_n && di < (uint8_t)sizeof(dev_list); di++) {
            if (di) tx_push(',');
            put_x2(dev_list[di]);
        }
        out(" mode=");
        out(uart_mode == UART_MODE_J6 ? "J6" : "USB");
        out(" boot=");                           /* 本次是否经引导块启动（ui_init 时已检测） */
        out(ui_bl_boot ? "BOOTLOADER" : "DIRECT");
        nl();
    } else if (eq_ci(cmd, "MODE")) {
        out("OK MODE ");
        out(uart_mode == UART_MODE_J6 ? "J6 RB6/RB7=ENC RC6/RC7=UART"
                                      : "USB RB6/RB7=UART");
        nl();
    } else if (eq_ci(cmd, "ENC")) {
        /* ENC     读累计步数（正=一方向，负=另一方向）
         * ENC R   读并清零 */
        int32_t v;
        a = tok(&arg);
        if (a && *a && eq_ci(a, "R")) v = encoder_take();
        else                             v = encoder_count();
        out("OK ENC ");
        if (v < 0) { out("-"); put_u32((uint32_t)(-v)); }
        else       { put_u32((uint32_t)v); }
        nl();
    } else if (eq_ci(cmd, "ECHO")) {
        out("OK ");
        out(arg);
        nl();
    } else if (eq_ci(cmd, "BAUD")) {
        uint8_t idx = BAUD_COUNT;
        a = tok(&arg);
        if (parse_u32(a, &v)) {
            uint8_t i;
            for (i = 0; i < BAUD_COUNT; i++) {
                if (baud_tab[i] == v) idx = i;
            }
        }
        if (idx == BAUD_COUNT) {
            out("ERR 2 bad baud\r\n");
            return;
        }
        out("OK");
        nl();
        tx_flush();
        uart_set_baud(idx);
    } else if (eq_ci(cmd, "DUMP")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 65535ul) {
            out("ERR 2 bad count\r\n");
            return;
        }
        for (v2 = 0; v2 < v; v2++) tx_push((uint8_t)v2);
    } else if (eq_ci(cmd, "RXCOUNT")) {
        out("OK ");
        put_u32(rx_total);
        out(" ovr=");
        put_u32(rx_overrun);
        out(" ferr=");
        put_u32(rx_ferr);
        out(" tdrop=");
        put_u32(tx_drop);
        out(" ldrop=");
        put_u32(line_drop);
        out(" pdrop=");
        put_u32(pay_drop);
        nl();
    } else if (eq_ci(cmd, "RXLINE")) {
        out("OK rb6=");
        tx_push(PORTBbits.RB6 ? '1' : '0');
        out(" rb7=");
        tx_push(PORTBbits.RB7 ? '1' : '0');
        out(" low_ms=");
        put_u32(rx_low_ticks / 4u);
        nl();
    } else if (eq_ci(cmd, "LED")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 1023ul) {
            out("ERR 2 bad arg\r\n");
        } else {
            blink_period = 0;
            led_set((uint16_t)v);
            out("OK\r\n");
        }
    } else if (eq_ci(cmd, "BLINK")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 60000ul) {
            out("ERR 2 bad arg\r\n");
        } else {
            blink_period = v;
            blink_last = now_ms();
            led_set(1023u);
            out("OK\r\n");
        }
    } else if (eq_ci(cmd, "HB")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 60000ul) {
            out("ERR 2 bad arg\r\n");
        } else {
            hb_period = v;
            hb_last = now_ms();
            out("OK\r\n");
        }
    } else if (eq_ci(cmd, "I2CSCAN")) {
        out("OK ");
        i2c_scan();
        nl();
    } else if (eq_ci(cmd, "ADC")) {
        a = tok(&arg);
        v = 0;
        if (*a) (void)parse_u32(a, &v);
        if (v != 0ul && v != 2ul && (v < 60ul || v > 63ul)) {
            out("ERR 2 bad channel\r\n");
        } else {
            out("OK ");
            put_u32(adc_read((uint8_t)v));
            nl();
        }
    } else if (eq_ci(cmd, "PWR")) {
        a = tok(&arg);
        pwr_report((*a && eq_ci(a, "RAW")) ? 1u : 0u);
    } else if (eq_ci(cmd, "I2CTR")) {
        /* I2CTR <addr7> <wlen> <rlen> <wlen 个十六进制字节>：
         * 写 wlen 字节 → 重复起始 → 读 rlen 字节。rlen=0 为纯写。结果以十六进制回 */
        uint8_t  wb[16], rb[32], n, i;
        uint8_t  st;

        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 0x7Fu) {
            out("ERR 2 bad addr\r\n");
            return;
        }
        a = tok(&arg);
        if (!parse_u32(a, &v2) || v2 > 16ul) {
            out("ERR 2 bad wlen\r\n");
            return;
        }
        a = tok(&arg);
        if (!parse_u32(a, &v3) || v3 > 32ul) {
            out("ERR 2 bad rlen\r\n");
            return;
        }
        for (n = 0; n < (uint8_t)v2; n++) {
            a = tok(&arg);
            if (parse_hex(a, &wb[n], 1u) != 1u) {
                out("ERR 2 bad data\r\n");
                return;
            }
        }
        st = i2c_xfer((uint8_t)v, wb, (uint8_t)v2, rb, (uint8_t)v3);
        if (st != 1u) {
            out("ERR 3 i2c st=");
            put_u32(st);
            nl();
        } else {
            out("OK ");
            for (i = 0; i < (uint8_t)v3; i++) put_x2(rb[i]);
            nl();
        }
    } else if (eq_ci(cmd, "KEYS")) {
        /* cur = 消抖后的状态；press / rel = 自上次 KEYS 以来按下过、松开过的位图（读走即清） */
        uint8_t kc, kp, kr;

        INTCONbits.GIE = 0;
        kc = key_cur; kp = key_press; kr = key_rel;
        key_press = 0; key_rel = 0;
        INTCONbits.GIE = 1;
        out("OK cur=");
        put_x2(kc);
        out(" press=");
        put_x2(kp);
        out(" rel=");
        put_x2(kr);
        nl();
    } else if (eq_ci(cmd, "PINS")) {
        out("OK A=");
        put_x2(PORTA);
        out(" B=");
        put_x2(PORTB);
        out(" C=");
        put_x2(PORTC);
        nl();
    } else if (eq_ci(cmd, "SRAMTEST")) {
        uint8_t r = sram_test();
        if (r == 1u)      out("OK\r\n");
        else if (r == 2u) out("ERR 3 no device\r\n");
        else              out("ERR 4 mismatch\r\n");
    } else if (eq_ci(cmd, "SRAMW")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 0x1FFFFul || !has_pay || plen == 0ul || plen > 65535ul) {
            out("ERR 2 bad arg\r\n");
            return;
        }
        sram_stream_open(v);
        pay_kind = PAY_SRAM;
        pay_need = plen;
        pay_arg  = 0;
        pay_got  = 0;
    } else if (eq_ci(cmd, "RSTINFO")) {
        /* 本次复位原因 + 上次运行的现场 */
        uint8_t f = rst_pcon0;
        out("OK boots=");
        put_u32(rst_info_boots);
        out(" pcon=");
        put_x2(f);
        out(" cause=");
        if (!(f & 0x02u)) out("POR ");
        if (!(f & 0x01u)) out("BOR ");
        if (!(f & 0x08u)) out("MCLR ");
        if (!(f & 0x04u)) out("RESET-INST ");
        if (!(f & 0x10u)) out("WDT ");
        if (!(f & 0x20u)) out("WDTWV ");
        if (f & 0x80u)    out("STKOVF ");
        if (f & 0x40u)    out("STKUNF ");
        if (f == 0x3Fu)   out("none");
        out(" prev=");
        if (rst_info_valid) {
            out("up:");
            put_u32(rst_info_up);
            out(" pcon:");
            put_x2(rst_info_pcon);
            out(" req:");
            put_u32(rst_info_req);
        } else {
            out("none");
        }
        nl();
    } else if (eq_ci(cmd, "SRAMR")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 0x1FFFFul) {
            out("ERR 2 bad arg\r\n");
            return;
        }
        a = tok(&arg);
        if (!parse_u32(a, &v2) || v2 == 0ul || v2 > 65535ul) {
            out("ERR 2 bad count\r\n");
            return;
        }
        while (v2) {
            uint16_t n = (v2 > 128ul) ? 128u : (uint16_t)v2;
            uint8_t  i;
            sram_read(v, pay_buf, n);
            for (i = 0; i < n; i++) tx_push(pay_buf[i]);
            v  += n;
            v2 -= n;
        }
    }
#if AIMIKA_BRIDGE_DIAG
    else if (eq_ci(cmd, "OLEDSTAT")) {
        /* 诊断（发布前删）：每页写到第几个字节断的 */
        out("OK pages="); put_u32(oled_pages);
        out(" ok="); put_u32(oled_ok);
        out(" nack="); put_u32(oled_fail_nack);
        out(" bus="); put_u32(oled_fail_bus);
        out(" idx="); put_u32(oled_fail_idx);
        out(" st="); put_u32(oled_fail_st);
        out(" bcl="); put_u32(oled_fail_bcl);
        out(" ign="); put_u32(i2c_ignore_nack);
        out(" irq="); put_u32(oled_flush_irq);
        nl();
    } else if (eq_ci(cmd, "OLEDDIAG")) {
        /* 诊断（发布前删）：OLEDDIAG <无应答不中止 0|1> <刷屏时开中断 0|1>，同时清计数 */
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 1ul || !parse_u32(tok(&arg), &v2) || v2 > 1ul) {
            out("ERR 2 need 2 args 0|1\r\n");
            return;
        }
        i2c_ignore_nack = (uint8_t)v;
        oled_flush_irq  = (uint8_t)v2;
        oled_pages = oled_ok = oled_fail_nack = oled_fail_bus = 0;
        oled_fail_idx = oled_fail_st = oled_fail_bcl = 0;
        PIR3bits.BCL2IF = 0;
        out("OK\r\n");
    }
#endif
    else if (eq_ci(cmd, "OLEDINIT")) {
        ui_host_owned = 1u;
        oled_init();
        out("OK\r\n");
    } else if (eq_ci(cmd, "OLEDPAGE")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 7ul || !has_pay || plen != 128ul) {
            out("ERR 2 bad arg\r\n");
            return;
        }
        ui_host_owned = 1u;
        pay_kind = PAY_OLED;
        pay_len  = 0;
        pay_arg  = v;
        pay_got  = 0;
    } else if (eq_ci(cmd, "OLEDFRAME")) {
        if (!has_pay || plen != 1024ul) {
            out("ERR 2 need *1024\r\n");
            return;
        }
        ui_host_owned = 1u;
        sram_stream_open(SRAM_FB_ADDR);
        pay_kind = PAY_FRAME;
        pay_need = 1024ul;
        pay_arg  = 1;
        pay_got  = 0;
    } else if (eq_ci(cmd, "OLEDCLR")) {
        uint8_t p;
        ui_host_owned = 1u;
        memset(pay_buf, 0, sizeof(pay_buf));
        for (p = 0; p < 8u; p++) (void)oled_page(p, pay_buf);
        out("OK\r\n");
    } else if (eq_ci(cmd, "OLEDON") || eq_ci(cmd, "OLEDOFF")) {
        ui_host_owned = 1u;
        oled_cmd(eq_ci(cmd, "OLEDON") ? 0xAFu : 0xAEu);
        out("OK\r\n");
    } else if (eq_ci(cmd, "OLEDCON")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 255ul) {
            out("ERR 2 bad arg\r\n");
        } else {
            uint8_t b[3];
            ui_host_owned = 1u;
            b[0] = 0x00; b[1] = 0x81; b[2] = (uint8_t)v;
            (void)i2c_xfer(OLED_ADDR, b, 3, 0, 0);
            out("OK\r\n");
        }
    } else if (eq_ci(cmd, "OLEDINV")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 1ul) {
            out("ERR 2 bad arg\r\n");
        } else {
            ui_host_owned = 1u;
            oled_cmd(v ? 0xA7u : 0xA6u);
            out("OK\r\n");
        }
    } else if (eq_ci(cmd, "TONE")) {
        /* TONE <dev> <hz> <ms> [duty]   dev：0=全停，1=SP1 蜂鸣器，2=SP2 扬声器 */
        uint32_t dev, hz, ms, duty;

        a = tok(&arg);
        if (!parse_u32(a, &dev) || dev > 2ul) {
            out("ERR 2 bad device\r\n");
            return;
        }
        if (dev == 0ul) {
            melody_cancel();
            sp_stop(1);
            sp_stop(2);
            out("OK\r\n");
            return;
        }
        a = tok(&arg);
        if (!parse_u32(a, &hz) || hz > 10000ul) {
            out("ERR 2 bad freq\r\n");
            return;
        }
        if (hz == 0ul) {                        /* TONE <dev> 0：只停这一路 */
            if (mel_active && mel_dev == (uint8_t)dev) melody_cancel();
            sp_stop((uint8_t)dev);
            out("OK\r\n");
            return;
        }
        if (hz < 30ul) {
            out("ERR 2 bad freq\r\n");
            return;
        }
        if (dev == 2ul && hz < 490ul) {           /* 扬声器走 PWM，最低 488Hz */
            out("ERR 2 sp2 min 490\r\n");
            return;
        }
        a = tok(&arg);
        if (!parse_u32(a, &ms) || ms > 60000ul) {
            out("ERR 2 bad ms\r\n");
            return;
        }
        a = tok(&arg);
        if (*a) {
            if (!parse_u32(a, &duty) || duty > 100ul) {
                out("ERR 2 bad duty\r\n");
                return;
            }
        } else {
            duty = 0;                            /* 省略占空比 → 用默认 */
        }
        if (duty == 0ul) duty = (dev == 1ul) ? SP1_DUTY_DEFAULT : SP2_DUTY_MAX;
        if (dev == 2ul && duty > SP2_DUTY_MAX) duty = SP2_DUTY_MAX;   /* 扬声器封顶 */
        melody_cancel();                          /* 手动发声打断旋律 */
        sp_start((uint8_t)dev, hz, (uint8_t)duty);
        tone_until[dev] = ms ? (now_ms() + ms) : 0ul;   /* ms=0：一直响到 TONE 0 */
        out("OK\r\n");
    } else if (eq_ci(cmd, "TONEM")) {
        /* TONEM <dev>：测量该路正在发出的频率 */
        a = tok(&arg);
        if (!parse_u32(a, &v) || v < 1ul || v > 2ul) {
            out("ERR 2 bad device\r\n");
        } else {
            v = tone_measure((uint8_t)v);
            if (cap_n == 0xFFu) {
                out("ERR 9 sp1 busy\r\n");       /* 量 SP2 要借 RC2，SP1 须静默 */
            } else {
                out("OK ");
                put_u32(v);
                out(" n=");
                put_u32(cap_n);
                out(" tt=");
                put_u32(cap_total);
                nl();
            }
        }
    } else if (eq_ci(cmd, "MELODY")) {
        /* MELODY <dev> *<n>：n 字节音符表流进 SRAM，收满开始播放；不带参数的 MELODY 查进度 */
        a = tok(&arg);
        if (*a == 0) {
            out("OK done=");
            put_u32(mel_active ? 0ul : 1ul);
            out(" pos=");
            put_u32(mel_pos);
            out(" total=");
            put_u32(mel_total);
            nl();
        } else if (!parse_u32(a, &v) || (v != 1ul && v != 2ul)) {
            out("ERR 2 bad device\r\n");
        } else if (!has_pay || plen == 0ul || plen > MELODY_MAX * 4u || (plen & 3u) != 0ul) {
            out("ERR 2 need *4n\r\n");
        } else {
            melody_cancel();
            sp_stop((uint8_t)v);
            sram_stream_open(SRAM_MELODY_ADDR);
            pay_kind  = PAY_MELODY;
            pay_need  = plen;
            pay_arg   = 0;
            pay_dev   = (uint8_t)v;
            pay_got   = 0;
        }
    } else if (eq_ci(cmd, "MOTOR")) {
        a = tok(&arg);
        if (!parse_u32(a, &v) ) {
            out("ERR 2 bad arg\r\n");
        } else {
            if (v) motor_on(v); else motor_off();
            out("OK\r\n");
        }
    } else if (eq_ci(cmd, "IRSTART")) {
        ir_tail = ir_head;                       /* 清空 */
        ir_drop = 0;                             /* 丢弃数也从头计：电脑端按差值判断 */
        out("OK\r\n");
    } else if (eq_ci(cmd, "IRREAD")) {
        uint8_t n = 0;
        out("OK ");
        while (ir_tail != ir_head) {
            if (n) tx_push(',');
            put_x4((uint16_t)(ir_t[ir_tail] >> 16));   /* 32 位时间戳：高 16 位在前 */
            put_x4((uint16_t)(ir_t[ir_tail] & 0xFFFFul));
            tx_push('/');
            tx_push(ir_lv[ir_tail] ? '1' : '0');
            ir_tail = (uint8_t)((ir_tail + 1u) & (IR_SIZE - 1u));
            n++;
        }
        if (n == 0u) out("none");
        out(" drop=");
        put_u32(ir_drop);
        nl();
    } else if (eq_ci(cmd, "TMR1")) {
        uint8_t  lo0 = TMR1L, hi0 = TMR1H;      /* RD16=1：先读低字节再读高字节 */
        uint16_t t0 = (uint16_t)((hi0 << 8) | lo0);
        uint8_t  lo1, hi1;
        __delay_ms(10);
        lo1 = TMR1L; hi1 = TMR1H;
        out("OK d=");
        put_u32((uint32_t)(uint16_t)(((uint16_t)(hi1 << 8) | lo1) - t0));
        nl();
    }
#if AIMIKA_BRIDGE_DIAG
    else if (eq_ci(cmd, "TICK")) {
        /* TICK <2|4> <cs 0-31> <ckps 0-7>：测量 8 位定时器在该时钟源/预分频下的计数频率。
         * 做法：周期寄存器放 255，连读三次计数值（间隔 20ms）；回绕或两次不一致时报 wrap。
         * 测完恢复寄存器原值。TMR6 是系统节拍，不在此列 */
        volatile uint8_t *cr, *nr, *pr, *tr;
        uint8_t c0, n0, p0, t0, t1, t2, d1, d2;

        a = tok(&arg);
        if (!parse_u32(a, &v) || (v != 2ul && v != 4ul)) {
            out("ERR 2 bad timer\r\n");
            return;
        }
        a = tok(&arg);
        if (!parse_u32(a, &v2) || v2 > 31ul) {
            out("ERR 2 bad cs\r\n");
            return;
        }
        a = tok(&arg);
        if (!parse_u32(a, &v3) || v3 > 7ul) {
            out("ERR 2 bad ckps\r\n");
            return;
        }
        if (v == 2ul) {
            cr = (volatile uint8_t *)0x0FBEu; nr = (volatile uint8_t *)0x0FBCu;
            pr = (volatile uint8_t *)0x0FBBu; tr = (volatile uint8_t *)0x0FBAu;
        } else {
            cr = (volatile uint8_t *)0x0FB8u; nr = (volatile uint8_t *)0x0FB6u;
            pr = (volatile uint8_t *)0x0FB5u; tr = (volatile uint8_t *)0x0FB4u;
        }
        c0 = *cr; n0 = *nr; p0 = *pr;
        *cr = (uint8_t)v2;
        *pr = 255u;
        *nr = (uint8_t)((v3 << 4) | 0x80u);
        __delay_ms(3);
        t0 = *tr;
        __delay_ms(20);
        t1 = *tr;
        __delay_ms(20);
        t2 = *tr;
        *nr = n0;
        *pr = p0;
        *cr = c0;
        d1 = (uint8_t)(t1 - t0);
        d2 = (uint8_t)(t2 - t1);
        out("OK c1=");
        put_u32(d1);
        out(" c2=");
        put_u32(d2);
        out(" hz=");
        if (d1 < 200u && d2 < 200u && (uint8_t)(d1 > d2 ? d1 - d2 : d2 - d1) <= 2u) {
            put_u32(((uint32_t)d1 + (uint32_t)d2) * 25u);   /* (d1+d2)/40ms */
        } else {
            out("wrap");
        }
        nl();
    } else if (eq_ci(cmd, "CAPD")) {
        /* CAPD <PPS输入码 hex> <模式 hex> <边沿数 1-40>：连续捕捉，报告相邻间隔的 min/max/avg（0.5µs） */
        uint8_t b1[1];

        a = tok(&arg);
        if (parse_hex(a, b1, 1u) != 1u) {
            out("ERR 2 bad src\r\n");
            return;
        }
        v = b1[0];
        a = tok(&arg);
        if (parse_hex(a, b1, 1u) != 1u) {
            out("ERR 2 bad mode\r\n");
            return;
        }
        v2 = b1[0];
        a = tok(&arg);
        if (!parse_u32(a, &v3) || v3 == 0ul || v3 > 40ul) {
            out("ERR 2 bad count\r\n");
            return;
        }
        capture_diag((uint8_t)v, (uint8_t)v2, (uint8_t)v3);
        out("OK n=");
        put_u32(capd_n);
        if (capd_n >= 2u) {
            out(" min=");
            put_u32(capd_min);
            out(" max=");
            put_u32(capd_max);
            out(" avg=");
            put_u32(capd_sum / (uint32_t)(capd_n - 1u));
        }
        nl();
    } else if (eq_ci(cmd, "IRQOFF")) {
        /* IRQOFF <ms>：关全局中断 ms 毫秒（诊断用：人为制造接收溢出，验证能恢复） */
        a = tok(&arg);
        if (!parse_u32(a, &v) || v > 500ul) {
            out("ERR 2 bad arg\r\n");
        } else {
            out("OK\r\n");
            tx_flush();
            INTCONbits.GIE = 0;
            while (v--) __delay_ms(1);
            INTCONbits.GIE = 1;
        }
    } else if (eq_ci(cmd, "WDTTEST")) {
        /* WDTTEST：故意从此不再清狗。约 2 秒后应被看门狗复位，之后 RSTINFO 的 cause 里应有 WDT。
         * 先把声音、马达停掉：复位前的这段时间里板子保持安静 */
        out("OK\r\n");
        melody_cancel();
        sp_stop(1);
        sp_stop(2);
        motor_off();
        tx_flush();
        for (;;) { }
    } else if (eq_ci(cmd, "RD") || eq_ci(cmd, "WR")) {
        /* RD <sfr 十六进制地址> [WR: <值十六进制>]：直接读写特殊功能寄存器（仅调试期使用，发布版删除 WR） */
        uint8_t  ab[2] = {0, 0};
        volatile uint8_t *p;

        a = tok(&arg);
        if (parse_hex(a, ab, 2u) != 2u || (ab[0] != 0x0Fu && ab[0] != 0x0Eu)) {
            out("ERR 2 bad sfr\r\n");
            return;
        }
        p = (volatile uint8_t *)(uint16_t)((ab[0] << 8) | ab[1]);
        if (eq_ci(cmd, "WR")) {
            a = tok(&arg);
            if (parse_hex(a, ab, 1u) != 1u) {
                out("ERR 2 bad val\r\n");
                return;
            }
            if (wr_blocked((uint16_t)p)) {
                out("ERR 8 blocked\r\n");
                return;
            }
            *p = ab[0];
        }
        out("OK ");
        put_x2(*p);
        nl();
    }
#endif
    else if (eq_ci(cmd, "RESET")) {
        out("OK\r\n");
        tx_flush();
        rst_prev_req = 1;
        asm("RESET");
    } else {
        out("ERR 1 unknown\r\n");
    }
    (void)a;
}

/* 收包出错后的处理。取字节的循环里和主循环里都会调：必须在把残缺数据往下传之前就拦住。
 * 一律进入重同步——哪怕是"刚回完 OK、下一页还没开始"的空档出的错（固件正阻塞在 I2C 刷屏，
 * 环形缓冲就是在这时满的），否则后面的字节会错位。错波特率探测时因此会多回一条 ERR 7，无害 */
