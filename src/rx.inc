/* ============================================================================
 * rx.inc — 串口接收任务与错误重同步
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
static void rx_fault_begin(void)
{
    if (!rx_fault || rx_resync) return;
    rx_fault = 0;
    if (pay_kind != PAY_NONE) {
        payload_abort();
        rx_err_msg = "ERR 5 rx fault\r\n";
    } else {
        line_drop += line_len;
        line_len = 0;
        rx_err_msg = "ERR 7 rx fault\r\n";
    }
    rx_resync = 1;
}

/* 从环形缓冲取字节拼行，或喂给载荷 */
static void rx_task(void)
{
    uint8_t c;

    while (rx_tail != rx_head) {
        rx_fault_begin();
        if (rx_resync) {                       /* 重同步：还在路上的字节全部丢弃 */
            rx_tail = rx_head;
            return;
        }
        c = rx_buf[rx_tail];
        rx_tail = (uint8_t)((rx_tail + 1u) & RX_MASK);

        if (pay_kind != PAY_NONE) {
            payload_feed(c);
            continue;
        }

        if (c == '\n') {
            line[line_len] = 0;
            line_len = 0;
            handle_line(line);
        } else if (c != '\r') {
            if (line_len < (LINE_MAX - 1u)) {
                line[line_len] = (char)c;
                line_len++;
            } else {
                line_drop++;
            }
        }
    }
}

