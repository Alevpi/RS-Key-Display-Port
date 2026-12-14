#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"

#define LCD_W 240
#define LCD_H 280
#define LCD_Y_OFFSET 20
#define LCD_SPI spi1
#define LCD_SCK 10
#define LCD_MOSI 11
#define LCD_CS 9
#define LCD_DC 8
#define LCD_RST 13
#define LCD_BL 25
#define TP_I2C i2c1
#define TP_SDA 6
#define TP_SCL 7
#define TP_RST 22
#define TP_INT 21
#define TP_ADDR 0x15

static uint8_t frame[LCD_W * LCD_H * 2];

static const uint8_t font[39][7] = {
 {0,0,0,0,0,0,0}, /* space */
 {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
 {7,2,2,2,18,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14}, {4,4,4,31,4,4,4}, {0,0,0,0,0,0,0}
};

static int font_index(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c == ' ') return 0;
    if (c >= 'A' && c <= 'Z') return 1 + c - 'A';
    if (c >= '0' && c <= '9') return 27 + c - '0';
    if (c == ':') return 37;
    if (c == '-') return 38;
    return 0;
}

static void pixel(int x, int y, uint16_t color) {
    if (x < 0 || x >= LCD_W || y < 0 || y >= LCD_H) return;
    size_t i = ((size_t)y * LCD_W + (size_t)x) * 2;
    frame[i] = (uint8_t)(color >> 8);
    frame[i + 1] = (uint8_t)color;
}

static void text_at(int x, int y, const char *s, int scale, uint16_t color) {
    while (*s) {
        const uint8_t *g = font[font_index(*s++)];
        for (int row = 0; row < 7; row++) {
            for (int col = 0; col < 5; col++) {
                if (g[row] & (1u << (4 - col))) {
                    for (int sy = 0; sy < scale; sy++)
                        for (int sx = 0; sx < scale; sx++)
                            pixel(x + col * scale + sx, y + row * scale + sy, color);
                }
            }
        }
        x += 6 * scale;
    }
}

static void lcd_command(uint8_t cmd, const uint8_t *data, size_t len) {
    gpio_put(LCD_CS, 0);
    gpio_put(LCD_DC, 0);
    spi_write_blocking(LCD_SPI, &cmd, 1);
    if (len) {
        gpio_put(LCD_DC, 1);
        spi_write_blocking(LCD_SPI, data, len);
    }
    gpio_put(LCD_CS, 1);
}

static void lcd_window(void) {
    const uint16_t x0 = 0, x1 = LCD_W - 1;
    const uint16_t y0 = LCD_Y_OFFSET, y1 = LCD_Y_OFFSET + LCD_H - 1;
    uint8_t b[4];
    gpio_put(LCD_CS, 0);
    gpio_put(LCD_DC, 0);
    uint8_t cmd = 0x2A;
    spi_write_blocking(LCD_SPI, &cmd, 1);
    b[0] = x0 >> 8; b[1] = x0; b[2] = x1 >> 8; b[3] = x1;
    gpio_put(LCD_DC, 1); spi_write_blocking(LCD_SPI, b, 4);
    gpio_put(LCD_DC, 0); cmd = 0x2B; spi_write_blocking(LCD_SPI, &cmd, 1);
    b[0] = y0 >> 8; b[1] = y0; b[2] = y1 >> 8; b[3] = y1;
    gpio_put(LCD_DC, 1); spi_write_blocking(LCD_SPI, b, 4);
    gpio_put(LCD_DC, 0); cmd = 0x2C; spi_write_blocking(LCD_SPI, &cmd, 1);
    gpio_put(LCD_DC, 1);
    spi_write_blocking(LCD_SPI, frame, sizeof(frame));
    gpio_put(LCD_CS, 1);
}

static void lcd_init(void) {
    gpio_init(LCD_CS); gpio_set_dir(LCD_CS, GPIO_OUT); gpio_put(LCD_CS, 1);
    gpio_init(LCD_DC); gpio_set_dir(LCD_DC, GPIO_OUT); gpio_put(LCD_DC, 0);
    gpio_init(LCD_RST); gpio_set_dir(LCD_RST, GPIO_OUT); gpio_put(LCD_RST, 1);
    gpio_init(LCD_BL); gpio_set_dir(LCD_BL, GPIO_OUT); gpio_put(LCD_BL, 0);
    gpio_put(LCD_RST, 0); sleep_ms(10); gpio_put(LCD_RST, 1); sleep_ms(150);
    lcd_command(0x01, NULL, 0); sleep_ms(150);
    lcd_command(0x11, NULL, 0); sleep_ms(120);
    const uint8_t madctl = 0x08; /* Match the RS-Key ST7789 BGR panel configuration. */ lcd_command(0x36, &madctl, 1);
    lcd_command(0x21, NULL, 0); /* board config: inverted colors */
    const uint8_t format = 0x55; lcd_command(0x3A, &format, 1);
    sleep_ms(10); lcd_command(0x13, NULL, 0); sleep_ms(10);
    lcd_command(0x29, NULL, 0); sleep_ms(120);
    gpio_put(LCD_BL, 1);
}

static bool read_touch(uint8_t raw[6]) {
    uint8_t reg = 0x01;
    int w = i2c_write_blocking(TP_I2C, TP_ADDR, &reg, 1, true);
    if (w != 1) return false;
    int r = i2c_read_blocking(TP_I2C, TP_ADDR, raw, 6, false);
    return r == 6;
}

int main(void) {
    stdio_init_all();

    spi_init(LCD_SPI, 20000000);
    gpio_set_function(LCD_SCK, GPIO_FUNC_SPI);
    gpio_set_function(LCD_MOSI, GPIO_FUNC_SPI);
    spi_set_format(LCD_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    i2c_init(TP_I2C, 100000);
    gpio_set_function(TP_SDA, GPIO_FUNC_I2C);
    gpio_set_function(TP_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(TP_SDA);
    gpio_pull_up(TP_SCL);
    gpio_init(TP_INT); gpio_set_dir(TP_INT, GPIO_IN); gpio_pull_up(TP_INT);
    gpio_init(TP_RST); gpio_set_dir(TP_RST, GPIO_OUT);
    gpio_put(TP_RST, 0); sleep_ms(10); gpio_put(TP_RST, 1); sleep_ms(100);

    lcd_init();

    while (true) {
        uint8_t raw[6] = {0};
        bool i2c_ok = read_touch(raw);
        bool int_low = !gpio_get(TP_INT);
        uint8_t fingers = raw[1] & 0x0F;
        uint8_t event = (raw[2] >> 6) & 0x03;
        uint16_t x = ((uint16_t)(raw[2] & 0x0F) << 8) | raw[3];
        uint16_t y = ((uint16_t)(raw[4] & 0x0F) << 8) | raw[5];
        bool valid = i2c_ok && fingers != 0 && event != 1 && x < LCD_W && y < LCD_H;

        memset(frame, 0, sizeof(frame));
        char line[48];
        text_at(4, 8, "BUILD 028 TOUCH", 2, 0xFFFF);
        snprintf(line, sizeof(line), "I2C %s INT %s", i2c_ok ? "OK" : "ERROR", int_low ? "LOW" : "HIGH");
        text_at(4, 34, line, 2, 0x07FF);
        snprintf(line, sizeof(line), "RAW %02X %02X %02X", raw[0], raw[1], raw[2]);
        text_at(4, 60, line, 2, 0xFFFF);
        snprintf(line, sizeof(line), "RAW %02X %02X %02X", raw[3], raw[4], raw[5]);
        text_at(4, 86, line, 2, 0xFFFF);
        snprintf(line, sizeof(line), "FINGER %u EVENT %u", fingers, event);
        text_at(4, 112, line, 2, 0xFFFF);
        snprintf(line, sizeof(line), "X %03u Y %03u", x, y);
        text_at(4, 138, line, 2, 0xFFFF);
        text_at(4, 164, valid ? "TOUCH VALID" : "NO VALID TOUCH", 2, valid ? 0x07E0 : 0xF800);
        text_at(4, 194, "TAP SCREEN", 2, 0xFFFF);
        if (valid) {
            for (int d = -7; d <= 7; d++) {
                pixel(x + d, y, 0xF800);
                pixel(x, y + d, 0xF800);
            }
        }
        lcd_window();
        sleep_ms(100);
    }
}
