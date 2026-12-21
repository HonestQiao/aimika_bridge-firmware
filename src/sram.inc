/* ============================================================================
 * sram.inc — SPI SRAM 23LC1024
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= SPI SRAM 23LC1024（与官方 sram_self.c 一致） ======================= */
#define SRAM_CS_LOW()   (LATA5 = 0)
#define SRAM_CS_HIGH()  (LATA5 = 1)

static bool spi_xfer(uint8_t d, uint8_t *r)
{
    uint16_t guard = 5000u;

    SSP1BUF = d;
    while (!SSP1STATbits.BF) {
        if (--guard == 0u) return false;
    }
    *r = SSP1BUF;
    return true;
}

static void sram_init(void)
{
    uint8_t r;

    ANSELA5 = 0; TRISA5 = 0; SRAM_CS_HIGH();   /* 位名沿用官方 sram_self.c */

    ANSELBbits.ANSELB1 = 0; TRISBbits.TRISB1 = 0; RB1PPS = 0x0F;   /* SCK1 */
    ANSELBbits.ANSELB3 = 0; TRISBbits.TRISB3 = 0; RB3PPS = 0x10;   /* SDO1 */
    ANSELBbits.ANSELB2 = 0; TRISBbits.TRISB2 = 1; SSP1DATPPS = 0x0A; /* RB2 → SDI1 */
    SSP1CLKPPS = 0x09;                                            /* RB1 → SCK1 */

    SSP1STAT = 0x40;                                             /* CKE=1, SMP=0 */
    SSP1CON1 = 0x21;                                             /* SSPEN=1, Fosc/16（约 4MHz），方式 0 */
    SSP1ADD  = 0x00;

    SRAM_CS_LOW();
    (void)spi_xfer(0x01, &r);                                    /* WRSR */
    (void)spi_xfer(0x40, &r);                                    /* 顺序模式 */
    SRAM_CS_HIGH();
}

static void sram_read(uint32_t addr, uint8_t *buf, uint16_t len)
{
    uint16_t i;

    SRAM_CS_LOW();
    (void)spi_xfer(0x03, &buf[0]);               /* READ */
    (void)spi_xfer((uint8_t)(addr >> 16), &buf[0]);
    (void)spi_xfer((uint8_t)(addr >> 8),  &buf[0]);
    (void)spi_xfer((uint8_t)addr,         &buf[0]);
    for (i = 0; i < len; i++) (void)spi_xfer(0xFF, &buf[i]);
    SRAM_CS_HIGH();
}

/* 进入流式写：片选拉低并发 WRITE + 24 位地址，之后逐字节续写 */
static void sram_stream_open(uint32_t addr)
{
    uint8_t r;

    SRAM_CS_LOW();
    (void)spi_xfer(0x02, &r);
    (void)spi_xfer((uint8_t)(addr >> 16), &r);
    (void)spi_xfer((uint8_t)(addr >> 8),  &r);
    (void)spi_xfer((uint8_t)addr,         &r);
}

/* 自检：写 16 字节再读回比对。返回 1 通过，0 不符，2 无器件 */
static uint8_t sram_test(void)
{
    static const uint8_t pat[16] = {
        0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0,
        0x0F, 0x1E, 0x2D, 0x3C, 0x4B, 0x5A, 0x69, 0x77
    };
    uint8_t rd[16];
    uint8_t i, all_ff = 1, all_00 = 1;

    sram_stream_open(0x000100ul);
    for (i = 0; i < 16u; i++) (void)spi_xfer(pat[i], &rd[0]);
    SRAM_CS_HIGH();

    memset(rd, 0, sizeof(rd));
    sram_read(0x000100ul, rd, 16u);

    for (i = 0; i < 16u; i++) {
        if (rd[i] != 0xFF) all_ff = 0;
        if (rd[i] != 0x00) all_00 = 0;
    }
    if (all_ff || all_00) return 2;

    for (i = 0; i < 16u; i++) {
        if (rd[i] != pat[i]) return 0;
    }
    return 1;
}

