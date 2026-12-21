/* ============================================================================
 * i2c.inc — MSSP2 I2C 主机与诊断
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= I2C 主机（MSSP2，RC3/RC4，查询式带超时） ======================= */
#define I2C_GUARD 20000u

static bool i2c_idle(void)
{
    uint16_t g = I2C_GUARD;

    while ((SSP2CON2 & 0x1Fu) || SSP2STATbits.R_nW) {
        if (--g == 0u) return false;
    }
    return true;
}

static bool i2c_wait(void)
{
    uint16_t g = I2C_GUARD;

    while (!PIR3bits.SSP2IF) {
        if (--g == 0u) return false;
    }
    PIR3bits.SSP2IF = 0;
    return true;
}

static bool i2c_start(void)
{
    if (!i2c_idle()) return false;
    PIR3bits.SSP2IF = 0;
    SSP2CON2bits.SEN = 1;
    return i2c_wait();
}

static bool i2c_restart(void)
{
    if (!i2c_idle()) return false;
    PIR3bits.SSP2IF = 0;
    SSP2CON2bits.RSEN = 1;
    return i2c_wait();
}

static bool i2c_stop(void)
{
    if (!i2c_idle()) return false;
    PIR3bits.SSP2IF = 0;
    SSP2CON2bits.PEN = 1;
    return i2c_wait();
}

static bool i2c_put(uint8_t b, bool *ack)
{
    if (!i2c_idle()) return false;
    SSP2CON1bits.WCOL = 0;
    PIR3bits.SSP2IF = 0;
    SSP2BUF = b;
    if (!i2c_wait()) return false;
    *ack = (SSP2CON2bits.ACKSTAT == 0);
    return true;
}

static bool i2c_get(uint8_t *b, bool ack)
{
    if (!i2c_idle()) return false;
    PIR3bits.SSP2IF = 0;
    SSP2CON2bits.RCEN = 1;
    if (!i2c_wait()) return false;
    *b = SSP2BUF;
    if (!i2c_idle()) return false;
    SSP2CON2bits.ACKDT = ack ? 0 : 1;
    PIR3bits.SSP2IF = 0;
    SSP2CON2bits.ACKEN = 1;
    return i2c_wait();
}

static void i2c_bus_recover(void)
{
    /* 与官方 I2C_BusRecover 同法：卸下模块，手打 9 个时钟 + STOP */
    uint8_t pulses = 0;

    SSP2CON1bits.SSPEN = 0;
    LATC3 = 0; TRISC3 = 1;
    LATC4 = 0; TRISC4 = 1;
    __delay_us(5);
    if (!PORTCbits.RC4) {
        do {
            TRISC3 = 0; __delay_us(5);
            TRISC3 = 1; __delay_us(5);
            pulses++;
        } while (pulses < 9u && !PORTCbits.RC4);
        LATC4 = 0; TRISC4 = 0; __delay_us(5);
        TRISC3 = 1;            __delay_us(5);
        TRISC4 = 1;            __delay_us(5);
    }
    TRISC3 = 1;
    TRISC4 = 1;
    SSP2CON2 = 0x00;
    SSP2CON1bits.WCOL = 0;
    SSP2CON1bits.SSPOV = 0;
    PIR3bits.SSP2IF = 0;
    SSP2CON1bits.SSPEN = 1;
    (void)pulses;
}

static void i2c_init(void)
{
    ANSELCbits.ANSELC3 = 0; LATC3 = 0; TRISC3 = 1;
    ANSELCbits.ANSELC4 = 0; LATC4 = 0; TRISC4 = 1;
    SSP2CON1bits.SSPEN = 0;
    RC3PPS     = 0x11;                          /* RC3 ← MSSP2 SCL2 */
    RC4PPS     = 0x12;                          /* RC4 ← MSSP2 SDA2 */
    SSP2CLKPPS = 0x13;                          /* RC3 → MSSP2 SCL2 */
    SSP2DATPPS = 0x14;                          /* RC4 → MSSP2 SDA2 */
    SSP2STAT = 0x00;                            /* CKE=0, SMP=0（快速模式） */
    SSP2CON3 = 0x00;
    SSP2ADD  = 39u;                             /* 16MHz/(4*(39+1)) = 400kHz */
    SSP2CON1 = 0x28;                            /* I2C 主机，SSPEN=1 */
    PIR3bits.SSP2IF = 0;
    PIE3bits.SSP2IE = 0;                        /* 查询式 */
}

/* ---- I2C 诊断开关（发布前删）----
 * 两个运行时开关用于对照刷屏时是否关中断、数据字节无应答是否中止。 */
static uint8_t  i2c_ignore_nack;     /* 1 = 地址被应答后，数据字节无应答也不中止（播放器的行为） */
static uint8_t  oled_flush_irq = 1;  /* 1 = 刷屏时照常开中断；0 = 刷屏时关中断（播放器的行为） */
static uint16_t oled_pages, oled_ok, oled_fail_nack, oled_fail_bus;
static uint8_t  oled_fail_idx, oled_fail_st, oled_fail_bcl;

/* 完整事务：START + 写 wlen 字节 +（可选 RESTART + 读 rlen 字节）+ STOP。
 * 返回 1 成功，0 总线/超时错误，2 无应答。 */
static uint8_t i2c_xfer(uint8_t addr7, const uint8_t *w, uint8_t wlen, uint8_t *r, uint8_t rlen)
{
    uint8_t i;
    bool    ack = false;

    if (!i2c_start()) { oled_fail_idx = 0xFFu; oled_fail_st = 0u; oled_fail_bcl = PIR3bits.BCL2IF; i2c_bus_recover(); return 0; }
    if (!i2c_put((uint8_t)(addr7 << 1), &ack)) { oled_fail_idx = 0xFEu; oled_fail_st = 0u; oled_fail_bcl = PIR3bits.BCL2IF; i2c_bus_recover(); return 0; }
    if (!ack) { (void)i2c_stop(); return 2; }

    for (i = 0; i < wlen; i++) {
        if (!i2c_put(w[i], &ack)) {
            oled_fail_idx = i; oled_fail_st = 0u; oled_fail_bcl = PIR3bits.BCL2IF;
            i2c_bus_recover(); return 0;
        }
        if (!ack) {
            if (i2c_ignore_nack) continue;      /* 诊断：照发不误 */
            oled_fail_idx = i; oled_fail_st = 2u; oled_fail_bcl = PIR3bits.BCL2IF;
            (void)i2c_stop(); return 2;
        }
    }

    if (rlen) {
        if (!i2c_restart()) { i2c_bus_recover(); return 0; }
        if (!i2c_put((uint8_t)((addr7 << 1) | 1u), &ack)) { i2c_bus_recover(); return 0; }
        if (!ack) { (void)i2c_stop(); return 2; }
        for (i = 0; i < rlen; i++) {
            if (!i2c_get(&r[i], i < (uint8_t)(rlen - 1u))) { i2c_bus_recover(); return 0; }
        }
    }
    (void)i2c_stop();
    return 1;
}

static uint8_t i2c_probe(uint8_t addr7)
{
    uint8_t r = i2c_xfer(addr7, 0, 0, 0, 0);
    return (r == 1u) ? 1u : 0u;
}

/* 扫一遍总线，把应答的 7 位地址收进 list。返回找到的个数（最多计到 255） */
static uint8_t i2c_collect(uint8_t *list, uint8_t max)
{
    uint8_t i, n = 0;

    for (i = 0x08; i <= 0x77u; i++) {
        if (i2c_probe(i)) {
            if (n < max) list[n] = i;
            if (n < 255u) n++;
        }
    }
    return n;
}

static void i2c_scan(void)
{
    uint8_t list[16];
    uint8_t n = i2c_collect(list, (uint8_t)sizeof(list));
    uint8_t i;

    if (n == 0u) { out("none"); return; }
    for (i = 0; i < n && i < (uint8_t)sizeof(list); i++) {
        if (i) tx_push(',');
        put_x2(list[i]);
    }
}

