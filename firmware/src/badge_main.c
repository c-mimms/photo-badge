#include "app_config.h"
#include "system/includes.h"
#include "asm/sfc_norflash_api.h"
#include "asm/power_interface.h"
#include "usb/device/usb_stack.h"
#include "usb/device/cdc.h"
#include "usb/device/msd.h"
#include "asm/wdt.h"
#include "asm/cpu.h"
#include "btstack/le/le_user.h"
#include "clock_cfg.h"
#include "badge.h"
#include "badge_codec.h"
#include "badge_qr.h"
#include "btstack/third_party/common/ble_user.h"

#define PIN_A   IO_PORTB_01
#define PIN_B   IO_PORTB_03
#define PIN_T   IO_PORTG_01
#define PIN_TINT IO_PORTG_02
#define PIN_SCL IO_PORTG_03
#define PIN_SDA IO_PORTG_04
#define PIN_TRST IO_PORTG_08

#define LIB_START 0x250000
#define LIB_END   0x7E0000
#define SECTOR    4096
#define HDR_SIZE  64
#define LIB_MAX   64

#define MAX_PAYLOAD 8192
#define PARTIAL_MS   2000
#define BLE_SEND_MS 1000
#define LIST_PAGE 16
#define PIN_USB_POWER IO_PORTP_00
#define PIN_CHARGED   IO_PORTC_02
#define BATTERY_POLL_MS 100
#define LOW_BATTERY_MS  5000
#define PROG_SIZE (48 * 1024)

#define LONG_MS    800
#define POWER_MS   2000
#define IDLE_SLEEP_MS 60000

#define USB_SEND_MS 300

#define PACK_HDR 9
#define STATUS_BUSY 0xFE

enum { SRC_CDC, SRC_BLE, SRC_BULK, SRC_N };
enum { MODE_QR, MODE_LIB, MODE_VIEW, MODE_PROG, MODE_HOST };
enum { T_PROG = 1, T_IMAGE = 2, T_VIDEO = 3, T_PACKED = 4 };

struct lib_hdr {
    char magic[4];
    u32 type;
    u32 len;
    u32 seq;
    char name[24];
    u32 arg0;
    u32 arg1;
};

struct lib_item {
    u32 addr;
    struct lib_hdr h;
};

struct ring {
    volatile u32 head, tail;
    u32 size;
    u8 *buf;
};

struct parser {
    u8 state;
    u8 cmd;
    u16 len;
    u16 got;
    u32 last_ms;
    u8 buf[MAX_PAYLOAD];
};

static u8 cdc_mem[4096];
static u8 ble_mem[16384];
static u8 bulk_mem[8192];
static struct ring rings[SRC_N] = {
    {0, 0, sizeof(cdc_mem), cdc_mem},
    {0, 0, sizeof(ble_mem), ble_mem},
    {0, 0, sizeof(bulk_mem), bulk_mem},
};
static struct parser parsers[SRC_N];
static OS_SEM rx_sem;
static volatile u8 rx_waiting;
static volatile u8 usb_id;
static volatile u8 usb_pending[SRC_N];
static u8 usb_silent[SRC_N];
static const u8 usb_ep[SRC_N] = {[SRC_CDC] = CDC_DATA_EP_OUT, [SRC_BULK] = MSD_BULK_EP_OUT};
u8 badge_bulk_in[2 * 64 + 8] __attribute__((aligned(4)));
u8 badge_bulk_out[64 + 8] __attribute__((aligned(4)));
static struct ble_server_operation_t *ble_ops;
s8 badge_ble_rssi(void);
static u8 last_src = SRC_CDC;

/* Fixed, so stored programs still run after a firmware update. The linker script keeps it free. */
#define prog_area ((u8 *)0x192000)
static u8 io_buf[SECTOR] __attribute__((aligned(4)));
static u8 pack_in[MAX_PAYLOAD] __attribute__((aligned(4)));
static u8 pack_out[MAX_PAYLOAD] __attribute__((aligned(4)));

static struct lib_item lib[LIB_MAX];
static int lib_n, lib_pos;
static u8 mode = MODE_QR;
static u8 sleep_enabled;
static u8 asleep;
static u32 last_input_ms;
static u8 exit_req;

static u32 blit_left;
static u8 pack_failed;

static struct {
    u8 code, mask;
    u16 x, y;
} evq[16];
static u8 evq_head, evq_tail;

static u8 btn_state, btn_combo, btn_long_sent, btn_power_sent;
static u32 btn_down_ms[3];
static u16 touch_x, touch_y;
static u8 touch_down;

extern void go_mask_usb_updata(void);

void __real_p33_soft_reset(void);

static u32 now_ms(void)
{
    return jiffies_msec();
}

#define RAM_CODE __attribute__((section(".volatile_ram_code"), used, noinline))
#define BOOT_MAGIC   0x42474254
#define BOOT_LIMIT   3
#define USB_POWER_RESET_8S 0x36
#define HEALTHY_MS   10000
#define START_LIMIT_S 25
#define STALL_LIMIT_S 40
#define TRIAL_LIMIT_S 120

struct boot_record {
    u32 magic;
    u8 count;
    u8 count_inv;
    u8 stage;
    u8 last_stage;
    u32 log_pos;
    u32 spare;
};

#define BOOT ((volatile struct boot_record *)0x19FBF0)
#define LOG_BUF ((volatile u8 *)0x19EB80)
#define LOG_SIZE 0xE00

struct crash_record {
    u32 magic;
    u32 faults;
    u32 resets;
    u32 cpu;
    char task[16];
    u32 regs[24];
    u32 stack[32];
    u32 reset_from[4];
    char reset_task[4][16];
};

#define CRASH_MAGIC 0x48535243
#define CRASH ((volatile struct crash_record *)0x19F980)

static volatile u32 beat;
static volatile u8 healthy;
static volatile u32 watch_seconds;
#if BADGE_TRIAL
static volatile u8 kept;
static volatile u32 trial_limit_s = TRIAL_LIMIT_S;
#endif

static void boot_count_set(u8 n)
{
    BOOT->count = n;
    BOOT->count_inv = ~n;
}

RAM_CODE void __wrap_putbyte(char c)
{
    u32 pos = BOOT->log_pos % LOG_SIZE;
    LOG_BUF[pos] = c;
    BOOT->log_pos = (pos + 1) % LOG_SIZE;
}

RAM_CODE int __wrap_putchar(int c)
{
    return c;
}

#define CORE_REG(core, off) (*(volatile u32 *)(0xFFE000 + ((core) << 11) + (off)))
#define RAM_CODE_HIGH 544

static const struct badge_api api;

static u8 brightness_changed;
static u8 host_brightness = 0xFF;
static u8 text_in[256];
static u8 text_head, text_tail;

static void text_put(u8 c)
{
    if ((u8)(text_head + 1) != text_tail) {
        text_in[text_head++] = c;
    }
}

/* The chip runs RAM code only below this limit, which normally ends where the heap starts. */
static u32 run_program_code(u32 entry, u32 arg)
{
    text_tail = text_head;
    u32 high[2];
    for (int core = 0; core < 2; core++) {
        high[core] = CORE_REG(core, RAM_CODE_HIGH);
        CORE_REG(core, RAM_CODE_HIGH) = (u32)prog_area + PROG_SIZE;
    }
    u32 r = ((u32 (*)(const struct badge_api *, u32))entry)(&api, arg);
    for (int core = 0; core < 2; core++) {
        CORE_REG(core, RAM_CODE_HIGH) = high[core];
    }
    if (brightness_changed) {
        brightness_changed = 0;
        lcd_brightness(host_brightness);
    }
    return r;
}

RAM_CODE static void copy_task_name(volatile char *to)
{
    const char *name = os_current_task();
    for (int i = 0; i < 15 && name && name[i]; i++) {
        to[i] = name[i];
        to[i + 1] = 0;
    }
}

RAM_CODE void __wrap_exception_analyze(u32 *sp)
{
    if (!CRASH->faults) {
        CRASH->cpu = core_num();
        for (int i = 0; i < 24; i++) {
            CRASH->regs[i] = sp[i];
        }
        CRASH->faults++;
        copy_task_name(CRASH->task);
        for (int i = 0; i < 32; i++) {
            u32 *stack = (u32 *)sp[22 + i / 16];
            if ((u32)stack >= 0x100000 && (u32)stack < 0x420000) {
                CRASH->stack[i] = stack[i % 16];
            }
        }
    }
    __real_p33_soft_reset();
    while (1);
}

RAM_CODE void __wrap_p33_soft_reset(void)
{
    u32 n = CRASH->resets++ % 4;
    CRASH->reset_from[n] = (u32)__builtin_return_address(0);
    copy_task_name(CRASH->reset_task[n]);
    __real_p33_soft_reset();
}

RAM_CODE void __wrap_wdt_isr(void)
{
    u32 stuck_at;
    __asm__ volatile("%0 = reti" : "=r"(stuck_at));
    u32 n = CRASH->resets++ % 4;
    CRASH->reset_from[n] = stuck_at;
    copy_task_name(CRASH->reset_task[n]);
    __real_p33_soft_reset();
    while (1);
}

static void usb_power_reset_arm(void)
{
    P33_CON_SET(P3_PINR_CON1, 0, 8, USB_POWER_RESET_8S);
    P33_CON_SET(P3_PINR_CON1, 0, 1, 1);
}

static void to_download_mode(void)
{
    boot_count_set(0);
    gpio_longpress_pin1_reset_config(IO_LDOIN_DET, 0, 0);
    go_mask_usb_updata();
}

static int top_button_held(void)
{
    gpio_set_pull_down(PIN_T, 0);
    gpio_set_pull_up(PIN_T, 1);
    gpio_set_die(PIN_T, 1);
    gpio_direction_input(PIN_T);
    for (int i = 0; i < 20; i++) {
        delay(24000);
        if (gpio_read(PIN_T)) {
            return 0;
        }
    }
    return 1;
}

void badge_boot_guard(void)
{
    wdt_init(WDT_16S);
    /* Power off turns this reset off and the setting survives it. Without the reset no button leads out of download mode. */
    P33_CON_SET(P3_PINR_CON, 0, 1, 1);
    usb_power_reset_arm();
    if (BOOT->magic != BOOT_MAGIC || (BOOT->count ^ BOOT->count_inv) != 0xFF) {
        BOOT->magic = BOOT_MAGIC;
        BOOT->log_pos = 0;
        BOOT->stage = 0;
        CRASH->magic = 0;
        boot_count_set(0);
    }
    if (CRASH->magic != CRASH_MAGIC) {
        memset((void *)CRASH, 0, sizeof(struct crash_record));
        CRASH->magic = CRASH_MAGIC;
    }
    BOOT->last_stage = BOOT->stage;
    BOOT->stage = 1;
    boot_count_set(BOOT->count + 1);
    if (BOOT->count > BOOT_LIMIT || top_button_held()) {
        to_download_mode();
    }
}

static void boot_watch(void *priv)
{
    static u32 last_beat, stalled;
    u32 seconds = ++watch_seconds;
    if (!healthy) {
        if (seconds > START_LIMIT_S) {
            to_download_mode();
        }
        return;
    }
#if BADGE_TRIAL
    if (!kept && seconds > trial_limit_s) {
        to_download_mode();
    }
#endif
    stalled = beat == last_beat ? stalled + 1 : 0;
    last_beat = beat;
    if (stalled > STALL_LIMIT_S) {
        cpu_reset();
    }
}

void badge_boot_arm(void)
{
    BOOT->stage = 2;
    usr_timer_add(NULL, boot_watch, 1000, 1);
}

static void boot_mark_healthy(void)
{
    if (!healthy && now_ms() >= HEALTHY_MS) {
        healthy = 1;
        BOOT->stage = 9;
        boot_count_set(0);
    }
}

void badge_early(void)
{
    BOOT->stage = 3;
    gpio_direction_output(IO_PORTE_05, 0);
    gpio_direction_output(IO_PORTE_06, 0);
}

static void ring_put(struct ring *r, const u8 *p, u32 n)
{
    while (n--) {
        u32 next = (r->head + 1) % r->size;
        if (next == r->tail) {
            return;
        }
        r->buf[r->head] = *p++;
        r->head = next;
    }
}

static u32 ring_get(struct ring *r, u8 *p, u32 n)
{
    u32 tail = r->tail, head = r->head;
    u32 run = (head >= tail ? head : r->size) - tail;
    if (n > run) {
        n = run;
    }
    if (n) {
        memcpy(p, r->buf + tail, n);
        r->tail = (tail + n) % r->size;
    }
    return n;
}

static int input_waiting(void)
{
    for (int i = 0; i < SRC_N; i++) {
        if (rings[i].head != rings[i].tail) {
            return 1;
        }
    }
    return 0;
}

static void input_arrived(void)
{
    if (rx_waiting) {
        rx_waiting = 0;
        os_sem_post(&rx_sem);
    }
}

static u32 ring_room(struct ring *r)
{
    return (r->tail + r->size - r->head - 1) % r->size;
}

static volatile u32 usb_packets[SRC_N][2];
static volatile u32 usb_send_retries;

/* The SDK's double-buffered receive loses short packets that follow closely, and
 * its read never acknowledges empty ones. With one buffer the hardware holds the
 * host off until usb_fill acknowledges the packet. */
void badge_usb_single_buffer(const usb_dev id, u32 ep)
{
    usb_set_dma_dual_raddr(id, ep, NULL);
    JL_USB->CON0 &= ~(0x800000u << ep);
}

/* Runs in the USB interrupt, and in the badge task when a full ring held a packet back. */
static void usb_fill(u8 src)
{
    u32 ep = usb_ep[src];
    local_irq_disable();
    while (usb_pending[src] && ring_room(&rings[src]) >= 64) {
        u32 csr = usb_read_rxcsr(usb_id, ep);
        if (!(csr & RXCSRP_RxPktRdy)) {
            usb_pending[src] = 0;
            break;
        }
        usb_silent[src] = 0;
        u32 n = usb_read_rxcount(usb_id, ep);
        usb_packets[src][n ? 0 : 1]++;
        ring_put(&rings[src], usb_get_dma_raddr(usb_id, ep), n);
        csr &= ~(RXCSRP_OverRun | RXCSRP_FlushFIFO | RXCSRP_SendStall | RXCSRP_SentStall | RXCSRP_IncompRx);
        usb_write_rxcsr(usb_id, ep, csr | RXCSRP_FlushFIFO);
    }
    local_irq_enable();
}

static void usb_wakeup(struct usb_device_t *usb_device, u8 src)
{
    usb_id = usb_device2id(usb_device);
    usb_pending[src] = 1;
    usb_fill(src);
    input_arrived();
}

void badge_cdc_wakeup(struct usb_device_t *usb_device)
{
    usb_wakeup(usb_device, SRC_CDC);
}

void badge_bulk_wakeup(struct usb_device_t *usb_device)
{
    usb_wakeup(usb_device, SRC_BULK);
}

/* usb_g_bulk_write returns 0 without queueing the packet when more than 10 ms pass
 * before it starts, so trying again never sends a packet twice. */
static int usb_send_packet(u32 ep, const u8 *p, int n)
{
    u32 t0 = now_ms();
    for (int spin = 0; now_ms() - t0 < USB_SEND_MS; spin++) {
        if (!(usb_read_txcsr(usb_id, ep) & TXCSRP_TxPktRdy)) {
            if (usb_g_bulk_write(usb_id, ep, p, n) || !n) {
                return 1;
            }
            usb_send_retries++;
        } else if (spin < 400) {
            udelay(5);
        } else {
            os_time_dly(1);
        }
    }
    return 0;
}

/* After one timeout the host is treated as gone until it sends something. */
static int usb_send(u8 src, const u8 *p, int n)
{
    int sent = 0;
    while (sent < n && !usb_silent[src]) {
        int k = n - sent > 64 ? 64 : n - sent;
        if (!usb_send_packet(usb_ep[src], p + sent, k)) {
            usb_silent[src] = 1;
            return sent;
        }
        sent += k;
    }
    if (sent && sent % 64 == 0) {
        usb_send_packet(usb_ep[src], NULL, 0);
    }
    return sent;
}

static void ble_rx(void *priv, void *buf, u16 len)
{
    ring_put(&rings[SRC_BLE], buf, len);
    input_arrived();
}

static int send_raw(u8 src, const u8 *p, int n)
{
    if (src != SRC_BLE) {
        return usb_send(src, p, n);
    }
    if (!ble_ops) {
        return 0;
    }
    int sent = 0;
    u32 start = now_ms();
    while (sent < n) {
        int k = n - sent > 180 ? 180 : n - sent;
        int err = ble_ops->send_data(NULL, (u8 *)p + sent, k);
        if (err == APP_BLE_BUFF_FULL && now_ms() - start < BLE_SEND_MS) {
            os_time_dly(1);
            continue;
        }
        if (err) {
            break;
        }
        sent += k;
    }
    return sent;
}

static void reply(u8 src, u8 cmd, const void *p, u16 n)
{
    u8 hdr[4] = {0xB5, cmd, n & 0xFF, n >> 8};
    send_raw(src, hdr, 4);
    if (n) {
        send_raw(src, p, n);
    }
}

static void reply_status(u8 src, u8 cmd, u8 status)
{
    reply(src, cmd, &status, 1);
}

static int api_send(const u8 *p, int n)
{
    reply(last_src, 0x90, p, n);
    return n;
}

static void put_u16(u8 *p, u32 v)
{
    p[0] = v;
    p[1] = v >> 8;
}

static void put_u32(u8 *p, u32 v)
{
    put_u16(p, v);
    put_u16(p + 2, v >> 16);
}

static u32 get_u16(const u8 *p)
{
    return p[0] | (p[1] << 8);
}

static u32 get_u32(const u8 *p)
{
    return get_u16(p) | (get_u16(p + 2) << 16);
}

static void ev_push(u8 code, u8 mask, u16 x, u16 y)
{
    u8 next = (evq_head + 1) & 15;
    if (next != evq_tail) {
        evq[evq_head].code = code;
        evq[evq_head].mask = mask;
        evq[evq_head].x = x;
        evq[evq_head].y = y;
        evq_head = next;
    }
    /* A program may be printing text there. */
    if (mode == MODE_PROG && last_src == SRC_CDC) {
        return;
    }
    u8 msg[6];
    if (code == EV_TOUCH) {
        put_u16(msg, x);
        put_u16(msg + 2, y);
        msg[4] = mask;
        reply(last_src, 0x81, msg, 5);
    } else {
        msg[0] = code;
        msg[1] = mask;
        reply(last_src, 0x80, msg, 2);
    }
}

static int api_poll_event(int *code, int *arg)
{
    if (evq_tail == evq_head) {
        return 0;
    }
    *code = evq[evq_tail].code;
    *arg = evq[evq_tail].code == EV_TOUCH
           ? (evq[evq_tail].x << 16) | evq[evq_tail].y
           : evq[evq_tail].mask;
    evq_tail = (evq_tail + 1) & 15;
    return 1;
}

static void i2c_delay(void)
{
    udelay(4);
}

static void sda(int v)
{
    if (v) {
        gpio_direction_input(PIN_SDA);
    } else {
        gpio_direction_output(PIN_SDA, 0);
    }
}

static void scl(int v)
{
    if (v) {
        gpio_direction_input(PIN_SCL);
    } else {
        gpio_direction_output(PIN_SCL, 0);
    }
    i2c_delay();
}

static void i2c_start(void)
{
    sda(1);
    scl(1);
    sda(0);
    i2c_delay();
    scl(0);
}

static void i2c_stop(void)
{
    sda(0);
    scl(1);
    sda(1);
    i2c_delay();
}

static int i2c_wr(u8 b)
{
    for (int i = 7; i >= 0; i--) {
        sda((b >> i) & 1);
        scl(1);
        scl(0);
    }
    sda(1);
    scl(1);
    int nack = gpio_read(PIN_SDA);
    scl(0);
    return nack;
}

static u8 i2c_rd(int ack)
{
    u8 b = 0;
    sda(1);
    for (int i = 0; i < 8; i++) {
        scl(1);
        b = (b << 1) | (gpio_read(PIN_SDA) ? 1 : 0);
        scl(0);
    }
    sda(!ack);
    scl(1);
    scl(0);
    sda(1);
    return b;
}

static int touch_read(u8 *d, int n)
{
    i2c_start();
    if (i2c_wr(0x15 << 1) || i2c_wr(0x01)) {
        i2c_stop();
        return -1;
    }
    i2c_start();
    if (i2c_wr((0x15 << 1) | 1)) {
        i2c_stop();
        return -1;
    }
    for (int i = 0; i < n; i++) {
        d[i] = i2c_rd(i < n - 1);
    }
    i2c_stop();
    return 0;
}

static void touch_init(void)
{
    gpio_set_pull_up(PIN_SDA, 1);
    gpio_set_pull_up(PIN_SCL, 1);
    gpio_set_die(PIN_SDA, 1);
    gpio_set_die(PIN_SCL, 1);
    gpio_set_pull_up(PIN_TINT, 1);
    gpio_set_die(PIN_TINT, 1);
    gpio_direction_input(PIN_TINT);
    sda(1);
    scl(1);
    gpio_direction_output(PIN_TRST, 0);
    mdelay(10);
    gpio_direction_output(PIN_TRST, 1);
    mdelay(50);
}

static void user_input(void)
{
    last_input_ms = now_ms();
#if BADGE_TRIAL
    kept = 1;
#endif
}

static void touch_poll(void)
{
    u8 d[6];
    if (gpio_read(PIN_TINT) && !touch_down) {
        return;
    }
    if (touch_read(d, 6)) {
        return;
    }
    u8 down = d[1] != 0;
    if (down) {
        touch_x = ((d[2] & 0x0F) << 8) | d[3];
        touch_y = ((d[4] & 0x0F) << 8) | d[5];
    }
    if (down || touch_down) {
        ev_push(EV_TOUCH, down, touch_x, touch_y);
        user_input();
    }
    touch_down = down;
}

static int api_touch(int *x, int *y)
{
    *x = touch_x;
    *y = touch_y;
    return touch_down;
}

static u32 read_buttons(void)
{
    u32 m = 0;
    if (!gpio_read(PIN_A)) {
        m |= BTN_UP;
    }
    if (!gpio_read(PIN_B)) {
        m |= BTN_DOWN;
    }
    if (!gpio_read(PIN_T)) {
        m |= BTN_TOP;
    }
    return m;
}

/* A contact that bounces after power off wakes the badge again, so wait until the button stays released for 0.3 s. */
#define BUTTON_STEADY_TICKS 30

static void power_off(void)
{
    lcd_fill(0, 0, LCD_W, LCD_H, 0);
    lcd_sleep(1);
    gpio_direction_output(IO_PORTE_05, 1);
    gpio_direction_output(IO_PORTE_06, 1);
    for (int released = 0; released < BUTTON_STEADY_TICKS; released++) {
        if (!gpio_read(PIN_B)) {
            released = -1;
        }
        os_time_dly(1);
    }
    /* Power off removes the pull-up of the middle button, so its 8 s reset would fire by itself and start the badge again. */
    P33_CON_SET(P3_PINR_CON, 0, 1, 0);
    soff_gpio_protect(PIN_B);
    power_set_soft_poweroff();
}

/* The board has its own charging chip, so the charger inside the CPU stays off. The low limit is the raw reading at which the stock
 * firmware powers off. */
static u16 low_battery_limit = 644;
static u32 battery_sum;
static u32 battery_ms;
static u32 battery_ok_ms;

static u32 battery_level(void)
{
    return battery_sum / 16;
}

static u32 battery_flags(void)
{
    return (gpio_read(PIN_USB_POWER) ? 1 : 0) | (LDO5V_DET_GET() ? 2 : 0) | (gpio_read(PIN_CHARGED) ? 4 : 0);
}

static void battery_init(void)
{
    adc_add_sample_ch(AD_CH_PB2);
    gpio_direction_input(PIN_USB_POWER);
    gpio_set_die(PIN_USB_POWER, 1);
    gpio_direction_input(PIN_CHARGED);
    gpio_set_die(PIN_CHARGED, 1);
    gpio_set_pull_up(PIN_CHARGED, 1);
    battery_ok_ms = now_ms();
}

static void battery_poll(void)
{
    u32 t = now_ms();
    if (t - battery_ms < BATTERY_POLL_MS) {
        return;
    }
    battery_ms = t;
    u32 v = adc_get_value(AD_CH_PB2);
    battery_sum = battery_sum ? battery_sum - battery_sum / 16 + v : v * 16;
    if (battery_level() > low_battery_limit || (battery_flags() & 3)) {
        battery_ok_ms = t;
    } else if (t - battery_ok_ms > LOW_BATTERY_MS) {
        if (!asleep) {
            const char *msg = "BATTERY LOW";
            lcd_fill(0, 0, LCD_W, LCD_H, 0);
            lcd_text((LCD_W - lcd_text_width(3, msg)) / 2, 168, 3, RGB(255, 80, 60), 0, msg);
            os_time_dly(200);
        }
        power_off();
    }
}

static void buttons_poll(void)
{
    u32 m = read_buttons();
    u32 t = now_ms();
    u32 pressed = m & ~btn_state;
    u32 released = btn_state & ~m;
    for (int i = 0; i < 3; i++) {
        if (pressed & (1 << i)) {
            btn_down_ms[i] = t;
            btn_long_sent &= ~(1 << i);
        }
    }
    if (m) {
        user_input();
    }
    if ((m & (BTN_UP | BTN_DOWN)) == (BTN_UP | BTN_DOWN) && !btn_combo) {
        btn_combo = 1;
        ev_push(EV_BOTH, m, 0, 0);
    }
    for (int i = 0; i < 3; i++) {
        u32 bit = 1 << i;
        if (btn_combo && bit != BTN_TOP) {
            continue;
        }
        if ((m & bit) && !(btn_long_sent & bit) && t - btn_down_ms[i] >= LONG_MS) {
            btn_long_sent |= bit;
            ev_push(EV_LONG, bit, 0, 0);
        }
        if ((released & bit) && !(btn_long_sent & bit)) {
            ev_push(EV_CLICK, bit, 0, 0);
        }
    }
    if ((m & BTN_DOWN) && !btn_combo && !(m & BTN_UP) && t - btn_down_ms[1] >= POWER_MS && !btn_power_sent) {
        btn_power_sent = 1;
        power_off();
    }
    if (!(m & (BTN_UP | BTN_DOWN))) {
        btn_combo = 0;
    }
    if (!m) {
        btn_power_sent = 0;
    }
    btn_state = m;
}

static u32 api_buttons(void)
{
    return btn_state;
}

static void parse(u8 src);

static void service(void)
{
    beat++;
    if (mode == MODE_PROG) {
        parse(SRC_CDC);
        parse(SRC_BLE);
        parse(SRC_BULK);
    }
    buttons_poll();
    touch_poll();
    battery_poll();
    if (btn_combo) {
        exit_req = 1;
    }
}

static int api_should_exit(void)
{
    service();
    return exit_req;
}

static void api_sleep_ms(u32 ms)
{
    u32 end = now_ms() + ms;
    for (;;) {
        service();
        s32 left = (s32)(end - now_ms());
        if (left <= 0) {
            return;
        }
        if (left >= 10) {
            os_time_dly(1);
        } else {
            mdelay(left);
        }
    }
}

static int api_flash_read(u32 addr, void *buf, u32 n)
{
    return norflash_read(NULL, buf, n, addr);
}

static void *api_malloc(u32 n)
{
    return malloc(n);
}

static void api_free(void *p)
{
    free(p);
}

static u32 api_micros(void)
{
    static u32 last;
    u32 ticks, count;
    do {
        ticks = jiffies;
        count = TICK_CNT;
    } while (ticks != jiffies);
    u32 us = ticks * 10000 + (u32)((unsigned long long)count * 10000 / TICK_PRD);
    /* The counter can wrap just before the tick count goes up. */
    if ((s32)(us - last) < 0 && last - us < 20000) {
        us = last;
    }
    last = us;
    return us;
}

/* The serial port gets plain text. A host that uses another link also gets messages.
 * A host that has stopped reading costs one timeout. Text is then dropped until
 * the host collects the packet it left behind. */
static int api_serial_write(const u8 *p, int n)
{
    if (last_src != SRC_CDC) {
        reply(last_src, 0x91, p, n);
    }
    if (usb_silent[SRC_CDC] && !(usb_read_txcsr(usb_id, CDC_DATA_EP_OUT) & TXCSRP_TxPktRdy)) {
        usb_silent[SRC_CDC] = 0;
    }
    return usb_send(SRC_CDC, p, n);
}

static int api_serial_available(void)
{
    return (u8)(text_head - text_tail);
}

static int api_serial_read(void)
{
    return text_head == text_tail ? -1 : text_in[text_tail++];
}

static void api_brightness(u8 v)
{
    brightness_changed = 1;
    lcd_brightness(v);
}

static const struct badge_api api = {
    .version = BADGE_VERSION,
    .area = lcd_area,
    .push = lcd_push,
    .push_color = lcd_push_color,
    .done = lcd_done,
    .fill = lcd_fill,
    .text = lcd_text,
    .buttons = api_buttons,
    .touch = api_touch,
    .poll_event = api_poll_event,
    .should_exit = api_should_exit,
    .sleep_ms = api_sleep_ms,
    .millis = now_ms,
    .send = api_send,
    .flash_read = api_flash_read,
    .malloc = api_malloc,
    .free = api_free,
    .micros = api_micros,
    .delay_us = udelay,
    .serial_write = api_serial_write,
    .serial_available = api_serial_available,
    .serial_read = api_serial_read,
    .brightness = api_brightness,
};

static void text_center(int y, int scale, u16 fg, const char *s)
{
    lcd_text((LCD_W - lcd_text_width(scale, s)) / 2 & ~1, y, scale, fg, 0, s);
}

static void draw_qr(void)
{
    const int scale = 8;
    const int side = QR_SIZE * scale;
    const int x0 = (LCD_W - side) / 2;
    u16 line[QR_SIZE * 8];
    lcd_fill(0, 0, LCD_W, LCD_H, 0);
    lcd_fill(x0 - scale, x0 - scale, side + 2 * scale, side + 2 * scale, 0xFFFF);
    lcd_area(x0, x0, side, side);
    for (int r = 0; r < QR_SIZE; r++) {
        for (int c = 0; c < QR_SIZE; c++) {
            u16 px = (qr_rows[r] >> c) & 1 ? 0x0000 : 0xFFFF;
            for (int k = 0; k < scale; k++) {
                line[c * scale + k] = px;
            }
        }
        for (int k = 0; k < scale; k++) {
            lcd_push((const u8 *)line, sizeof(line));
        }
    }
    lcd_done();
    text_center(28, 2, 0xFFFF, "SCAN FOR HELP");
    text_center(318, 2, RGB(120, 120, 120), sleep_enabled ? "SLEEP ON" : "SLEEP OFF");
}

static void lib_scan(void)
{
    struct lib_hdr h;
    lib_n = 0;
    for (u32 a = LIB_START; a < LIB_END && lib_n < LIB_MAX;) {
        norflash_read(NULL, &h, sizeof(h), a);
        if (memcmp(h.magic, "BDG1", 4) || h.len == 0 || a + HDR_SIZE + h.len > LIB_END) {
            a += SECTOR;
            continue;
        }
        h.name[23] = 0;
        int i = lib_n++;
        while (i > 0 && lib[i - 1].h.seq < h.seq) {
            lib[i] = lib[i - 1];
            i--;
        }
        lib[i].addr = a;
        lib[i].h = h;
        a += (HDR_SIZE + h.len + SECTOR - 1) & ~(SECTOR - 1);
    }
    if (lib_pos >= lib_n) {
        lib_pos = 0;
    }
}

static void draw_lib(void)
{
    static const char *types[] = {"?", "PROGRAM", "PHOTO", "VIDEO", "VIDEO"};
    char buf[16];
    lcd_fill(0, 0, LCD_W, LCD_H, 0);
    text_center(60, 2, RGB(120, 120, 120), "LIBRARY");
    if (!lib_n) {
        text_center(170, 2, 0xFFFF, "EMPTY");
        return;
    }
    struct lib_item *it = &lib[lib_pos];
    text_center(140, 3, 0xFFFF, it->h.name);
    text_center(190, 2, RGB(80, 200, 255), types[it->h.type == T_PACKED && it->h.arg1 == 1 ? T_IMAGE : it->h.type <= T_PACKED ? it->h.type : 0]);
    sprintf(buf, "%d/%d", lib_pos + 1, lib_n);
    text_center(280, 2, RGB(120, 120, 120), buf);
}

static void stream_flash(u32 addr, u32 n)
{
    while (n) {
        u32 k = n > SECTOR ? SECTOR : n;
        norflash_read(NULL, io_buf, k, addr);
        lcd_push(io_buf, k);
        addr += k;
        n -= k;
    }
}

static void show_image(struct lib_item *it)
{
    lcd_area(0, 0, LCD_W, LCD_H);
    stream_flash(it->addr + HDR_SIZE, it->h.len < LCD_W * LCD_H * 2 ? it->h.len : LCD_W * LCD_H * 2);
    lcd_done();
}

/* x, y, w, h (16 bits each), codec flags, data. Returns 0 if drawn. */
static int draw_packed(const u8 *p, u32 n)
{
    if (n < PACK_HDR) {
        return 1;
    }
    u32 x = get_u16(p), y = get_u16(p + 2), w = get_u16(p + 4), h = get_u16(p + 6);
    u8 flags = p[8];
    p += PACK_HDR;
    n -= PACK_HDR;
    if (!w || !h || x + w > LCD_W || y + h > LCD_H || ((x | y | w | h) & 3)) {
        return 1;
    }
    u32 size = flags & CODEC_BLOCKS ? w * h / 2 : w * h * 2;
    if (flags & CODEC_LZ4) {
        if (size > sizeof(pack_out) || lz4_decode(p, n, pack_out, size) != size) {
            return 1;
        }
        p = pack_out;
    } else if (n != size) {
        return 1;
    }
    lcd_area(x, y, w, h);
    if (flags & CODEC_BLOCKS) {
        static u8 lines[BLOCK_ROW_MAX] __attribute__((aligned(4)));
        for (u32 row = 0; row < h; row += 4, p += w * 2) {
            block_row_decode(p, w, lines);
            lcd_push(lines, w * 8);
        }
    } else {
        lcd_push(p, size);
    }
    lcd_flush();
    return 0;
}

static u32 play_packed_frame(u32 addr, u32 end)
{
    u8 b[4];
    if (addr + 4 > end) {
        return 0;
    }
    norflash_read(NULL, b, 4, addr);
    u32 total = get_u32(b);
    if (total > end - addr - 4) {
        return 0;
    }
    u32 a = addr + 4;
    end = a + total;
    while (end - a >= 2) {
        norflash_read(NULL, b, 2, a);
        u32 n = get_u16(b);
        a += 2;
        if (n > sizeof(pack_in) || n > end - a) {
            break;
        }
        norflash_read(NULL, pack_in, n, a);
        draw_packed(pack_in, n);
        a += n;
    }
    lcd_done();
    return 4 + total;
}

static u32 play_frame(u32 addr)
{
    u8 len_buf[4];
    norflash_read(NULL, len_buf, 4, addr);
    u32 n = get_u32(len_buf);
    u32 a = addr + 4;
    u32 end = a + n;
    lcd_area(0, 0, LCD_W, LCD_H);
    while (a < end) {
        u32 k = end - a > SECTOR ? SECTOR : end - a;
        k &= ~3u;
        if (!k) {
            break;
        }
        norflash_read(NULL, io_buf, k, a);
        for (u32 i = 0; i < k; i += 4) {
            lcd_push_color((io_buf[i + 2] << 8) | io_buf[i + 3], get_u16(io_buf + i));
        }
        a += k;
    }
    lcd_done();
    return 4 + n;
}

static void run_program(struct lib_item *it)
{
    if (it->h.len > PROG_SIZE || it->h.arg0 >= it->h.len) {
        text_center(170, 2, RGB(255, 80, 80), "TOO BIG");
        return;
    }
    norflash_read(NULL, prog_area, it->h.len, it->addr + HDR_SIZE);
    exit_req = 0;
    mode = MODE_PROG;
    run_program_code((u32)prog_area + it->h.arg0, 0);
}

static void enter(u8 m)
{
    mode = m;
    exit_req = 0;
    evq_tail = evq_head;
    if (m == MODE_QR) {
        draw_qr();
    } else if (m == MODE_LIB) {
        draw_lib();
    }
}

static u8 video_restart;

static void open_item(void)
{
    if (!lib_n) {
        return;
    }
    struct lib_item *it = &lib[lib_pos];
    if (it->h.type == T_IMAGE) {
        mode = MODE_VIEW;
        show_image(it);
    } else if (it->h.type == T_VIDEO || it->h.type == T_PACKED) {
        mode = MODE_VIEW;
        video_restart = 1;
    } else if (it->h.type == T_PROG) {
        run_program(it);
        enter(MODE_LIB);
    }
}

static void video_tick(void)
{
    static u32 frame_addr, frame_idx, next_ms;
    struct lib_item *it = &lib[lib_pos];
    if (mode != MODE_VIEW || (it->h.type != T_VIDEO && it->h.type != T_PACKED)) {
        return;
    }
    if (video_restart) {
        video_restart = 0;
        frame_idx = 0;
        next_ms = now_ms();
    } else if (it->h.arg1 == 1) {
        return;
    }
    if ((s32)(now_ms() - next_ms) < 0) {
        return;
    }
    if (frame_idx == 0 || frame_idx >= it->h.arg1) {
        frame_idx = 0;
        frame_addr = it->addr + HDR_SIZE;
    }
    u32 used = it->h.type == T_VIDEO ? play_frame(frame_addr)
               : play_packed_frame(frame_addr, it->addr + HDR_SIZE + it->h.len);
    frame_addr += used;
    frame_idx = used ? frame_idx + 1 : 0;
    next_ms += 1000 / (it->h.arg0 ? it->h.arg0 : 10);
    if ((s32)(now_ms() - next_ms) > 0) {
        next_ms = now_ms();
    }
}

static void wake(void)
{
    if (asleep) {
        asleep = 0;
        clock_add_set(DEC_UI_CLK);
        lcd_sleep(0);
    }
}

static void handle_ui_event(int code, int arg)
{
    if (asleep) {
        wake();
        return;
    }
    if (code == EV_BOTH) {
        enter(mode == MODE_LIB ? MODE_QR : MODE_LIB);
        return;
    }
    if (code == EV_LONG && arg == BTN_TOP) {
        sleep_enabled ^= 1;
        if (mode == MODE_QR) {
            draw_qr();
        }
        return;
    }
    if (code != EV_CLICK) {
        return;
    }
    switch (mode) {
    case MODE_QR:
    case MODE_HOST:
        lib_scan();
        enter(MODE_LIB);
        break;
    case MODE_LIB:
        if (arg == BTN_TOP) {
            open_item();
        } else if (lib_n) {
            lib_pos = (lib_pos + (arg == BTN_UP ? lib_n - 1 : 1)) % lib_n;
            draw_lib();
        }
        break;
    case MODE_VIEW:
        if (arg != BTN_TOP && lib_n) {
            lib_pos = (lib_pos + (arg == BTN_UP ? lib_n - 1 : 1)) % lib_n;
            if (lib[lib_pos].h.type == T_PROG) {
                enter(MODE_LIB);
            } else {
                open_item();
            }
        }
        break;
    }
}

static int lib_range_ok(u32 a, u32 n)
{
    return a >= LIB_START && n <= LIB_END - LIB_START && a + n <= LIB_END;
}

static int ram_range_ok(u32 a, u32 n)
{
    return a >= (u32)prog_area && a + n <= (u32)prog_area + PROG_SIZE && a + n >= a;
}

static int allowed_in_program(u8 cmd)
{
    return cmd == 0x01 || cmd == 0x02 || cmd == 0x20 || (cmd >= 0x40 && cmd <= 0x42) || (cmd >= 0x45 && cmd <= 0x47);
}

static void handle_frame(u8 src, u8 cmd, u8 *p, u16 n)
{
    u8 out[48];
    last_src = src;
    if (cmd != 0x02) {
        last_input_ms = now_ms();
    }
    if (mode == MODE_PROG && !allowed_in_program(cmd)) {
        reply_status(src, cmd, STATUS_BUSY);
        return;
    }
    if ((cmd >= 0x10 && cmd <= 0x16) || cmd == 0x34 || cmd == 0x44) {
        wake();
    }
    if (cmd >= 0x10 && cmd <= 0x16 && cmd != 0x12 && cmd != 0x14) {
        mode = MODE_HOST;
    }
    switch (cmd) {
    case 0x01:
        reply(src, cmd, p, n);
        break;
    case 0x02:
        put_u16(out, BADGE_VERSION);
        put_u16(out + 2, LCD_W);
        put_u16(out + 4, LCD_H);
        put_u32(out + 6, (u32)prog_area);
        put_u32(out + 10, PROG_SIZE);
        put_u32(out + 14, LIB_START);
        put_u32(out + 18, LIB_END);
        put_u16(out + 22, adc_get_value(AD_CH_PB2));
        out[24] = lcd_is_imd();
        out[25] = lib_n;
        out[26] = mode;
        out[27] = sleep_enabled;
        put_u32(out + 28, (u32)&api);
        put_u16(out + 32, MAX_PAYLOAD);
        put_u16(out + 34, battery_level());
        out[36] = battery_flags();
        put_u32(out + 37, now_ms() / 1000);
        out[41] = badge_ble_rssi();
        reply(src, cmd, out, 42);
        break;
    case 0x10:
        if (n >= 10) {
            lcd_fill(get_u16(p), get_u16(p + 2), get_u16(p + 4), get_u16(p + 6), (p[8] << 8) | p[9]);
        }
        reply_status(src, cmd, n >= 10 ? 0 : 1);
        break;
    case 0x11:
        if (n < 8) {
            reply_status(src, cmd, 1);
            break;
        }
        lcd_area(get_u16(p), get_u16(p + 2), get_u16(p + 4), get_u16(p + 6));
        blit_left = (u32)get_u16(p + 4) * get_u16(p + 6) * 2;
        p += 8;
        n -= 8;
    case 0x15:
        if (n > blit_left) {
            n = blit_left;
        }
        lcd_push(p, n);
        blit_left -= n;
        if (!blit_left) {
            lcd_done();
            reply_status(src, 0x11, 0);
        }
        break;
    case 0x16:
        out[0] = n < PACK_HDR + 1 ? 1 : draw_packed(p + 1, n - 1);
        pack_failed |= out[0];
        if (n && p[0]) {
            lcd_done();
            reply_status(src, cmd, pack_failed);
            pack_failed = 0;
        }
        break;
    case 0x12:
        if (n && p[0]) {
            lcd_use_imd();
        }
        reply_status(src, cmd, lcd_is_imd());
        break;
    case 0x13:
        if (n) {
            lcd_cmd(p[0], p + 1, n - 1);
        }
        reply_status(src, cmd, 0);
        break;
    case 0x14:
        if (n) {
            host_brightness = p[0];
            lcd_brightness(host_brightness);
        }
        reply_status(src, cmd, 0);
        break;
    case 0x20:
        if (n >= 6) {
            u32 len = get_u16(p + 4);
            if (len > MAX_PAYLOAD) {
                len = MAX_PAYLOAD;
            }
            reply(src, cmd, (u8 *)get_u32(p), len);
        }
        break;
    case 0x21:
        if (n >= 4 && ram_range_ok(get_u32(p), n - 4)) {
            memcpy((u8 *)get_u32(p), p + 4, n - 4);
            reply_status(src, cmd, 0);
        } else {
            reply_status(src, cmd, 1);
        }
        break;
    case 0x22:
        if (n >= 8 && ram_range_ok(get_u32(p), 2)) {
            u8 m = mode;
            exit_req = 0;
            mode = MODE_PROG;
            put_u32(out, run_program_code(get_u32(p), get_u32(p + 4)));
            mode = m;
            reply(src, cmd, out, 4);
        } else {
            reply_status(src, cmd, 1);
        }
        break;
    case 0x30:
        if (n >= 6 && lib_range_ok(get_u32(p), get_u16(p + 4)) && get_u16(p + 4) <= MAX_PAYLOAD) {
            u32 len = get_u16(p + 4);
            u8 *tmp = parsers[src].buf;
            norflash_read(NULL, tmp, len, get_u32(p));
            reply(src, cmd, tmp, len);
        } else {
            reply_status(src, cmd, 1);
        }
        break;
    case 0x31:
        if (n >= 4 && !(get_u32(p) & (SECTOR - 1)) && lib_range_ok(get_u32(p), SECTOR)) {
            norflash_erase(IOCTL_ERASE_SECTOR, get_u32(p));
            reply_status(src, cmd, 0);
        } else {
            reply_status(src, cmd, 1);
        }
        break;
    case 0x32:
        if (n >= 4 && lib_range_ok(get_u32(p), n - 4)) {
            norflash_write(NULL, p + 4, n - 4, get_u32(p));
            reply_status(src, cmd, 0);
        } else {
            reply_status(src, cmd, 1);
        }
        break;
    case 0x33:
        lib_scan();
        out[0] = lib_n;
        reply(src, cmd, out, 1);
        if (mode == MODE_LIB) {
            draw_lib();
        }
        break;
    case 0x34:
        if (n >= 1 && p[0] < lib_n) {
            lib_pos = p[0];
            enter(MODE_LIB);
            open_item();
        }
        reply_status(src, cmd, 0);
        break;
    case 0x35: {
        int first = n ? p[0] : 0;
        int count = first < lib_n ? lib_n - first : 0;
        if (count > LIST_PAGE) {
            count = LIST_PAGE;
        }
        u8 *list = parsers[src].buf;
        list[0] = lib_n;
        memcpy(list + 1, &lib[first], count * sizeof(lib[0]));
        reply(src, cmd, list, 1 + count * sizeof(lib[0]));
        break;
    }
#if BADGE_TRIAL
    case 0x45:
        if (n) {
            trial_limit_s = watch_seconds + p[0] * 60;
        } else {
            kept = 1;
        }
        reply_status(src, cmd, 0);
        break;
#endif
    case 0x40:
        reply_status(src, cmd, 0);
        os_time_dly(10);
        to_download_mode();
        break;
    case 0x46:
        exit_req = 1;
        reply_status(src, cmd, 0);
        break;
    case 0x47:
        for (int i = 0; i < n; i++) {
            text_put(p[i]);
        }
        reply_status(src, cmd, 0);
        break;
    case 0x41:
        reply_status(src, cmd, 0);
        os_time_dly(10);
        cpu_reset();
        break;
    case 0x42:
        reply_status(src, cmd, 0);
        os_time_dly(10);
        power_off();
        break;
    case 0x43:
        if (n && (p[0] & 1) != sleep_enabled) {
            sleep_enabled = p[0] & 1;
            if (mode == MODE_QR && !asleep) {
                draw_qr();
            }
        }
        reply_status(src, cmd, sleep_enabled);
        break;
    case 0x44:
        if (n) {
            enter(p[0] ? MODE_LIB : MODE_QR);
        }
        reply_status(src, cmd, mode);
        break;
    default:
        reply_status(src, cmd, 0xFF);
        break;
    }
}

/* Handles at most one frame, so a steady stream can't starve the buttons. */
static void parse(u8 src)
{
    struct parser *ps = &parsers[src];
    for (;;) {
        u8 c;
        u32 n;
        if (ps->state == 4) {
            n = ring_get(&rings[src], ps->buf + ps->got, ps->len - ps->got);
        } else {
            n = ring_get(&rings[src], &c, 1);
        }
        if (src != SRC_BLE && usb_pending[src]) {
            usb_fill(src);
        }
        if (!n) {
            if (ps->state && now_ms() - ps->last_ms > PARTIAL_MS) {
                ps->state = 0;
            }
            return;
        }
        ps->last_ms = now_ms();
        switch (ps->state) {
        case 0:
            ps->state = c == 0xB5;
            if (!ps->state && src == SRC_CDC && mode == MODE_PROG) {
                text_put(c);
            }
            continue;
        case 1:
            ps->cmd = c;
            ps->state = 2;
            continue;
        case 2:
            ps->len = c;
            ps->state = 3;
            continue;
        case 3:
            ps->len |= c << 8;
            ps->got = 0;
            ps->state = ps->len > MAX_PAYLOAD ? 0 : 4;
            if (ps->state == 0 || ps->len) {
                continue;
            }
            break;
        default:
            ps->got += n;
            if (ps->got < ps->len) {
                continue;
            }
        }
        ps->state = 0;
        handle_frame(src, ps->cmd, ps->buf, ps->len);
        return;
    }
}

static void badge_task(void *arg)
{
    gpio_set_pull_up(PIN_A, 1);
    gpio_set_pull_up(PIN_B, 1);
    gpio_set_pull_up(PIN_T, 1);
    gpio_set_die(PIN_A, 1);
    gpio_set_die(PIN_B, 1);
    gpio_set_die(PIN_T, 1);
    gpio_direction_input(PIN_A);
    gpio_direction_input(PIN_B);
    gpio_direction_input(PIN_T);
    btn_state = read_buttons();
    battery_init();
    BOOT->stage = 5;
    clock_add_set(DEC_UI_CLK);
    lcd_init();
    BOOT->stage = 6;
    touch_init();
    BOOT->stage = 7;
    ble_get_server_operation_table(&ble_ops);
    if (ble_ops) {
        ble_ops->regist_recieve_cbk(NULL, ble_rx);
    }
    lib_scan();
    last_input_ms = now_ms();
    enter(MODE_QR);
    BOOT->stage = 8;
    gpio_longpress_pin1_reset_config(IO_LDOIN_DET, 0, 0);
    for (;;) {
        rx_waiting = 1;
        if (!input_waiting()) {
            os_sem_pend(&rx_sem, 1);
        }
        rx_waiting = 0;
        boot_mark_healthy();
        if (!lcd_is_imd() && now_ms() > 3000) {
            lcd_use_imd();
        }
        parse(SRC_CDC);
        parse(SRC_BLE);
        parse(SRC_BULK);
        service();
        int code, a;
        while (api_poll_event(&code, &a)) {
            if (code != EV_TOUCH) {
                handle_ui_event(code, a);
            } else if (asleep) {
                wake();
            }
        }
        video_tick();
        if (sleep_enabled && !asleep && mode != MODE_HOST && now_ms() - last_input_ms > IDLE_SLEEP_MS) {
            asleep = 1;
            lcd_sleep(1);
            clock_remove_set(DEC_UI_CLK);
        }
    }
}

void badge_start(void)
{
    BOOT->stage = 4;
    os_sem_create(&rx_sem, 0);
    os_task_create(badge_task, NULL, 2, 2048, 0, "badge");
}
