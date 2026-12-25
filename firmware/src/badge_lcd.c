#include "system/includes.h"
#include "asm/imd.h"
#include "asm/mcpwm.h"
#include "badge.h"
#include "init_table.h"

#define PORTA_OUT JL_PORTA->OUT
#define PORTA_DIR JL_PORTA->DIR
#define PORTA_DIE JL_PORTA->DIE

#define CS  (1u << 6)
#define CLK (1u << 7)
#define DAT (1u << 8)

#define PIN_RST IO_PORTB_04
#define PIN_CS  IO_PORTA_06
#define PIN_TE  IO_PORTA_02
#define PIN_BL  IO_PORTC_01

#define BAND_BYTES (LCD_W * 40 * 2)

static u8 imd_on;
static u8 band[2][BAND_BYTES] __attribute__((aligned(4)));
static u8 band_idx;
static u32 band_fill;
static int area_x, area_y, area_w, area_h, area_row;

static void put_byte(u32 b)
{
    u32 base = PORTA_OUT & ~(CLK | DAT);
    for (int i = 7; i >= 0; i--) {
        u32 out = (b & (1u << i)) ? base | DAT : base;
        PORTA_OUT = out;
        PORTA_OUT = out;
        PORTA_OUT = out | CLK;
        PORTA_OUT = out | CLK;
    }
    PORTA_OUT = base;
}

static void bb_begin(u32 cmd)
{
    PORTA_OUT &= ~CS;
    put_byte(0x02);
    put_byte(0x00);
    put_byte(cmd);
    put_byte(0x00);
}

static void bb_end(void)
{
    PORTA_OUT |= CS;
}

static void bb_window(u32 cmd, u32 a, u32 b)
{
    bb_begin(cmd);
    put_byte(a >> 8);
    put_byte(a & 0xFF);
    put_byte(b >> 8);
    put_byte(b & 0xFF);
    bb_end();
}

static void run_table(const u8 *p)
{
    for (;;) {
        u32 n = *p++;
        if (n == 0xFE) {
            return;
        }
        if (n == 0xFF) {
            mdelay(*p++);
            continue;
        }
        bb_begin(*p++);
        while (n--) {
            put_byte(*p++);
        }
        bb_end();
    }
}

void lcd_init(void)
{
    gpio_direction_output(PIN_BL, 1);
    PORTA_OUT = (PORTA_OUT | CS) & ~(CLK | DAT);
    PORTA_DIE |= CS | CLK | DAT;
    PORTA_DIR &= ~(CS | CLK | DAT);
    gpio_direction_output(PIN_RST, 1);
    mdelay(10);
    gpio_direction_output(PIN_RST, 0);
    mdelay(50);
    gpio_direction_output(PIN_RST, 1);
    mdelay(120);
    run_table(init_table);
    lcd_fill(0, 0, LCD_W, LCD_H, 0);
}

static void imd_cs(u8 v)
{
    gpio_direction_output(PIN_CS, v);
}

static void imd_dc(u8 v)
{
}

static int imd_te(void)
{
    return gpio_read(PIN_TE);
}

static struct imd_param badge_imd = {
    .scr_x = 0,
    .scr_y = 0,
    .scr_w = LCD_W,
    .scr_h = LCD_H,
    .lcd_width = LCD_W,
    .lcd_height = LCD_H,
    .drv_type = IMD_DRV_SPI,
    .buffer_num = 2,
    .buffer_size = BAND_BYTES,
    .fps = 60,
    .in_width = LCD_W,
    .in_height = LCD_H,
    .in_format = OUTPUT_FORMAT_RGB565,
    .spi = {
        .port = SPI_PORTA,
        .spi_mode = QSPI_MODE | QSPI_SUBMODE0,
        .spi_dat_mode = SPI_MODE_UNIDIR,
        .pixel_type = PIXEL_1P2T | PIXEL_1T8B,
        .out_format = FORMAT_RGB565,
    },
};

int lcd_use_imd(void)
{
    if (!imd_on) {
        imd_set_ctrl_pin_func(imd_dc, imd_cs, imd_te);
        imd_init(&badge_imd);
        imd_on = 1;
    }
    return 0;
}

int lcd_is_imd(void)
{
    return imd_on;
}

static void imd_flush(void)
{
    if (!band_fill) {
        return;
    }
    int rows = band_fill / (area_w * 2);
    imd_wait();
    imd_set_draw_area(area_x, area_x + area_w - 1, area_y + area_row, area_y + area_row + rows - 1);
    imd_set_buf_size(area_w, rows, area_w * 2);
    imd_set_busy(1);
    imd_irq_enable();
    imd_draw(LCD_DATA_MODE, (u32)band[band_idx]);
    area_row += rows;
    band_idx ^= 1;
    band_fill = 0;
}

void lcd_area(int x, int y, int w, int h)
{
    area_x = x;
    area_y = y;
    area_w = w;
    area_h = h;
    area_row = 0;
    band_fill = 0;
    if (imd_on) {
        return;
    }
    bb_window(0x2A, x, x + w - 1);
    bb_window(0x2B, y, y + h - 1);
    bb_begin(0x2C);
}

static inline u32 band_cap(void)
{
    return (BAND_BYTES / (area_w * 2)) * area_w * 2;
}

void lcd_push(const u8 *p, u32 n)
{
    if (!imd_on) {
        while (n--) {
            put_byte(*p++);
        }
        return;
    }
    u32 cap = band_cap();
    while (n) {
        u32 k = cap - band_fill;
        if (k > n) {
            k = n;
        }
        memcpy(band[band_idx] + band_fill, p, k);
        band_fill += k;
        p += k;
        n -= k;
        if (band_fill == cap) {
            imd_flush();
        }
    }
}

void lcd_push_color(u16 c, u32 npix)
{
    if (!imd_on) {
        while (npix--) {
            put_byte(c >> 8);
            put_byte(c & 0xFF);
        }
        return;
    }
    u32 cap = band_cap();
    while (npix) {
        u8 *d = band[band_idx] + band_fill;
        u32 k = (cap - band_fill) / 2;
        if (k > npix) {
            k = npix;
        }
        for (u32 i = 0; i < k; i++) {
            d[2 * i] = c >> 8;
            d[2 * i + 1] = c;
        }
        band_fill += k * 2;
        npix -= k;
        if (band_fill == cap) {
            imd_flush();
        }
    }
}

/* Ends an area without waiting for the hardware driver to finish sending it. */
void lcd_flush(void)
{
    if (!imd_on) {
        bb_end();
        return;
    }
    imd_flush();
}

void lcd_done(void)
{
    if (!imd_on) {
        bb_end();
        return;
    }
    imd_flush();
    imd_wait();
}

void lcd_fill(int x, int y, int w, int h, u16 c)
{
    lcd_area(x, y, w, h);
    lcd_push_color(c, (u32)w * h);
    lcd_done();
}

void lcd_cmd(u8 cmd, const u8 *p, int n)
{
    if (imd_on) {
        imd_wait();
        imd_write_cmd(cmd, (u8 *)p, n);
        return;
    }
    bb_begin(cmd);
    while (n-- > 0) {
        put_byte(*p++);
    }
    bb_end();
}

#define BL_PWM_HZ   1000
#define BL_DUTY_MIN 100
#define BL_DUTY_MAX 10000
static u8 bl_level = 255;
static u8 bl_pwm;

static void backlight(u8 level)
{
    if (level && level < 255) {
        u32 duty = (u32)level * level * BL_DUTY_MAX / (255 * 255);
        struct pwm_platform_data pwm = {
            .pwm_aligned_mode = pwm_edge_aligned,
            .pwm_ch_num = pwm_ch0,
            .frequency = BL_PWM_HZ,
            .duty = duty < BL_DUTY_MIN ? BL_DUTY_MIN : duty,
            .h_pin = PIN_BL,
            .l_pin = (u8)-1,
        };
        if (bl_pwm) {
            mcpwm_set_duty(pwm_ch0, pwm.duty);
        } else {
            mcpwm_init(&pwm);
            bl_pwm = 1;
        }
        return;
    }
    if (bl_pwm) {
        gpio_och_disable_output_signal(PIN_BL, OUTPUT_CH_SIGNAL_MC_PWM0_H);
        mcpwm_close(pwm_ch0);
        bl_pwm = 0;
    }
    gpio_direction_output(PIN_BL, level != 0);
}

void lcd_sleep(int on)
{
    if (on) {
        lcd_cmd(0x28, NULL, 0);
        lcd_cmd(0x10, NULL, 0);
        mdelay(60);
        backlight(0);
    } else {
        backlight(bl_level);
        lcd_cmd(0x11, NULL, 0);
        mdelay(5);
        lcd_cmd(0x29, NULL, 0);
    }
}

void lcd_brightness(u8 v)
{
    bl_level = v;
    backlight(v);
}

static const u8 font5x7[64][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14},
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62}, {0x36, 0x49, 0x55, 0x22, 0x50}, {0x00, 0x05, 0x03, 0x00, 0x00},
    {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x08, 0x2A, 0x1C, 0x2A, 0x08}, {0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x00, 0x50, 0x30, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
    {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x36, 0x36, 0x00, 0x00}, {0x00, 0x56, 0x36, 0x00, 0x00},
    {0x00, 0x08, 0x14, 0x22, 0x41}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0x41, 0x22, 0x14, 0x08, 0x00}, {0x02, 0x01, 0x51, 0x09, 0x06},
    {0x32, 0x49, 0x79, 0x41, 0x3E}, {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x01, 0x01}, {0x3E, 0x41, 0x41, 0x51, 0x32},
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
    {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x04, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31},
    {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x7F, 0x20, 0x18, 0x20, 0x7F},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x03, 0x04, 0x78, 0x04, 0x03}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x00, 0x7F, 0x41, 0x41},
    {0x02, 0x04, 0x08, 0x10, 0x20}, {0x41, 0x41, 0x7F, 0x00, 0x00}, {0x04, 0x02, 0x01, 0x02, 0x04}, {0x40, 0x40, 0x40, 0x40, 0x40},
};

int lcd_text_width(int scale, const char *s)
{
    return (int)strlen(s) * 6 * scale;
}

void lcd_text(int x, int y, int scale, u16 fg, u16 bg, const char *s)
{
    u8 row[6 * 8 * 2];
    if (scale < 1) {
        scale = 1;
    }
    if (scale > 8) {
        scale = 8;
    }
    int cw = 6 * scale;
    for (; *s; s++, x += cw) {
        int ch = *s;
        if (ch >= 'a' && ch <= 'z') {
            ch -= 32;
        }
        if (ch < 0x20 || ch > 0x5F) {
            ch = '?';
        }
        const u8 *g = font5x7[ch - 0x20];
        if (x < 0 || x + cw > LCD_W || y < 0 || y + 8 * scale > LCD_H) {
            continue;
        }
        lcd_area(x, y, cw, 8 * scale);
        for (int r = 0; r < 8; r++) {
            for (int c = 0; c < 6; c++) {
                u16 px = (c < 5 && (g[c] >> r) & 1) ? fg : bg;
                for (int k = 0; k < scale; k++) {
                    row[2 * (c * scale + k)] = px >> 8;
                    row[2 * (c * scale + k) + 1] = px;
                }
            }
            for (int k = 0; k < scale; k++) {
                lcd_push(row, cw * 2);
            }
        }
        lcd_done();
    }
}
