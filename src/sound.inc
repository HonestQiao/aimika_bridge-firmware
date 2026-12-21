/* ============================================================================
 * sound.inc — 蜂鸣器/扬声器/PWM、旋律、马达、LED
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 声音与马达 ======================= */
/* SP1 = CCP1 → RC2，时基 TMR2；SP2 = PWM3 → RA3，时基 TMR4；PPS 在 main 里只写一次 */
static void sound_init(void)
{
    CCP1CON = 0x00;
    PWM3CON = 0x00;
    T2CLKCON = 0x01; T2HLT = 0x00; T2RST = 0x00;
    T4CLKCON = 0x01; T4HLT = 0x00; T4RST = 0x00;
    CCPTMRSbits.C1TSEL = 0x1;                   /* CCP1 ← TMR2 */
    CCPTMRSbits.P3TSEL = 0x2;                   /* PWM3 ← TMR4 */
    T2PR = 0xFF; T4PR = 0xFF;
    T2CON = 0x00; T4CON = 0x00;                 /* 1:1，先不启动 */
    LATC2 = 0; TRISC2 = 0; RC2PPS = 0x05;       /* CCP1 → RC2（查表 20-3） */
    LATA3 = 0; TRISA3 = 0; RA3PPS = 0x07;       /* PWM3 → RA3 */
}

/* 发声。SP1（蜂鸣器）30Hz–10kHz；SP2（扬声器）最低 490Hz。
 * 几条硬约束：
 *   - PWM 的时基必须是 FOSC/4；换 MFINTOSC 后周期和占空比都不可靠
 *   - CCP 模块的占空比在 FMT=0 时是 CCPRxH:L 这个 16 位值的低 10 位
 *     （PWM 专用模块的 PWMxDC 才是 DCH<7:0> + DCL<7:6>）
 *   - 8 位周期配 FOSC/4、1:128 预分频，最低只能到 488Hz。
 *     所以蜂鸣器的低音改走 CCP1 比较模式 0001（匹配时翻转输出并清零定时器）+ TMR3：
 *     硬件方波、50% 占空比、16 位分辨率，30–488Hz 准确 */
static void sp_start(uint8_t sp, uint32_t hz, uint8_t pct)
{
    uint16_t period;
    uint8_t  k = 0;
    uint32_t div;
    uint32_t d;

    if (hz < 30ul) hz = 30ul;
    if (hz > 10000ul) hz = 10000ul;
    if (pct > 100u) pct = 100u;

    if (sp == 1u && hz < 490ul) {
        uint32_t ccpr = 2000000ul / (2ul * hz) - 1ul;

        sp_stop(1);
        CCPTMRSbits.C1TSEL = 0x2;                 /* CCP1 ← TMR3（比较模式用 16 位定时器） */
        T3GCON  = 0x00;
        TMR3H   = 0; TMR3L = 0;
        TMR3CLK = 0x01;                           /* FOSC/4 */
        CCPR1H  = (uint8_t)(ccpr >> 8);
        CCPR1L  = (uint8_t)ccpr;
        CCP1CON = 0x81;                           /* EN=bit7，MODE=0001：翻转输出 + 清零 TMR3 */
        TMR3CON = 0x33;                           /* ON, RD16, 1:8 → 2MHz */
        return;
    }
    if (hz < 490ul) hz = 490ul;                   /* 扬声器：低于 488Hz 不出（功放本身高通约 2kHz） */

    /* 预分频 CKPS[2:0]：000=1:1 … 111=1:128。选最小够用的那档，让周期寄存器用满 250 级以上 */
    div = 16000000ul;
    while (k < 7u && (div / hz) > 256ul) {
        k++;
        div >>= 1;
    }
    period = (uint16_t)(div / hz) - 1u;
    if (period > 255u) period = 255u;

    d = (uint32_t)pct * ((uint32_t)period + 1UL) * 4UL / 100UL;
    if (d > 1023ul) d = 1023ul;

    if (sp == 1u) {
        T2CLKCON = 0x01;
        T2PR   = (uint8_t)period;
        T2CON  = (uint8_t)(k << 4);
        CCP1CON = 0x00;
        CCPR1H = (uint8_t)((d >> 8) & 0x03u);    /* 占空比 = CCPR1H:L 的低 10 位 */
        CCPR1L = (uint8_t)d;
        CCP1CON = 0x8C;                          /* EN=bit7，MODE=1100：PWM */
        T2CONbits.TMR2ON = 1;
    } else {
        T4CLKCON = 0x01;
        T4PR   = (uint8_t)period;
        T4CON  = (uint8_t)(k << 4);
        PWM3CON = 0x80;                          /* EN=bit7（POL=bit4=0 正常极性） */
        PWM3DCH = (uint8_t)(d >> 2);             /* PWM 专用模块：DCH<7:0> + DCL<7:6> */
        PWM3DCL = (uint8_t)((d & 0x0003u) << 6);
        T4CONbits.TMR4ON = 1;
    }
}

static void sp_stop(uint8_t sp)
{
    if (sp == 1u) {
        CCP1CON = 0x00;                          /* 清零同时把比较输出锁存器拉低 */
        T2CONbits.TMR2ON = 0;
        TMR3CON = 0x00;
        CCPTMRSbits.C1TSEL = 0x1;                /* 恢复成 PWM 用的 TMR2 */
        LATC2 = 0;
    } else {
        PWM3CONbits.PWM3EN = 0;
        T4CONbits.TMR4ON = 0;
        LATA3 = 0;                              /* 拉低防 U3 发热 */
    }
    tone_until[sp] = 0;
}

/* ======================= 旋律作业 =======================
 * 音符表在 SRAM 的 SRAM_MELODY_ADDR：每个音符 4 字节 = uint16 频率（0 = 休止）+ uint16 毫秒，小端。
 * 主循环按时刻逐个音符推进，音符之间的间隔由电脑端排进表里。
 * 作业期间这一路的 tone_until 清零，不让"声音到点自停"打断；最后一个音符排完后把它的结束时刻
 * 交给 tone_until，由主循环统一停 */
static void melody_cancel(void)
{
    mel_active = 0;
}

static void melody_start(uint8_t dev, uint16_t n)
{
    mel_dev    = dev;
    mel_total  = n;
    mel_pos    = 0;
    mel_next   = now_ms();
    mel_active = 1;
}

static void melody_step(uint32_t now)
{
    uint8_t  b[4];
    uint16_t hz, ms;

    if (!mel_active) return;
    while ((int32_t)(now - mel_next) >= 0) {
        sram_read(SRAM_MELODY_ADDR + 4ul * mel_pos, b, 4);
        hz = (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8));
        ms = (uint16_t)((uint16_t)b[2] | ((uint16_t)b[3] << 8));
        if (hz == 0u) {
            sp_stop(mel_dev);
        } else {
            sp_start(mel_dev, hz, (mel_dev == 1u) ? SP1_DUTY_DEFAULT : SP2_DUTY_MAX);
            tone_until[mel_dev] = 0;
        }
        mel_pos++;
        if (ms == 0u) ms = 1u;
        mel_next += ms;
        if (mel_pos >= mel_total) {
            mel_active = 0;
            if (hz != 0u) tone_until[mel_dev] = mel_next;   /* 最后一个音符到点由主循环停 */
            return;
        }
    }
}

/* 捕捉用的 32 位时间戳：边沿时刻由硬件锁存在 CCPR2（16 位，TMR1 = 2MHz），这里只是数 TMR1 的溢出次数。
 * TMR1 每 32.8ms 回绕一次，30Hz 的周期（33.3ms）已经超过它，所以必须扩展。
 * TMR1 的中断允许位不打开；溢出标志只在这两个诊断函数里轮询，红外捕获用的是中断里的 16 位差值，互不影响 */
static uint8_t t1_ovf;

static void t1_poll(void)
{
    if (PIR4bits.TMR1IF) {
        PIR4bits.TMR1IF = 0;
        t1_ovf++;
    }
}

static uint32_t cap_stamp(uint16_t c16)
{
    /* 捕捉与处理之间若刚好发生溢出：捕捉值很小则属于新的一轮 */
    if (PIR4bits.TMR1IF && c16 < 0x8000u) {
        PIR4bits.TMR1IF = 0;
        t1_ovf++;
    }
    return ((uint32_t)t1_ovf << 16) | c16;
}

/* 自测：CCP2 捕捉 sp 输出的上升沿，用 TMR1（2MHz）量 16 个周期，返回频率 Hz；
 * 没在响或超时返回 0。最长阻塞 17 个周期（30Hz 时约 0.57s），仅诊断用。
 * SP2：RA3 上捕不到沿，改为把 PWM3 临时镜像到 RC2 上量，要求 SP1 没在响。
 * 超时按毫秒算（节拍中断在跑，now_ms() 在这里照样走）。30Hz 的 17 个上升沿相隔 16 个周期约
 * 533ms，上限取 700ms，小于看门狗约 2 秒，所以这段不用喂狗 */
#define TONEM_WAIT_MS 700ul
static uint8_t  cap_n;                           /* 调试现场：实际捕捉到的边沿数 */
static uint32_t cap_total;                       /* 调试现场：首末边沿之间的 TMR1 计数 */

static uint32_t tone_measure(uint8_t sp)
{
    uint32_t total = 0, n = 0;
    uint32_t prev = 0, t, t0 = now_ms();

    if (sp == 2u) {
        if (CCP1CON & 0x80u) {
            cap_n = 0xFFu;                       /* 哨兵：SP1 在响，没法借 RC2 来量 */
            return 0ul;
        }
        RC2PPS = 0x07;                           /* PWM3 → RC2 */
    }
    /* 捕捉源：CCP2CAP 的 CTS=0000 表示"CCP2PPS 选定的引脚"（0001/0010/0011 是 C1_out/C2_out/IOC），
     * 引脚的 PPS 输入码写进 CCP2PPS：RC2=0x12 */
    CCPTMRSbits.C2TSEL = 0x1;                    /* 捕捉模式选 TMR1 */
    CCP2PPS = 0x12u;
    CCP2CAP = 0x00;
    CCP2CON = 0x00;
    PIR6bits.CCP2IF = 0;
    CCP2CON = 0x85;                              /* EN=bit7，MODE=0101：每个上升沿捕捉 */
    t1_ovf = 0;
    PIR4bits.TMR1IF = 0;
    while (n < 17ul && (uint32_t)(now_ms() - t0) < TONEM_WAIT_MS) {
        t1_poll();
        if (PIR6bits.CCP2IF) {
            PIR6bits.CCP2IF = 0;
            t = cap_stamp((uint16_t)((CCPR2H << 8) | CCPR2L));
            if (n) total += t - prev;
            prev = t;
            n++;
        }
    }
    CCP2CON = 0x00;
    if (sp == 2u) RC2PPS = 0x05;                 /* 恢复 CCP1 → RC2 */
    cap_n = (uint8_t)n;
    cap_total = total;
    if (n < 17ul || total == 0ul) return 0ul;
    return (16ul * 2000000ul + total / 2ul) / total;
}

#if AIMIKA_BRIDGE_DIAG
/* 波形诊断：CCP2 捕捉 PPS 输入码 src 上的边沿（mode=0x83 每个沿，0x85 仅上升沿），
 * 记下相邻间隔（TMR1 计数，0.5µs），报告最小/最大/平均。最多等 want 个沿或超时。 */
static uint8_t  capd_n;
static uint32_t capd_min, capd_max;
static uint32_t capd_sum;

static void capture_diag(uint8_t src, uint8_t mode, uint8_t want)
{
    uint32_t prev = 0, t, d, t0 = now_ms();   /* 超时按毫秒算（原来按循环次数，会超过看门狗周期）：最多等 1.5 秒 */

    capd_n = 0; capd_min = 0xFFFFFFFFul; capd_max = 0; capd_sum = 0;
    CCPTMRSbits.C2TSEL = 0x1;
    CCP2PPS = src;
    CCP2CAP = 0x00;
    CCP2CON = 0x00;
    PIR6bits.CCP2IF = 0;
    CCP2CON = mode;
    t1_ovf = 0;
    PIR4bits.TMR1IF = 0;
    while (capd_n < want && (uint32_t)(now_ms() - t0) < 1500ul) {
        t1_poll();
        if (PIR6bits.CCP2IF) {
            PIR6bits.CCP2IF = 0;
            t = cap_stamp((uint16_t)((CCPR2H << 8) | CCPR2L));
            if (capd_n) {
                d = t - prev;
                capd_sum += d;
                if (d < capd_min) capd_min = d;
                if (d > capd_max) capd_max = d;
            }
            prev = t;
            capd_n++;
        }
    }
    CCP2CON = 0x00;
    if (capd_n < 2u) capd_min = 0;
}
#endif /* AIMIKA_BRIDGE_DIAG */

/* WR 命令的黑名单：写这些寄存器可能让板子失聪、复位、锁死或动到程序存储器。
 * 来自一次真实事故——把凭印象猜的地址当 LATA 写 0，实际是 TRISB，整个 B 口变输出，
 * RB6 与 MCP2221 的发送脚对顶。寄存器地址一律以芯片头文件为准。 */
static bool wr_blocked(uint16_t a)
{
    static const uint16_t blk[] = {
        0x0F87u, 0x0F88u, 0x0F89u,               /* TRISA/B/C */
        0x0EB0u, 0x0EF0u, 0x0EF1u,               /* RX1PPS、RB6PPS、RB7PPS：串口引脚映射 */
        0x0F9Au, 0x0F9Bu, 0x0F9Cu, 0x0F9Du, 0x0F9Eu, /* 波特率、收发控制 */
        0x0FF2u,                                 /* INTCON */
        0x0ED2u, 0x0ED3u, 0x0ED4u, 0x0ED5u,      /* CPUDOZE、OSCCON1/2/3 */
        0x0ED8u, 0x0ED9u, 0x0EDAu,               /* OSCTUNE、OSCFRQ、VREGCON */
        0x0FD7u, 0x0FD6u,                        /* PCON0/1 */
        0x0ECDu, 0x0ECEu,                        /* WDTCON0/1 */
        0x0FFCu,                                 /* STKPTR */
        0x0F80u, 0x0F81u,                        /* NVMCON1/2 */
        0x0E9Bu,                                 /* PPSLOCK */
        0
    };
    uint8_t i;

    for (i = 0; blk[i] != 0u; i++) {
        if (blk[i] == a) return true;
    }
    return false;
}

static void motor_on(uint32_t ms)
{
    if (ms > MOTOR_MAX_MS) ms = MOTOR_MAX_MS;
    LATB5 = 1;
    motor_until = now_ms() + ms;
}

static void motor_off(void)
{
    LATB5 = 0;
    motor_until = 0;
}

/* ======================= LED（RA4，PWM4/TMR6，低电平点亮） ======================= */
static void led_set(uint16_t duty)              /* duty: 0=最亮，1023=熄灭 */
{
    if (duty > 1023u) duty = 1023u;
    PWM4DCH = (uint8_t)((duty & 0x03FCu) >> 2);
    PWM4DCL = (uint8_t)((duty & 0x0003u) << 6);
}

static void led_init(void)
{
    CCPTMRSbits.P4TSEL = 0x3;                   /* PWM4 ← TMR6（与节拍共用，约 3.9kHz） */
    PWM4CON = 0x00;
    led_set(1023u);
    RA4PPS = 0x08;                              /* PWM4 → RA4，只写这一次 */
    TRISA4 = 0;
    PWM4CON = 0x80;                             /* EN=bit7。禁止时引脚输出模块默认的低电平，LED 会常亮 */
}

