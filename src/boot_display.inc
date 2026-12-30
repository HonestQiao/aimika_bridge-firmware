/* ============================================================================
 * boot_display.inc — 启动画面与主界面逐页绘制（128x64 蓝光 OLED，1-bit）
 * 复用全局 pay_buf 逐页渲染，不额外占用 1KB RAM；字模与模拟图逐像素一致。
 * ==========================================================================*/
static const uint8_t font5x7[95][5] = {
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x08,0x08,0x08,0x08,0x08u,
    0x00,0x60,0x60,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x3E,0x51,0x49,0x45,0x3Eu,
    0x00,0x42,0x7F,0x40,0x00u,
    0x42,0x61,0x51,0x49,0x46u,
    0x21,0x41,0x45,0x4B,0x31u,
    0x18,0x14,0x12,0x7F,0x10u,
    0x27,0x45,0x45,0x45,0x39u,
    0x3C,0x4A,0x49,0x49,0x30u,
    0x01,0x71,0x09,0x05,0x03u,
    0x36,0x49,0x49,0x49,0x36u,
    0x06,0x49,0x49,0x29,0x1Eu,
    0x00,0x36,0x36,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x08,0x14,0x22,0x41u,  /* < = LEFT arrow */
    0x00,0x00,0x00,0x00,0x00u,
    0x41,0x22,0x14,0x08,0x00u,  /* > = RIGHT arrow */
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x7E,0x11,0x11,0x11,0x7Eu,
    0x7F,0x49,0x49,0x49,0x36u,
    0x3E,0x41,0x41,0x41,0x22u,
    0x7F,0x41,0x41,0x22,0x1Cu,
    0x7F,0x49,0x49,0x49,0x41u,
    0x7F,0x09,0x09,0x09,0x01u,
    0x3E,0x41,0x49,0x49,0x7Au,
    0x7F,0x08,0x08,0x08,0x7Fu,
    0x00,0x41,0x7F,0x41,0x00u,
    0x20,0x40,0x41,0x3F,0x01u,
    0x7F,0x08,0x14,0x22,0x41u,
    0x7F,0x40,0x40,0x40,0x40u,
    0x7F,0x02,0x0C,0x02,0x7Fu,
    0x7F,0x04,0x08,0x10,0x7Fu,
    0x3E,0x41,0x41,0x41,0x3Eu,
    0x7F,0x09,0x09,0x09,0x06u,
    0x3E,0x41,0x51,0x21,0x5Eu,
    0x7F,0x09,0x19,0x29,0x46u,
    0x46,0x49,0x49,0x49,0x31u,
    0x01,0x01,0x7F,0x01,0x01u,
    0x3F,0x40,0x40,0x40,0x3Fu,
    0x1F,0x20,0x40,0x20,0x1Fu,
    0x3F,0x40,0x38,0x40,0x3Fu,
    0x63,0x14,0x08,0x14,0x63u,
    0x07,0x08,0x70,0x08,0x07u,
    0x61,0x51,0x49,0x45,0x43u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x04,0x06,0x7F,0x06,0x04u,  /* ^ = UP arrow */
    0x40,0x40,0x40,0x40,0x40u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x10,0x30,0x7F,0x30,0x10u,  /* v = DOWN arrow (mirror of ^) */
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
    0x00,0x00,0x00,0x00,0x00u,
};
static const uint8_t ui_icon12[12][2] = {
    0xDBu, 0x00u,
    0xC2u, 0x40u,
    0x28u, 0x20u,
    0x12u, 0x80u,
    0xA0u, 0x10u,
    0x02u, 0xF0u,
    0xD6u, 0xF0u,
    0x80u, 0x10u,
    0x16u, 0x80u,
    0x46u, 0x20u,
    0x26u, 0x40u,
    0x0Fu, 0x00u,
};

static const uint8_t ui_icon32[32][4] = {
    0x00u, 0x01u, 0xF0u, 0x00u,
    0x7Cu, 0x71u, 0xFEu, 0x00u,
    0x7Cu, 0x70u, 0x0Fu, 0x80u,
    0x7Cu, 0x70u, 0x71u, 0xC0u,
    0x7Cu, 0x00u, 0x70u, 0xE0u,
    0x7Cu, 0x0Cu, 0x70u, 0x70u,
    0x02u, 0x0Cu, 0x70u, 0x38u,
    0x01u, 0xE0u, 0x00u, 0x1Cu,
    0x01u, 0xE0u, 0x77u, 0x0Cu,
    0x71u, 0xE0u, 0x77u, 0x06u,
    0x71u, 0xE0u, 0x77u, 0x06u,
    0x70u, 0x00u, 0x00u, 0x06u,
    0x06u, 0x00u, 0x77u, 0x7Bu,
    0x06u, 0x18u, 0x77u, 0x7Bu,
    0x00u, 0x18u, 0x77u, 0x7Bu,
    0xC0u, 0x00u, 0x00u, 0x03u,
    0xC0u, 0x00u, 0x00u, 0x03u,
    0xDEu, 0xEEu, 0x77u, 0x7Bu,
    0xDEu, 0xEEu, 0x77u, 0x7Bu,
    0xDEu, 0xEEu, 0x77u, 0x7Bu,
    0x60u, 0x00u, 0x00u, 0x06u,
    0x60u, 0xEEu, 0x77u, 0x06u,
    0x60u, 0xEEu, 0x77u, 0x06u,
    0x30u, 0xEEu, 0x77u, 0x0Cu,
    0x38u, 0x00u, 0x00u, 0x1Cu,
    0x1Cu, 0x0Eu, 0x70u, 0x38u,
    0x0Eu, 0x0Eu, 0x70u, 0x70u,
    0x07u, 0x0Eu, 0x70u, 0xE0u,
    0x03u, 0x8Eu, 0x71u, 0xC0u,
    0x01u, 0xF0u, 0x0Fu, 0x80u,
    0x00u, 0x7Fu, 0xFEu, 0x00u,
    0x00u, 0x0Fu, 0xF0u, 0x00u,
};

static const uint8_t ui_cn16[4][16][2] = {
    /* 威 */
    {
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0xF0u,
    0x00u, 0xD0u,
    0x3Fu, 0xFCu,
    0x20u, 0xC0u,
    0x3Fu, 0xD8u,
    0x3Fu, 0xD8u,
    0x2Cu, 0x50u,
    0x3Fu, 0x70u,
    0x29u, 0x70u,
    0x6Fu, 0x60u,
    0x66u, 0x64u,
    0x6Fu, 0xFCu,
    0xD8u, 0x98u,
    },
    /* 芯 */
    {
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x0Cu, 0x60u,
    0x0Cu, 0x60u,
    0x7Fu, 0xFCu,
    0x0Cu, 0x60u,
    0x0Fu, 0x40u,
    0x01u, 0x00u,
    0x2Du, 0x90u,
    0x2Cu, 0x98u,
    0x6Cu, 0x88u,
    0x6Cu, 0x2Cu,
    0x4Cu, 0x6Cu,
    0x0Cu, 0x60u,
    0x0Fu, 0xE0u,
    },
    /* 米 */
    {
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x01u, 0x00u,
    0x31u, 0x18u,
    0x19u, 0x30u,
    0x19u, 0x60u,
    0x09u, 0x00u,
    0x7Fu, 0xF8u,
    0x7Fu, 0xF8u,
    0x07u, 0x80u,
    0x0Fu, 0xC0u,
    0x1Du, 0x70u,
    0x31u, 0x38u,
    0x61u, 0x0Cu,
    0x41u, 0x00u,
    },
    /* 卡 */
    {
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x03u, 0x00u,
    0x03u, 0x00u,
    0x03u, 0xF8u,
    0x03u, 0x00u,
    0x03u, 0x00u,
    0x7Fu, 0xFCu,
    0x7Fu, 0xFCu,
    0x03u, 0x00u,
    0x03u, 0xC0u,
    0x03u, 0x70u,
    0x03u, 0x38u,
    0x03u, 0x00u,
    0x03u, 0x00u,
    },
};

static const uint8_t ui_ai16[2][16][2] = {
    /* A */
    {
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x0Eu, 0x00u,
    0x1Eu, 0x00u,
    0x1Bu, 0x00u,
    0x3Bu, 0x00u,
    0x33u, 0x80u,
    0x33u, 0x80u,
    0x7Fu, 0x80u,
    0x61u, 0xC0u,
    0x60u, 0xC0u,
    0xC0u, 0xC0u,
    0x00u, 0x00u,
    },
    /* I */
    {
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x00u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x60u, 0x00u,
    0x00u, 0x00u,
    },
};

static const char ui_f4_chars[] = " -ACDEKLNOPRTUXY367";
static const uint8_t ui_f4[][4] = {
    0x00u, 0x00u, 0x00u, 0x00u, /*   */
    0x08u, 0x08u, 0x08u, 0x08u, /* - */
    0x7Eu, 0x11u, 0x11u, 0x7Eu, /* A */
    0x3Eu, 0x41u, 0x41u, 0x22u, /* C */
    0x7Fu, 0x41u, 0x22u, 0x1Cu, /* D */
    0x7Fu, 0x49u, 0x49u, 0x49u, /* E */
    0x7Fu, 0x14u, 0x22u, 0x41u, /* K */
    0x7Fu, 0x40u, 0x40u, 0x40u, /* L */
    0x7Fu, 0x04u, 0x10u, 0x7Fu, /* N */
    0x3Eu, 0x41u, 0x41u, 0x3Eu, /* O */
    0x7Fu, 0x09u, 0x09u, 0x06u, /* P */
    0x7Fu, 0x19u, 0x29u, 0x46u, /* R */
    0x01u, 0x7Fu, 0x01u, 0x01u, /* T */
    0x3Fu, 0x40u, 0x40u, 0x3Fu, /* U */
    0x63u, 0x14u, 0x14u, 0x63u, /* X */
    0x07u, 0x70u, 0x08u, 0x07u, /* Y */
    0x21u, 0x45u, 0x4Bu, 0x31u, /* 3 */
    0x3Cu, 0x4Au, 0x49u, 0x49u, /* 6 */
    0x71u, 0x09u, 0x05u, 0x03u, /* 7 */
};

static const char ui_f3_chars[] = "0123456789.EKYBL-";
static const uint8_t ui_f3[][5] = {
    0x07u, 0x05u, 0x05u, 0x05u, 0x07u, /* 0 */
    0x02u, 0x06u, 0x02u, 0x02u, 0x07u, /* 1 */
    0x07u, 0x01u, 0x07u, 0x04u, 0x07u, /* 2 */
    0x07u, 0x01u, 0x07u, 0x01u, 0x07u, /* 3 */
    0x05u, 0x05u, 0x07u, 0x01u, 0x01u, /* 4 */
    0x07u, 0x04u, 0x07u, 0x01u, 0x07u, /* 5 */
    0x07u, 0x04u, 0x07u, 0x05u, 0x07u, /* 6 */
    0x07u, 0x01u, 0x02u, 0x02u, 0x02u, /* 7 */
    0x07u, 0x05u, 0x07u, 0x05u, 0x07u, /* 8 */
    0x07u, 0x05u, 0x07u, 0x01u, 0x07u, /* 9 */
    0x00u, 0x00u, 0x00u, 0x00u, 0x02u, /* . */
    0x07u, 0x04u, 0x06u, 0x04u, 0x07u, /* E */
    0x05u, 0x05u, 0x06u, 0x05u, 0x05u, /* K */
    0x05u, 0x05u, 0x02u, 0x02u, 0x02u, /* Y */
    0x06u, 0x05u, 0x06u, 0x05u, 0x06u, /* B */
    0x04u, 0x04u, 0x04u, 0x04u, 0x07u, /* L */
    0x00u, 0x00u, 0x07u, 0x00u, 0x00u, /* - */
};

static const uint8_t ui_pct5[5] = { 0x19u, 0x1Au, 0x04u, 0x0Bu, 0x13u };
static const uint8_t ui_paren_l[15] = { 0x06u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x04u,0x06u };
static const uint8_t ui_paren_r[15] = { 0x03u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x01u,0x03u };
static const uint8_t ui_arr_l[5] = { 0x01u,0x02u,0x04u,0x02u,0x01u };
static const uint8_t ui_arr_r[5] = { 0x04u,0x02u,0x01u,0x02u,0x04u };
static const uint8_t ui_dot_hollow[8] = { 0x3Cu,0x66u,0xC3u,0x81u,0x81u,0xC3u,0x66u,0x3Cu };
static const uint8_t ui_dot_filled[8] = { 0x3Cu,0x7Eu,0xFFu,0xFFu,0xFFu,0xFFu,0x7Eu,0x3Cu };
/* ============================================================================
 * UI 状态：由 ui.inc 更新，本文件只负责按页绘制
 * ==========================================================================*/
static uint8_t  ui_splash_on;
static uint32_t ui_boot_ms;
static uint8_t  ui_key;             /* 0=无 1=L 2=U 3=R 4=OK 5=D 6=AN3 */
static uint8_t  ui_enc_on;          /* 1=显示 Encoder 旋转界面 */
static uint8_t  ui_enc_cw;          /* 1=顺时针(底部向左) 2=逆时针(底部向右) */
static uint8_t  ui_enc_pressed;     /* 编码器按压键状态 */
static uint8_t  ui_enc_l, ui_enc_r; /* 左/右数值（0-99） */
static uint8_t  ui_clock_on;        /* 1=醒目时钟（含秒） */
static uint8_t  ui_clk_h, ui_clk_m, ui_clk_s, ui_clk_mon, ui_clk_day;
static uint8_t  ui_batt_state;      /* 0=USB PWR 1=BAT 2=LOW */
static uint8_t  ui_batt_pct;
static uint8_t  ui_bl_boot;         /* 1=本次经引导块启动，0=独立启动 */

static uint8_t *ui_buf;
static uint8_t  ui_page;

/* 屏内绝对坐标画点；只写当前页 */
static void ui_px(uint8_t x, uint8_t y, uint8_t on)
{
    if (x >= 128u || y >= 64u || (uint8_t)(y >> 3) != ui_page) return;
    if (on) ui_buf[x] |= (uint8_t)(1u << (y & 7u));
    else    ui_buf[x] &= (uint8_t)~(1u << (y & 7u));
}

static void ui_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on, uint8_t fill)
{
    uint8_t xx, yy;
    for (yy = y; yy < (uint8_t)(y + h); yy++) {
        for (xx = x; xx < (uint8_t)(x + w); xx++) {
            if (fill || xx == x || xx == (uint8_t)(x + w - 1u) ||
                yy == y || yy == (uint8_t)(y + h - 1u)) {
                ui_px(xx, yy, on);
            }
        }
    }
}

static uint8_t ui_strlen(const char *s)
{
    uint8_t n = 0;
    while (*s && n < 250u) { n++; s++; }
    return n;
}

static uint8_t ui_idx(const char *tab, char ch)
{
    uint8_t i = 0;
    while (tab[i]) {
        if (tab[i] == ch) return i;
        i++;
    }
    return 0xFFu;
}

/* 5x7 ASCII（列字节，bit0=顶行），scale=1/2/3 */
static void ui_char5(uint8_t x, uint8_t y, char ch, uint8_t scale, uint8_t on)
{
    uint8_t idx = (uint8_t)((uint8_t)ch - 0x20u);
    uint8_t col, row, sy, sx;
    if (idx >= 95u) return;
    for (col = 0; col < 5u; col++) {
        uint8_t bits = font5x7[idx][col];
        for (row = 0; row < 7u; row++) {
            if (bits & (1u << row)) {
                for (sy = 0; sy < scale; sy++)
                    for (sx = 0; sx < scale; sx++)
                        ui_px((uint8_t)(x + col * scale + sx),
                              (uint8_t)(y + row * scale + sy), on);
            }
        }
    }
}

static void ui_text5(uint8_t x, uint8_t y, const char *s, uint8_t scale,
                     uint8_t on, uint8_t spacing)
{
    while (*s) {
        ui_char5(x, y, *s++, scale, on);
        x = (uint8_t)(x + (5u + spacing) * scale);
    }
}

/* 加粗 5x7（仅纵向扩 1 行，保持水平字距不变） */
static void ui_text5_bold(uint8_t x, uint8_t y, const char *s, uint8_t on)
{
    while (*s) {
        uint8_t idx = (uint8_t)((uint8_t)*s++ - 0x20u);
        if (idx < 95u) {
            uint8_t col, row;
            for (col = 0; col < 5u; col++) {
                uint8_t bits = font5x7[idx][col];
                for (row = 0; row < 7u; row++) {
                    if (bits & (1u << row)) {
                        ui_px((uint8_t)(x + col), (uint8_t)(y + row), on);
                        ui_px((uint8_t)(x + col), (uint8_t)(y + row + 1u), on);
                    }
                }
            }
        }
        x = (uint8_t)(x + 6u);
    }
}

/* 4x7 窄体（右卡片第一行、KEY 键名、ENCODER 标题） */
static uint8_t ui_w4(const char *s)
{
    return (uint8_t)(ui_strlen(s) * 5u - 1u);
}

static void ui_text4(uint8_t x, uint8_t y, const char *s, uint8_t on, uint8_t spacing)
{
    while (*s) {
        uint8_t i = ui_idx(ui_f4_chars, *s++);
        if (i != 0xFFu) {
            uint8_t col, row;
            for (col = 0; col < 4u; col++) {
                uint8_t bits = ui_f4[i][col];
                for (row = 0; row < 7u; row++)
                    if (bits & (1u << row)) ui_px((uint8_t)(x + col), (uint8_t)(y + row), on);
            }
        }
        x = (uint8_t)(x + 4u + spacing);
    }
}

/* 3x5 小号（行优先，MSB 左）：版本号、KEY 标题 */
static uint8_t ui_w3(const char *s)
{
    return (uint8_t)(ui_strlen(s) * 4u - 1u);
}

static void ui_text3(uint8_t x, uint8_t y, const char *s, uint8_t on, uint8_t spacing)
{
    while (*s) {
        uint8_t i = ui_idx(ui_f3_chars, *s++);
        if (i != 0xFFu) {
            uint8_t row, col;
            for (row = 0; row < 5u; row++) {
                uint8_t bits = ui_f3[i][row];
                for (col = 0; col < 3u; col++)
                    if (bits & (1u << (2u - col)))
                        ui_px((uint8_t)(x + col), (uint8_t)(y + row), on);
            }
        }
        x = (uint8_t)(x + 3u + spacing);
    }
}

/* 任意行优先位图 */
static void ui_glyph(uint8_t x, uint8_t y, const uint8_t *rows,
                     uint8_t n, uint8_t h, uint8_t on)
{
    uint8_t r, col;
    for (r = 0; r < h; r++) {
        uint8_t bits = rows[r];
        for (col = 0; col < n; col++)
            if (bits & (1u << (n - 1u - col)))
                ui_px((uint8_t)(x + col), (uint8_t)(y + r), on);
    }
}

/* 5x7 常规字符 + 5x5 小号百分号（底对齐 y+2） */
static void ui_batt_text(uint8_t x, uint8_t y, const char *s)
{
    while (*s) {
        if (*s == '%') {
            ui_glyph(x, (uint8_t)(y + 2u), ui_pct5, 5u, 5u, 1u);
        } else {
            ui_char5(x, y, *s, 1u, 1u);
        }
        x = (uint8_t)(x + 6u);
        s++;
    }
}

static void ui_icon(uint8_t size, uint8_t x, uint8_t y, uint8_t on)
{
    uint8_t r, k, col;
    if (size == 32u) {
        for (r = 0; r < 32u; r++) {
            for (k = 0; k < 4u; k++) {
                uint8_t bits = ui_icon32[r][k];
                for (col = 0; col < 8u; col++)
                    if (bits & (1u << (7u - col)))
                        ui_px((uint8_t)(x + k * 8u + col), (uint8_t)(y + r), on);
            }
        }
    } else {
        for (r = 0; r < 12u; r++) {
            for (k = 0; k < 2u; k++) {
                uint8_t bits = ui_icon12[r][k];
                for (col = 0; col < 8u; col++)
                    if (bits & (1u << (7u - col)))
                        ui_px((uint8_t)(x + k * 8u + col), (uint8_t)(y + r), on);
            }
        }
    }
}

/* 16x16 字形（每行两字节，MSB 左） */
static void ui_glyph16(uint8_t x, uint8_t y, const uint8_t (*g)[2], uint8_t on)
{
    uint8_t r, k, col;
    for (r = 0; r < 16u; r++) {
        for (k = 0; k < 2u; k++) {
            uint8_t bits = g[r][k];
            for (col = 0; col < 8u; col++)
                if (bits & (1u << (7u - col)))
                    ui_px((uint8_t)(x + k * 8u + col), (uint8_t)(y + r), on);
        }
    }
}

/* ---------------- 启动画面：左官方 LOGO + 右上下分区 ---------------- */
static void ui_render_splash_page(uint8_t page)
{
    uint8_t i;
    ui_page = page;
    for (i = 0; i < 6u; i++) {
        ui_px((uint8_t)(2u + i), 2u, 1u);    ui_px(2u, (uint8_t)(2u + i), 1u);
        ui_px((uint8_t)(125u - i), 2u, 1u);  ui_px(125u, (uint8_t)(2u + i), 1u);
        ui_px((uint8_t)(2u + i), 61u, 1u);   ui_px(2u, (uint8_t)(61u - i), 1u);
        ui_px((uint8_t)(125u - i), 61u, 1u); ui_px(125u, (uint8_t)(61u - i), 1u);
    }
    ui_icon(32u, 8u, 16u, 1u);
    for (i = 0; i < 24u; i++) ui_px((uint8_t)(48u + i * 3u), 31u, 1u);
    ui_glyph16(58u, 7u, ui_cn16[0], 1u);
    ui_glyph16(76u, 7u, ui_cn16[1], 1u);
    ui_glyph16(94u, 7u, ui_cn16[2], 1u);
    ui_glyph16(56u, 40u, ui_ai16[0], 1u);
    ui_glyph16(70u, 40u, ui_ai16[1], 1u);
    ui_glyph16(77u, 40u, ui_cn16[2], 1u);
    ui_glyph16(95u, 40u, ui_cn16[3], 1u);
}

/* ---------------- KEY 按键覆盖：KEY / L U R / OK D AN3 ---------------- */
static void ui_draw_key_badge(void)
{
    static const char *const names[6] = { "L", "U", "R", "OK", "D", "AN3" };
    static const uint8_t kx[6] = { 5u, 23u, 40u, 5u, 23u, 40u };
    static const uint8_t kw[6] = { 17u, 16u, 16u, 17u, 16u, 16u };
    static const uint8_t ky[6] = { 27u, 27u, 27u, 36u, 36u, 36u };
    uint8_t i, hit;

    ui_rect(3u, 17u, 56u, 29u, 1u, 0u);
    ui_rect(4u, 18u, 54u, 27u, 1u, 1u);
    ui_text3((uint8_t)(4u + (54u - ui_w3("KEY")) / 2u), 19u, "KEY", 0u, 1u);
    for (i = 0; i < 6u; i++) {
        hit = (ui_key == (uint8_t)(i + 1u)) ? 1u : 0u;
        ui_rect(kx[i], ky[i], kw[i], 8u, 0u, hit);
        ui_text4((uint8_t)(kx[i] + (kw[i] - ui_w4(names[i])) / 2u),
                 ky[i], names[i], hit ? 1u : 0u, 1u);
    }
}

/* ---------------- Encoder 旋转覆盖：ENCODER / 数值(按键)数值 ---------------- */
static void ui_draw_enc_badge(void)
{
    uint8_t lhit = (ui_enc_cw == 1u) ? 1u : 0u;
    uint8_t x, v;

    ui_rect(3u, 17u, 56u, 29u, 1u, 0u);
    ui_rect(4u, 18u, 54u, 27u, 1u, 1u);
    ui_text4(14u, 19u, "ENCODER", 0u, 1u);

    v = ui_enc_l;
    ui_char5(5u, 29u, (char)('0' + (v / 10u)), 1u, 0u);
    ui_char5(11u, 29u, (char)('0' + (v % 10u)), 1u, 0u);
    v = ui_enc_r;
    ui_char5(40u, 29u, (char)('0' + (v / 10u)), 1u, 0u);
    ui_char5(46u, 29u, (char)('0' + (v % 10u)), 1u, 0u);

    ui_glyph(18u, 27u, ui_paren_l, 3u, 15u, 0u);
    ui_glyph(35u, 27u, ui_paren_r, 3u, 15u, 0u);
    ui_glyph(24u, 29u, ui_enc_pressed ? ui_dot_filled : ui_dot_hollow, 8u, 8u, 0u);

    if (lhit) {
        ui_rect(17u, 36u, 5u, 7u, 0u, 1u);
        ui_glyph(18u, 37u, ui_arr_l, 3u, 5u, 1u);
        for (x = 5u; x < 16u; x++) ui_px(x, 37u, 0u);
    } else {
        ui_rect(34u, 36u, 5u, 7u, 0u, 1u);
        ui_glyph(35u, 37u, ui_arr_r, 3u, 5u, 1u);
        for (x = 40u; x < 51u; x++) ui_px(x, 37u, 0u);
    }
}

/* 检测本次启动是否经过引导块：CN2710 复位向量固定 0x0000，引导块存在时
 * 必然先运行 bootloader 再跳转 0x0800；其 vectors.s 在 0x0008 写入
 * GOTO 0x0808（字节 04 EF 04 F0），而 -mcodeoffset=0x800 编译的应用
 * 在 0x0000-0x07FF 为空白。故用表读比对这 4 字节即可，无需改动引导块。
 * 注意：4 字节比对必须整段写在汇编里——若让 C 代码读 TABLAT 与内联 TBLRD
 * 混用，XC8 跟踪不到 asm 对 TABLAT 的副作用，会把比较生成成恒相等
 * （XORWF TABLAT,W 时 W 刚被 TABLAT 覆盖），结果任何启动都显示 BL。 */
static void ui_detect_bootloader(void)
{
    uint8_t gie = INTCONbits.GIE;
    uint8_t su, sh, sl;

    INTCONbits.GIE = 0u;
    su = TBLPTRU;
    sh = TBLPTRH;
    sl = TBLPTRL;
    TBLPTRU = 0u;
    TBLPTRH = 0u;
    TBLPTRL = 0x08u;

    /* 用 LFSR0 指向变量再经 INDF0 写结果：变量可能被分配到任意数据 bank，
     * 直接写符号会因访问区/BSR 固定而链接失败 */
    asm("LFSR 0, _ui_bl_boot");
    asm("MOVLW 0x01");
    asm("MOVWF INDF0");
    asm("MOVLW 0x04");
    asm("TBLRD*+");
    asm("XORWF TABLAT,W");
    asm("BNZ ui_bl_nope");
    asm("MOVLW 0xEF");
    asm("TBLRD*+");
    asm("XORWF TABLAT,W");
    asm("BNZ ui_bl_nope");
    asm("MOVLW 0x04");
    asm("TBLRD*+");
    asm("XORWF TABLAT,W");
    asm("BNZ ui_bl_nope");
    asm("MOVLW 0xF0");
    asm("TBLRD*+");
    asm("XORWF TABLAT,W");
    asm("BZ ui_bl_done");
    asm("ui_bl_nope:");
    asm("CLRF INDF0");
    asm("ui_bl_done:");

    /* 保存并恢复 TBLPTR：避免打断编译器对常量表的基址假设（smallconst） */
    TBLPTRU = su;
    TBLPTRH = sh;
    TBLPTRL = sl;

    INTCONbits.GIE = gie;
}

/* ---------------- 主界面：顶栏 / 左徽章 / 右信息 / 底栏 ---------------- */
static void ui_render_main_page(uint8_t page)
{
    uint8_t j6 = (uart_mode == UART_MODE_J6) ? 1u : 0u;
    uint8_t tw, vw, pct, blen;
    char t[12];

    ui_page = page;
    ui_rect(0u, 0u, 128u, 64u, 1u, 0u);
    ui_rect(1u, 1u, 126u, 13u, 1u, 1u);
    ui_icon(12u, 2u, 2u, 0u);
    ui_text5_bold(16u, 4u, "AIMIKA_BRIDGE", 0u);
    /* 仅经引导块启动时显示 BL；直接启动（SNAP 版）此处留空 */
    if (ui_bl_boot) ui_text3(94u, 2u, "BL", 0u, 1u);
    vw = (uint8_t)(ui_strlen(FW_VERSION) * 4u - 1u);
    ui_text3((uint8_t)(125u - vw), 5u, FW_VERSION, 0u, 1u);

    /* 左卡片：模式徽章 / KEY 覆盖 / Encoder 覆盖 */
    if (ui_key) {
        ui_draw_key_badge();
    } else if (ui_enc_on) {
        ui_draw_enc_badge();
    } else {
        const char *label = j6 ? "J6" : "USB";
        tw = (uint8_t)(ui_strlen(label) * 18u - 3u);
        ui_rect(3u, 17u, 56u, 29u, 1u, 0u);
        ui_rect(4u, 18u, 54u, 27u, 1u, 1u);
        ui_text5((uint8_t)(4u + (54u - tw) / 2u), 21u, label, 3u, 0u, 1u);
    }

    /* 右卡片：连接信息+波特率 / 醒目时钟含秒 */
    ui_rect(61u, 17u, 64u, 29u, 1u, 0u);
    if (ui_clock_on) {
        t[0] = (char)('0' + (ui_clk_h / 10u));
        t[1] = (char)('0' + (ui_clk_h % 10u));
        t[2] = ':';
        t[3] = (char)('0' + (ui_clk_m / 10u));
        t[4] = (char)('0' + (ui_clk_m % 10u));
        t[5] = '\0';
        ui_text5(64u, 20u, t, 2u, 1u, 1u);
        t[0] = (char)('0' + (ui_clk_mon / 10u));
        t[1] = (char)('0' + (ui_clk_mon % 10u));
        t[2] = '-';
        t[3] = (char)('0' + (ui_clk_day / 10u));
        t[4] = (char)('0' + (ui_clk_day % 10u));
        t[5] = '\0';
        ui_text5(63u, 36u, t, 1u, 1u, 1u);
        ui_rect(96u, 35u, 26u, 9u, 1u, 1u);
        t[0] = (char)('0' + (ui_clk_s / 10u));
        t[1] = (char)('0' + (ui_clk_s % 10u));
        t[2] = '\0';
        ui_text5(103u, 36u, t, 1u, 0u, 1u);
    } else {
        ui_text4(65u, 20u, j6 ? "TX-C6 RX-C7" : "TYPE-C", 1u, 1u);
        ui_text5(65u, 35u, "115200", 1u, 1u, 1u);
        ui_text5(105u, 35u, "BPS", 1u, 1u, 1u);
    }

    /* 底栏：SW2 方向 + 电池状态（右半区居中） */
    ui_rect(3u, 49u, 122u, 12u, 1u, 0u);
    for (tw = 50u; tw < 60u; tw++) ui_px(69u, tw, 1u);
    ui_text5(7u, 52u, j6 ? "SW2 v ENC" : "SW2 ^ UART", 1u, 1u, 1u);
    if (ui_batt_state == 0u) {
        t[0] = 'U'; t[1] = 'S'; t[2] = 'B'; t[3] = ' ';
        t[4] = 'P'; t[5] = 'W'; t[6] = 'R'; t[7] = '\0';
    } else {
        pct = ui_batt_pct;
        if (pct > 99u) pct = 99u;
        t[0] = (ui_batt_state == 2u) ? 'L' : 'B';
        t[1] = (ui_batt_state == 2u) ? 'O' : 'A';
        t[2] = (ui_batt_state == 2u) ? 'W' : 'T';
        t[3] = ' ';
        t[4] = (char)('0' + (pct / 10u));
        t[5] = (char)('0' + (pct % 10u));
        t[6] = '%';
        t[7] = '\0';
    }
    blen = ui_strlen(t);
    ui_batt_text((uint8_t)(70u + (56u - blen * 6u) / 2u), 52u, t);
}

/* 整屏渲染（启动 2 秒期间或首次载入）：沿用 pay_buf，不占栈 */
static void boot_show_page(uint8_t page)
{
    memset(pay_buf, 0, sizeof(pay_buf));
    ui_buf = pay_buf;
    if (ui_splash_on) ui_render_splash_page(page);
    else              ui_render_main_page(page);
    (void)oled_page(page, pay_buf);
}

static void boot_show_status(void)
{
    uint8_t p;
    for (p = 0; p < 8u; p++) boot_show_page(p);
}
