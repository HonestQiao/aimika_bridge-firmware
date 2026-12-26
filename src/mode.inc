/* ============================================================================
 * mode.inc — 串口模式记忆（外部 24C128，0x50）
 * 上电读一次；按住 RA7 或 AN2 开机时显式改写并记住，不按键则沿用上次模式。
 * 外部 EEPROM 不受 ICSP 烧录影响，故模式可跨重启与烧录保持。
 * ==========================================================================*/
#define MODE_EEP_ADDR  0x50u
#define MODE_EEP_OFF   0x00F0u
#define MODE_MAGIC_H   0xA5u
#define MODE_MAGIC_L   0x5Au

/* 读回有效返回 1，并把模式写入 *mode；未焊/损坏返回 0 */
static uint8_t mode_load(uint8_t *mode)
{
    uint8_t w[2], r[4];

    w[0] = (uint8_t)(MODE_EEP_OFF >> 8);
    w[1] = (uint8_t)(MODE_EEP_OFF & 0xFFu);
    if (i2c_xfer(MODE_EEP_ADDR, w, 2u, r, 4u) != 1u) return 0u;
    if (r[0] != MODE_MAGIC_H || r[1] != MODE_MAGIC_L) return 0u;
    if (r[2] > 1u) return 0u;
    if (r[3] != (uint8_t)(MODE_MAGIC_H ^ MODE_MAGIC_L ^ r[2])) return 0u;
    *mode = r[2];
    return 1u;
}

static void mode_save(uint8_t mode)
{
    uint8_t w[6];

    w[0] = (uint8_t)(MODE_EEP_OFF >> 8);
    w[1] = (uint8_t)(MODE_EEP_OFF & 0xFFu);
    w[2] = MODE_MAGIC_H;
    w[3] = MODE_MAGIC_L;
    w[4] = mode;
    w[5] = (uint8_t)(MODE_MAGIC_H ^ MODE_MAGIC_L ^ mode);
    (void)i2c_xfer(MODE_EEP_ADDR, w, 6u, (uint8_t *)0, 0u);
    __delay_ms(6u);                      /* 24C128 写周期 */
}
