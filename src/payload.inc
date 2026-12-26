/* ============================================================================
 * payload.inc — 载荷接收状态机
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 载荷 ======================= */
static void payload_abort(void)
{
    if (pay_kind == PAY_SRAM || pay_kind == PAY_FRAME || pay_kind == PAY_MELODY) SRAM_CS_HIGH();
    pay_kind = PAY_NONE;
    pay_drop++;
}

static void payload_feed(uint8_t c)
{
    uint8_t r;

    if (pay_kind == PAY_OLED) {
        pay_buf[pay_len] = c;
        pay_len++;
        if (pay_got == 0ul) pay_t0 = now_ms();
        pay_t1 = now_ms();
        pay_got++;
        if (pay_len >= 128u) {
            uint8_t st;
            pay_kind = PAY_NONE;                /* 先清状态，避免刷屏期间重入 */
            ui_host_until = now_ms() + UI_HOST_HOLD_MS;
            st = oled_page((uint8_t)pay_arg, pay_buf);
            if (st == 1u) out("OK\r\n");
            else { out("ERR 6 oled "); put_u32(st); nl(); }
        }
    } else {
        (void)spi_xfer(c, &r);
        if (pay_got == 0ul) pay_t0 = now_ms();
        pay_t1 = now_ms();
        pay_got++;
        pay_need--;
        if (pay_need == 0u) {
            uint8_t kind = pay_kind;

            SRAM_CS_HIGH();
            pay_kind = PAY_NONE;
            if (kind == PAY_FRAME) ui_host_until = now_ms() + UI_HOST_HOLD_MS;
            if (kind == PAY_FRAME) oled_flush_frame();
            else if (kind == PAY_MELODY) melody_start(pay_dev, (uint16_t)(pay_got >> 2));
            out("OK\r\n");
        }
    }
}

