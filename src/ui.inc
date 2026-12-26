/* ============================================================================
 * ui.inc — 无串口通信时的板上本地界面状态机
 *
 * 显示优先级：上位机 OLED 控制 > Encoder/KEY 覆盖 > 电池/时钟动态 > 静态主界面
 * 仅在 pay_kind == PAY_NONE 且与上位机无串口往来时刷新，不干扰桥接协议。
 * ==========================================================================*/
#define UI_RTC_ADDR      0x6Fu
#define UI_SPLASH_MS     2000ul
#define UI_IDLE_CLK_MS   30000ul
#define UI_KEY_HOLD_MS   400ul
#define UI_ENC_HOLD_MS   600ul
#define UI_HOST_HOLD_MS  3000ul

static uint32_t ui_host_until;
static uint32_t ui_key_off_ms;
static uint32_t ui_enc_off_ms;
static int32_t  ui_enc_last;
static uint8_t  ui_last_key, ui_last_enc, ui_last_cw, ui_last_press;
static uint8_t  ui_last_el, ui_last_er;
static uint8_t  ui_last_batt, ui_last_pct, ui_last_clock, ui_last_sec;
static uint8_t  ui_pages;           /* 待刷页位图，分片输出 */

/* MCP79410 RTC：0x00 起 7 字节 BCD（秒/分/时/星期/日/月/年） */
static uint8_t ui_rtc_read(uint8_t *h, uint8_t *m, uint8_t *s,
                           uint8_t *mon, uint8_t *day)
{
    uint8_t reg = 0x00u, b[7], v;

    if (i2c_xfer(UI_RTC_ADDR, &reg, 1u, b, 7u) != 1u) return 0u;
    v = (uint8_t)(b[0] & 0x7Fu); *s = (uint8_t)((v >> 4) * 10u + (v & 0x0Fu));
    v = (uint8_t)(b[1] & 0x7Fu); *m = (uint8_t)((v >> 4) * 10u + (v & 0x0Fu));
    v = (uint8_t)(b[2] & 0x3Fu); *h = (uint8_t)((v >> 4) * 10u + (v & 0x0Fu));
    v = (uint8_t)(b[4] & 0x3Fu); *day = (uint8_t)((v >> 4) * 10u + (v & 0x0Fu));
    v = (uint8_t)(b[5] & 0x1Fu); *mon = (uint8_t)((v >> 4) * 10u + (v & 0x0Fu));
    if (*h > 23u || *m > 59u || *s > 59u || *mon == 0u || *mon > 12u) return 0u;
    return 1u;
}

static void ui_init(void)
{
    ui_splash_on   = 1u;
    ui_boot_ms     = now_ms();
    ui_key         = 0u;
    ui_enc_on      = 0u;
    ui_enc_cw      = 1u;
    ui_enc_pressed = 0u;
    ui_enc_l       = 0u;
    ui_enc_r       = 0u;
    ui_clock_on    = 0u;
    ui_batt_state  = 0u;
    ui_batt_pct    = 0u;
    ui_host_until  = 0u;
    ui_key_off_ms  = 0u;
    ui_enc_off_ms  = 0u;
    ui_enc_last    = encoder_count();
    ui_last_key    = 0u; ui_last_enc = 0u; ui_last_cw = 0u; ui_last_press = 0u;
    ui_last_el     = 0u; ui_last_er = 0u;
    ui_last_batt   = 0u; ui_last_pct = 0u; ui_last_clock = 0u; ui_last_sec = 0xFFu;
    ui_pages       = 0u;
    boot_show_status();
}

/* 每圈最多刷 2 页，避免集中 I2C 事务阻塞串口命令响应 */
static void ui_flush_pages(void)
{
    uint8_t p, n = 0u;
    for (p = 0u; p < 8u && n < 2u; p++) {
        if (ui_pages & (1u << p)) {
            ui_pages &= (uint8_t)~(1u << p);
            boot_show_page(p);
            n++;
        }
    }
}

/* 主循环周期调用：启动 2 秒后切主界面；空闲时刷新按键、编码器、电源、时钟 */
static void ui_tick(void)
{
    uint32_t now = now_ms();
    uint32_t idle;
    int32_t  dv, steps;
    uint8_t  k, i, key_idx, pressed, enc_active;
    uint8_t  batt, pct, clk_h, clk_m, clk_s, clk_mon, clk_day;
    uint8_t  content_changed;
    /* key_cur 位序 up,down,left,right,ok,an3 → KEY 面板索引 L,U,R,OK,D,AN3 */
    static const uint8_t ui_key_map[6] = { 2u, 5u, 1u, 3u, 4u, 6u };

    if (ui_splash_on) {
        if ((uint32_t)(now - ui_boot_ms) < UI_SPLASH_MS) return;
        ui_splash_on = 0u;
        ui_last_sec  = 0xFFu;
        ui_pages     = 0xFFu;           /* 切主界面：全屏分 4 圈刷出 */
    }

    /* 仅上位机 OLED 绘制命令让屏；普通串口通讯不影响本地界面刷新 */
    if (pay_kind != PAY_NONE || pwr_oled_off) return;
    idle = (uint32_t)(now - rx_last_ms());
    if (now < ui_host_until) return;

    k = key_cur;
    key_idx = 0u;
    for (i = 0u; i < 6u; i++) {
        if (k & (1u << i)) { key_idx = ui_key_map[i]; break; }
    }
    if (key_idx) {
        ui_key = key_idx;
        ui_key_off_ms = now;
    } else if (ui_key && (uint32_t)(now - ui_key_off_ms) >= UI_KEY_HOLD_MS) {
        ui_key = 0u;
    }

    /* J6 模式：RA7 为编码器按压键，旋转/按压进入 Encoder 界面 */
    if (uart_mode == UART_MODE_J6) {
        pressed = (k & 0x01u) ? 1u : 0u;
        dv = encoder_count() - ui_enc_last;
        enc_active = 0u;
        if (dv > 0l || dv < 0l) {
            ui_enc_last = encoder_count();
            ui_enc_cw = (dv > 0l) ? 1u : 2u;
            steps = (dv > 0l) ? dv : -dv;
            if (steps > 99l) steps = 99l;
            if (ui_enc_cw == 1u) {
                ui_enc_r = (uint8_t)((ui_enc_r + steps) % 100u);
            } else {
                ui_enc_l = (uint8_t)((ui_enc_l + steps) % 100u);
            }
            enc_active = 1u;
            ui_enc_off_ms = now;
        }
        if (pressed || enc_active) {
            ui_enc_on = 1u;
            ui_enc_pressed = pressed;
            ui_enc_off_ms = now;
            ui_key = 0u;
        } else if (ui_enc_on && (uint32_t)(now - ui_enc_off_ms) >= UI_ENC_HOLD_MS) {
            ui_enc_on = 0u;
        }
    } else {
        if (ui_enc_on) {
            ui_enc_on = 0u;
            ui_enc_pressed = 0u;
        }
        ui_enc_last = encoder_count();
    }

    batt = pwr_usb_seen ? 0u : (pwr_low_latched ? 2u : 1u);
    pct  = pwr_pct_cache;

    if (idle >= UI_IDLE_CLK_MS && ui_rtc_read(&clk_h, &clk_m, &clk_s, &clk_mon, &clk_day)) {
        ui_clock_on = 1u;
        ui_clk_h = clk_h; ui_clk_m = clk_m; ui_clk_s = clk_s;
        ui_clk_mon = clk_mon; ui_clk_day = clk_day;
    } else {
        ui_clock_on = 0u;
        clk_s = 0xFFu;
    }

    content_changed = (ui_key != ui_last_key) || (ui_enc_on != ui_last_enc) ||
                      (ui_enc_cw != ui_last_cw) || (ui_enc_pressed != ui_last_press) ||
                      (ui_enc_l != ui_last_el) || (ui_enc_r != ui_last_er) ||
                      (batt != ui_last_batt) || (pct != ui_last_pct) ||
                      (ui_clock_on != ui_last_clock);
    /* 队列里还有未刷完的脏页时也要继续分片刷出 */
    if (!content_changed && !ui_pages && !(ui_clock_on && clk_s != ui_last_sec)) return;

    /* 按变化区域标记脏页，顶栏不变无需重刷 */
    if (ui_key != ui_last_key || ui_enc_on != ui_last_enc || ui_enc_cw != ui_last_cw ||
        ui_enc_pressed != ui_last_press || ui_enc_l != ui_last_el || ui_enc_r != ui_last_er) {
        ui_pages |= 0x3Cu;              /* 左卡片 page 2..5 */
    }
    if (batt != ui_last_batt || pct != ui_last_pct) {
        ui_pages |= 0xC0u;              /* 底栏 page 6..7 */
    }
    if (ui_clock_on != ui_last_clock || (ui_clock_on && clk_s != ui_last_sec)) {
        ui_pages |= 0x3Cu;              /* 右卡片 page 2..5 */
    }
    ui_last_key = ui_key; ui_last_enc = ui_enc_on; ui_last_cw = ui_enc_cw;
    ui_last_press = ui_enc_pressed; ui_last_el = ui_enc_l; ui_last_er = ui_enc_r;
    ui_last_batt = batt; ui_last_pct = pct; ui_last_clock = ui_clock_on;
    ui_last_sec = clk_s;
    ui_flush_pages();
}
