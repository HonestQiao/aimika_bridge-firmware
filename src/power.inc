/* ============================================================================
 * power.inc — 供电状态监测与低电保护（不改硬件、协议仍为 1）
 *
 * 可读信号只有两路：
 *   1. 片内 ADC 内部基准 2.048V（ch62）反推 VDD：MCP1825 由 +VSYS 稳压 3.3V，
 *      作为电池末期欠压的兜底判据。
 *   2. PAC1954（0x10）VBUS2 来自 +5V_IN：外部供电约 4.75V；电池供电时经 X2 与
 *      U15 理想二极管呈电池电压（3.0–4.2V），可据此判供电来源并粗估电量。
 *      VSENSE1–4 真板恒 0，只读附带输出供取证，不参与保护判据。
 * U15 的 STAT2/PG 未接 MCU，充电中/充满只能看板载 LED2，固件不可读。
 * ==========================================================================*/
#define PWR_PAC_ADDR     0x10u
#define PWR_VDD_LOW_MV   3200u          /* VDD 低于此值且连续 3 秒判电池欠压 */
#define PWR_USB_MV       4450u          /* VBUS2 高于此值判外部供电（USB≈4.75V，电池≤4.2V） */
#define PWR_BAT_LOW_MV   3500u          /* 电池态 VBUS2 低于此值且连续 3 次判欠压 */
#define PWR_MAGIC        0x50575231ul   /* "PWR1" */

static __persistent uint32_t pwr_magic;
static __persistent uint8_t  pwr_low_cnt;
static uint32_t pwr_chk_last;
static uint32_t pwr_usb_last;
static uint8_t  pwr_low_streak;
static uint8_t  pwr_bat_low_streak;
static uint8_t  pwr_low_latched;
static uint8_t  pwr_usb_seen;
static uint8_t  pwr_oled_off;
static uint16_t pwr_vbus_cache;
static uint16_t pwr_bat_cache;
static uint8_t  pwr_pct_cache;

static void pwr_init(void)
{
    if (pwr_magic != PWR_MAGIC) {
        pwr_low_cnt = 0u;
        pwr_magic   = PWR_MAGIC;
    }
    pwr_chk_last  = now_ms();
    pwr_usb_last  = pwr_chk_last;
    pwr_low_streak = 0u;
    pwr_bat_low_streak = 0u;
    pwr_low_latched = 0u;
    pwr_usb_seen  = 1u;
    pwr_oled_off  = 0u;
    pwr_vbus_cache = 0u;
    pwr_bat_cache  = 0u;
    pwr_pct_cache  = 0u;
}

/* 4 次 ch62 取平均，返回 VDD 毫伏；读失败返回 0 */
static uint16_t pwr_vdd_mv(void)
{
    uint32_t sum = 0ul;
    uint8_t i, n = 0u;
    uint16_t code;

    for (i = 0u; i < 4u; i++) {
        code = adc_read(62u);
        if (code != 0u && code != 0xFFFFu) {
            sum += code;
            n++;
        }
    }
    if (n == 0u) return 0u;
    return (uint16_t)(2097152ul / (sum / n));   /* 1024 * 2048 mV = 2097152 */
}

static uint8_t pwr_i2c_reg(uint8_t reg, uint8_t *buf, uint8_t n)
{
    return (i2c_xfer(PWR_PAC_ADDR, &reg, 1u, buf, n) == 1u) ? 1u : 0u;
}

/* REFRESH_V = 0x1F 只刷新快照；0x00 = REFRESH 会清累加器，这里始终用 0x1F */
static uint8_t pwr_refresh(void)
{
    uint8_t c = 0x1Fu;
    return (i2c_xfer(PWR_PAC_ADDR, &c, 1u, (uint8_t *)0, 0u) == 1u) ? 1u : 0u;
}

static uint16_t pwr_u16(const uint8_t *b)
{
    return (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
}

static int32_t pwr_s16_uv(const uint8_t *b)
{
    uint16_t v = pwr_u16(b);
    int32_t sv = (v & 0x8000u) ? ((int32_t)v - 65536) : (int32_t)v;
    return (sv * 305l) / 100l;                  /* 3.05 µV/LSB → 整数 µV */
}

static uint16_t pwr_vbus_mv(const uint8_t *b)
{
    return (uint16_t)(((uint32_t)pwr_u16(b) * 32000ul) / 65536ul);
}

static void pwr_enter_low(void)
{
    if (pwr_low_latched) return;
    pwr_low_latched = 1u;
    if (pwr_low_cnt < 255u) pwr_low_cnt++;
    mel_active = 0u;
    motor_off();
    sp_stop(1u);
    sp_stop(2u);
    tone_until[1] = 0u;
    tone_until[2] = 0u;
    motor_until = 0u;
    oled_cmd(0xAEu);                            /* 关屏省电，保留显存 */
    pwr_oled_off = 1u;
}

/* 供本地界面读取的电源缓存：外部供电时电池电压不可见，报 0 */
static void pwr_cache(uint16_t v2)
{
    int32_t q;
    pwr_vbus_cache = v2;
    if (v2 >= PWR_USB_MV) {
        pwr_bat_cache = 0u;
        pwr_pct_cache = 0u;
    } else {
        pwr_bat_cache = v2;
        q = ((int32_t)v2 - 3300l) * 100l / 900l;
        pwr_pct_cache = (uint8_t)((q < 0l) ? 0u : ((q > 100l) ? 100u : (uint8_t)q));
    }
}

/* 主循环周期调用：1s 采 VDD，5s 采 VBUS2 判供电来源/电池电压 */
static void pwr_tick(void)
{
    uint32_t now = now_ms();
    uint16_t mv, v2;
    uint8_t b[2];

    if ((uint32_t)(now - pwr_usb_last) >= 5000u) {
        pwr_usb_last = now;
        if (pwr_refresh()) {
            __delay_ms(2u);                     /* 规格书：REFRESH 后 1ms 窗口内新命令会被 NACK */
            if (pwr_i2c_reg(0x08u, b, 2u)) {
                v2 = pwr_vbus_mv(b);
                pwr_usb_seen = (v2 >= PWR_USB_MV) ? 1u : 0u;
                pwr_cache(v2);
                if (pwr_usb_seen) {
                    pwr_bat_low_streak = 0u;
                    if (pwr_low_latched) {
                        pwr_low_latched = 0u;
                        pwr_low_streak  = 0u;
                        if (pwr_oled_off) {
                            oled_cmd(0xAFu);    /* 恢复外部供电后重新点亮 OLED */
                            pwr_oled_off = 0u;
                        }
                    }
                } else if (v2 < PWR_BAT_LOW_MV) {
                    if (++pwr_bat_low_streak >= 3u) pwr_enter_low();
                } else {
                    pwr_bat_low_streak = 0u;
                }
            }
        }
    }
    if ((uint32_t)(now - pwr_chk_last) < 1000u) return;
    pwr_chk_last = now;

    mv = pwr_vdd_mv();
    if (mv == 0u) return;
    if (mv < PWR_VDD_LOW_MV) {
        if (++pwr_low_streak >= 3u) pwr_enter_low();
    } else if (mv >= (PWR_VDD_LOW_MV + 100u)) {
        pwr_low_streak = 0u;
    }
}

static void pwr_put_i32(int32_t v)
{
    if (v < 0l) {
        out("-");
        put_u32((uint32_t)(-v));
    } else {
        put_u32((uint32_t)v);
    }
}

/* PWR [RAW]：电源状态快照；RAW 附带 PAC1954 配置与累加寄存器取证 */
static void pwr_report(uint8_t raw)
{
    uint16_t vdd = pwr_vdd_mv();
    uint8_t b[8], c[4];
    uint16_t v1, v2, bat;
    uint8_t pct;
    int32_t s1, s2, q;

    if (!pwr_refresh()) {
        out("ERR 3 pac refresh\r\n");
        return;
    }
    __delay_ms(2u);                             /* 规格书：REFRESH 后 1ms 窗口内新命令会被 NACK */
    if (!pwr_i2c_reg(0x07u, b, 8u)) {
        out("ERR 3 pac vbus\r\n");
        return;
    }
    v1 = pwr_vbus_mv(b);
    v2 = pwr_vbus_mv(b + 2);
    pwr_usb_seen = (v2 >= PWR_USB_MV) ? 1u : 0u;
    pwr_cache(v2);

    if (!pwr_i2c_reg(0x0Bu, b, 8u)) {
        out("ERR 3 pac sense\r\n");
        return;
    }
    s1 = pwr_s16_uv(b);
    s2 = pwr_s16_uv(b + 2);

    /* 电池态下 VBUS2 即电池电压；外部供电时电池电压不可见，报 0 */
    bat = (v2 >= PWR_USB_MV) ? 0u : v2;
    q = ((int32_t)bat - 3300l) * 100l / 900l;   /* 3.3V→0%，4.2V→100%，粗估 */
    pct = (bat == 0u) ? 0u
        : (uint8_t)((q < 0l) ? 0u : ((q > 100l) ? 100u : (uint8_t)q));

    out("OK vdd="); put_u32(vdd);
    out(" vbus1="); put_u32(v1);
    out(" vbus2="); put_u32(v2);
    out(" sense1="); pwr_put_i32(s1);
    out(" sense2="); pwr_put_i32(s2);
    out(" src="); out((v2 >= PWR_USB_MV) ? "USB" : "BAT");
    out(" bat="); put_u32(bat);
    out(" pct="); put_u32(pct);
    out(" low="); put_u32(pwr_low_latched ? 1ul : 0ul);
    out(" lowcnt="); put_u32(pwr_low_cnt);

    if (raw) {
        uint8_t r[8];
        out(" RAW pid=");
        if (pwr_i2c_reg(0xFDu, r, 3u)) {
            put_x2(r[0]); put_x2(r[1]); put_x2(r[2]);
        } else out("------");
        out(" ctrl=");
        if (pwr_i2c_reg(0x01u, r, 2u)) { put_x2(r[0]); put_x2(r[1]); } else out("----");
        out(" act=");
        if (pwr_i2c_reg(0x21u, r, 2u)) { put_x2(r[0]); put_x2(r[1]); } else out("----");
        out(" lat=");
        if (pwr_i2c_reg(0x23u, r, 2u)) { put_x2(r[0]); put_x2(r[1]); } else out("----");
        out(" fsr=");
        if (pwr_i2c_reg(0x1Du, r, 2u)) { put_x2(r[0]); put_x2(r[1]); } else out("----");
        out(" fsr_act=");
        if (pwr_i2c_reg(0x22u, r, 2u)) { put_x2(r[0]); put_x2(r[1]); } else out("----");
        out(" acccfg=");
        if (pwr_i2c_reg(0x25u, r, 1u)) put_x2(r[0]); else out("--");
        out(" acccnt=");
        if (pwr_i2c_reg(0x02u, c, 4u)) {
            put_x2(c[0]); put_x2(c[1]); put_x2(c[2]); put_x2(c[3]);
        } else out("--------");
        if (pwr_i2c_reg(0x13u, b, 8u)) {
            out(" savg=");
            put_x2(b[0]); put_x2(b[1]); put_x2(b[2]); put_x2(b[3]);
        }
        if (pwr_i2c_reg(0x17u, r, 4u)) {
            out(" vpow1=");
            put_x2(r[0]); put_x2(r[1]); put_x2(r[2]); put_x2(r[3]);
        }
        if (pwr_i2c_reg(0x18u, r, 4u)) {
            out(" vpow2=");
            put_x2(r[0]); put_x2(r[1]); put_x2(r[2]); put_x2(r[3]);
        }
    }
    nl();
}
