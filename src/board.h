/* ============================================================================
 * board.h — 配置位、全局状态、波特率表
 * 从 main.c 按功能切分；编译单元内容与原单文件完全一致（main.c 按序 include）。
 * ==========================================================================*/
/* ============================================================================
 * aimika_bridge — AI 米卡（CN2710 / PIC18F27Q10）PC 桥接固件
 *   v1.2.0  协议 1：功能同 v1.1.1；主界面顶栏在经引导块启动时显示 BL 标记（直接启动不显示），
 *           发布两份 hex：SNAP 版（0x0000 起）与 Type-C 串口版（0x0800 起，需先烧引导块）
 *   v1.1.1  协议 1：OLED、按键、声音、马达、传感器、红外、SRAM 的串口桥接
 *           新增：上电按住 RA7 选 J6 模式（EUSART2@RC6/RC7）+ RB6/RB7 编码器旋转捕捉
 *
 *   串口双模式（上电按住 RA7 选择，二选一，运行时不切换）：
 *     USB 模式（默认）：EUSART1 RB7=TX/RB6=RX → MCP2221，SW2 拨上位 UART
 *     J6 模式（按住 RA7 开机）：EUSART2 RC6=TX/RC7=RX → J6 外接 USB2TTL；
 *       RB6/RB7 让给旋转编码器（RB7=ENCA，RB6=ENCB），SW2 拨下位编码器
 *
 * 设计约束：
 *   1. 全程 -O0 编译：XC8 v4.00 在 -O1 下会破坏多层函数指针的参数
 *   2. 串口收发全部走中断/环形缓冲，禁止忙等
 *   3. 所有硬件等待都有超时
 *   4. 上电静默：SP1(RC2)、SP2(RA3)、马达(RB5) 一律输出低；不发任何启动字节
 *   5. 节拍用 TMR6（本项目播放器已验证），避开官方 Demo 里时钟源存疑的 Timer0
 *   6. PPS 只在初始化写一次，输出用模块使能位控制（沿用本项目播放器做法）
 * ==========================================================================*/
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* ---------------- 配置位（其余与已验证的 music_dual 固件一致） ---------------- */
#pragma config FEXTOSC = OFF
#pragma config RSTOSC  = HFINTOSC_64MHZ
#pragma config CLKOUTEN = OFF
#pragma config CSWEN   = ON
#pragma config FCMEN   = OFF
#pragma config MCLRE   = EXTMCLR
#pragma config PWRTE   = OFF
/* 看门狗（名字与取值以 DFP 的器件数据 edc/PIC18F27Q10.PIC 和规格书 12 章为准）：
 *   SWDTEN   由 WDTCON0 的 SEN 位开关，固件初始化完再开
 *   WDTCPS_11 1:65536，LFINTOSC 31kHz → 约 2 秒
 *   WDTCWS_6  窗口一直开着，不依赖 WDTCON1
 *   LFINTOSC  时钟用 31 kHz LFINTOSC */
#pragma config WDTE    = SWDTEN
#pragma config WDTCPS  = WDTCPS_11
#pragma config WDTCWS  = WDTCWS_6
#pragma config WDTCCS  = LFINTOSC
#pragma config LPBOREN = OFF
#pragma config BOREN   = ON
#pragma config BORV    = VBOR_245
#pragma config ZCD     = OFF
#pragma config PPS1WAY = ON
#pragma config STVREN  = ON
#pragma config LVP     = ON

#define _XTAL_FREQ 64000000UL

#define FW_VERSION     "1.2.0"
#define PROTO_VERSION  1

/* 诊断命令开关：1 = 编译进 RD/WR/TICK/CAPD/IRQOFF/OLEDSTAT/OLEDDIAG（开发自测用）；
 * 0 = 发布版，这些命令不存在（回 ERR 1）。验证发布版时必须用 0 编译出来的 hex 重新回归 */
#define AIMIKA_BRIDGE_DIAG      0

/* ---------------- 波特率表：SPBRG = Fosc/(4*baud) - 1，BRG16=1、BRGH=1 ---------------- */
#define BAUD_COUNT        7u
#define BAUD_DEFAULT_IDX  4u          /* 上电 115200 */
static const uint32_t baud_tab[BAUD_COUNT] = {
    9600UL, 19200UL, 38400UL, 57600UL, 115200UL, 230400UL, 460800UL
};
static const uint16_t spbrg_tab[BAUD_COUNT] = {
    1666u, 832u, 416u, 277u, 138u, 68u, 34u
};

/* ---------------- 串口环形缓冲（2 的幂） ---------------- */
#define RX_SIZE   256u
#define TX_SIZE   256u
#define LINE_MAX  96u
#define RX_MASK   (RX_SIZE - 1u)
#define TX_MASK   (TX_SIZE - 1u)

static volatile uint8_t  rx_buf[RX_SIZE];
static volatile uint8_t  rx_head, rx_tail;      /* head 由中断写，tail 由主循环写 */
static volatile uint32_t rx_total;
static volatile uint32_t rx_overrun, rx_ferr;
static volatile uint8_t  rx_fault;                /* 中断里置 1：出过溢出/帧错/缓冲满，数据已不完整 */
static uint8_t  rx_resync;                       /* 1：出错后丢弃一切，直到线路安静 30ms */
static const char *rx_err_msg;                   /* 重同步结束时回的那条错误 */

static volatile uint8_t  tx_buf[TX_SIZE];       /* 只在主循环里使用 */
static volatile uint8_t  tx_head, tx_tail;
static volatile uint32_t tx_drop;

static char    line[LINE_MAX];
static uint8_t line_len;
static uint32_t line_drop;
static volatile uint32_t rx_ms;                 /* 串口中断里记下的最后一个字节到达时刻 */

/* ---------------- 载荷跟随：命令行里写 "*<n>"，其后 n 个原始字节不进行解析 ---------------- */
#define PAY_NONE   0u
#define PAY_OLED   1u   /* 128 字节 → OLED 的一页 */
#define PAY_SRAM   2u   /* n 字节 → SRAM（流式） */
#define PAY_FRAME  3u   /* 1024 字节 → SRAM 帧缓冲 → 整屏刷新 */
#define PAY_MELODY 4u   /* 4×音符数 字节 → SRAM 音符表 → 开始播放（pay_dev 是路号） */
static uint8_t  pay_kind;
static uint32_t pay_need;
static uint8_t  pay_len;
static uint32_t pay_arg;                        /* 页号或 SRAM 起始地址 */
static uint8_t  pay_dev;                        /* PAY_MELODY：1 蜂鸣器 2 扬声器 */
static uint8_t  pay_buf[128];
static uint32_t pay_drop;

#define SRAM_FB_ADDR     0x000400ul            /* SRAM 里的帧缓冲起点（1KB） */
#define SRAM_MELODY_ADDR 0x001000ul            /* 旋律音符表起点：每个音符 4 字节（频率、毫秒，uint16 小端） */
#define MELODY_MAX       256u                  /* 最多 256 个音符（1KB） */

/* 载荷取证：首/末载荷字节被喂入时的毫秒数、已收字节数 */
static uint32_t pay_t0, pay_t1, pay_got;

/* ---------------- 复位取证 ----------------
 * PCON0 的标志位只在对应复位发生时被硬件改变，之后由软件置回"未发生"。
 * __persistent 区上电不清零、不初始化：只要不是掉电/欠压，上次运行留下的现场还在。 */
#define RST_MAGIC 0x6B1D5A0Eul
static __persistent uint32_t rst_magic;
static __persistent uint32_t rst_prev_up;      /* 上次运行最后时刻的运行毫秒数 */
static __persistent uint8_t  rst_prev_pcon;    /* 上次运行启动时读到的 PCON0 */
static __persistent uint8_t  rst_prev_req;     /* 上次运行是否自己执行过 RESET 命令 */
static __persistent uint8_t  rst_boots;
static uint8_t  rst_pcon0;                     /* 本次启动时读到的 PCON0 */
static uint8_t  rst_info_valid, rst_info_pcon, rst_info_req, rst_info_boots;
static uint32_t rst_info_up;

/* ---------------- 节拍：TMR6 = FOSC/4 /16 /256 ≈ 3.9kHz，即 256µs ---------------- */
static volatile uint32_t t256;                  /* 256µs 节拍计数 */
static volatile uint32_t ms_ticks;              /* 毫秒（软件分频，长期平均精确） */
static volatile uint16_t us_acc;
static volatile uint32_t rx_low_ticks;          /* RX 线被持续拉低（≥1.28ms）的节拍数 */
static volatile uint8_t  rx_low_run;

/* ---------------- 红外边沿捕获（RB0，IOC 中断 + TMR1 自由计数，0.5µs 分辨率） ---------------- */
#define IR_SIZE 32u
static volatile uint32_t ir_t[IR_SIZE];         /* 32 位时间戳：节拍中断把 TMR1 的 16 位接成 32 位，约 36 分钟回绕 */
static volatile uint8_t  ir_lv[IR_SIZE];
static volatile uint8_t  ir_head, ir_tail, ir_drop;
static volatile uint32_t t32_ticks;              /* 自由运行的 0.5µs 计数（32 位） */
static volatile uint16_t t32_prev;               /* 上次节拍中断读到的 TMR1 */

/* ---------------- 按键消抖与边沿锁存（1ms 节拍里做，位定义同 keys_read） ---------------- */
static volatile uint8_t  key_cur;                /* 消抖后的状态：1 = 按着 */
static volatile uint8_t  key_press, key_rel;     /* 自上次 KEYS 以来按下过 / 松开过的位图 */
static uint8_t  key_s1, key_s2;                  /* 前两个采样的原始电平 */

/* ---------------- 旋律作业 ---------------- */
static uint8_t  mel_active, mel_dev;
static uint16_t mel_pos, mel_total;
static uint32_t mel_next;                        /* 下一个音符开始的时刻 */

/* ---------------- 上电时扫到的 I2C 器件（HELLO 用） ---------------- */
static uint8_t  dev_list[16], dev_n;

static void sp_stop(uint8_t sp);                 /* sp_start 的低音分支要先停掉上一声 */

/* ---------------- 状态 ---------------- */
/* 串口模式：上电读 RA7 决定一次，运行时不变。
 *   USB：EUSART1 @ RB6/RB7 → MCP2221（默认，SW2 拨 UART）
 *   J6 ：EUSART2 @ RC6/RC7 → J6 外接 USB2TTL（按住 RA7 开机，SW2 拨编码器） */
#define UART_MODE_USB  0u
#define UART_MODE_J6   1u
static uint8_t  uart_mode = UART_MODE_USB;
static uint8_t  baud_idx = BAUD_DEFAULT_IDX;
static uint32_t hb_period, hb_last;
static uint32_t blink_period, blink_last, led_since;
static uint8_t  blink_lit;
static uint32_t tone_until[3];                  /* 索引 1=SP1 2=SP2；0 = 没在响 */
static uint32_t motor_until;
static uint8_t  oled_ready;

#define SP1_DUTY_DEFAULT  50u                   /* 蜂鸣器：RC2 直推 MOS，播放器用 50% */
#define SP2_DUTY_MAX      10u                   /* 扬声器：U3 在 12V 下，官方只用 5%，这里封顶 10% */
#define MOTOR_MAX_MS      2000ul

static void sram_read(uint32_t addr, uint8_t *buf, uint16_t len);
static void keys_tick(void);                     /* 节拍中断里用，定义在 keys_read 后面 */

