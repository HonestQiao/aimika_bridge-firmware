/* ============================================================================
 * oled.inc — SSD1309/1315 OLED 页缓冲刷屏
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= OLED（SSD1309/1315，I2C 0x3C，复位 RC5） ======================= */
#define OLED_ADDR 0x3Cu

static void oled_cmd(uint8_t c)
{
    uint8_t b[2];
    b[0] = 0x00;
    b[1] = c;
    (void)i2c_xfer(OLED_ADDR, b, 2, 0, 0);
}

/* 每页两个独立事务：
 *   事务一：控制字节 0x00 + 设页 + 设列起始；事务二：控制字节 0x40 + 128 字节数据。
 * 不能把命令和数据并进同一个事务，否则数据不进显存。 */
static uint8_t oled_page(uint8_t page, const uint8_t *data)
{
    static uint8_t line[129];
    uint8_t a[4];
    uint8_t st;

    if (page > 7u) return 0;
    oled_pages++;
    a[0] = 0x00;
    a[1] = (uint8_t)(0xB0u | page);
    a[2] = 0x00;                                /* 列低 4 位 */
    a[3] = 0x10;                                /* 列高 4 位 */
    st = i2c_xfer(OLED_ADDR, a, 4, 0, 0);
    if (st == 1u) {
        line[0] = 0x40;
        memcpy(&line[1], data, 128u);
        if (!oled_flush_irq) INTCONbits.GIE = 0;    /* 诊断：刷这一页时关中断 */
        st = i2c_xfer(OLED_ADDR, line, 129u, 0, 0);
        if (!oled_flush_irq) INTCONbits.GIE = 1;
    }
    if (st == 1u) {
        oled_ok++;
    } else if (st == 2u) {
        oled_fail_nack++;
    } else {
        oled_fail_bus++;
    }
    return st;
}

static void oled_init(void)
{
    static const uint8_t init_seq[] = {        /* 与播放器相同的序列，每条命令单独一个事务 */
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
        0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8, 0xDA, 0x12,
        0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6
    };
    uint8_t i, p;

    ANSELCbits.ANSELC5 = 0;
    TRISC5 = 0;
    LATC5  = 1;                                 /* 复位脉冲与播放器相同：高 100ms、低 100ms、高 100ms */
    __delay_ms(100);
    LATC5  = 0;
    __delay_ms(100);
    LATC5  = 1;
    __delay_ms(100);

    for (i = 0; i < (uint8_t)sizeof(init_seq); i++) oled_cmd(init_seq[i]);

    memset(pay_buf, 0, sizeof(pay_buf));
    for (p = 0; p < 8u; p++) (void)oled_page(p, pay_buf);
    __delay_ms(100);                            /* 等电荷泵稳定 */
    oled_cmd(0xAF);
    oled_ready = 1;
}

static void oled_flush_frame(void)
{
    uint8_t p;

    for (p = 0; p < 8u; p++) {
        sram_read(SRAM_FB_ADDR + (uint32_t)p * 128u, pay_buf, 128u);
        (void)oled_page(p, pay_buf);
    }
}

