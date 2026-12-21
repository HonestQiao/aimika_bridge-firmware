/* ============================================================================
 * util.inc — 字符串与数值解析小工具
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ======================= 小工具 ======================= */
static bool eq_ci(const char *a, const char *b)
{
    while (*a && *b) {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
        if (ca != cb) return false;
        a++;
        b++;
    }
    return (*a == 0 && *b == 0);
}

/* 取下一个空格分隔的词；没有则返回空串 */
static char *tok(char **pp)
{
    char *p = *pp;
    char *start;

    while (*p == ' ') p++;
    if (*p == 0) {
        *pp = p;
        return p;
    }
    start = p;
    while (*p && *p != ' ') p++;
    if (*p) {
        *p = 0;
        p++;
    }
    *pp = p;
    return start;
}

static bool parse_u32(const char *s, uint32_t *val)
{
    uint32_t v = 0;

    if (*s == 0) return false;
    while (*s >= '0' && *s <= '9') {
        if (v > 429496729ul) return false;
        v = v * 10u + (uint32_t)(*s - '0');
        s++;
    }
    if (*s != 0) return false;
    *val = v;
    return true;
}

/* 十六进制串 → 字节，遇到非十六进制字符或写满为止。返回字节数 */
static uint8_t parse_hex(const char *s, uint8_t *dst, uint8_t maxn)
{
    uint8_t n = 0;

    while (*s && n < maxn) {
        uint8_t hi = 0, lo = 0;
        char a = s[0], b = s[1];

        if (a >= '0' && a <= '9') hi = (uint8_t)(a - '0');
        else if (a >= 'A' && a <= 'F') hi = (uint8_t)(a - 'A' + 10);
        else if (a >= 'a' && a <= 'f') hi = (uint8_t)(a - 'a' + 10);
        else break;
        if (b >= '0' && b <= '9') lo = (uint8_t)(b - '0');
        else if (b >= 'A' && b <= 'F') lo = (uint8_t)(b - 'A' + 10);
        else if (b >= 'a' && b <= 'f') lo = (uint8_t)(b - 'a' + 10);
        else break;

        dst[n] = (uint8_t)((hi << 4) | lo);
        n++;
        s += 2;
    }
    return n;
}

