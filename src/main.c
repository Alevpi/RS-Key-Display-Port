#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"

#define LCD_SPI spi1
#define PIN_LCD_SCK  10
#define PIN_LCD_MOSI 11
#define PIN_LCD_CS    9
#define PIN_LCD_DC    8
#define PIN_LCD_RST  13
#define PIN_LCD_BL   25

#define LCD_WIDTH  240
#define LCD_HEIGHT 280
#define LCD_Y_OFFSET 20

static inline void lcd_select(void) { gpio_put(PIN_LCD_CS, 0); }
static inline void lcd_deselect(void) { gpio_put(PIN_LCD_CS, 1); }

static void lcd_write_cmd(uint8_t cmd) {
    gpio_put(PIN_LCD_DC, 0);
    lcd_select();
    spi_write_blocking(LCD_SPI, &cmd, 1);
    lcd_deselect();
}

static void lcd_write_data(const uint8_t *data, size_t len) {
    gpio_put(PIN_LCD_DC, 1);
    lcd_select();
    spi_write_blocking(LCD_SPI, data, len);
    lcd_deselect();
}

static void lcd_write_data_byte(uint8_t value) {
    lcd_write_data(&value, 1);
}

static void lcd_init(void) {
    gpio_put(PIN_LCD_RST, 0);
    sleep_ms(20);
    gpio_put(PIN_LCD_RST, 1);
    sleep_ms(150);

    lcd_write_cmd(0x01); // Software reset
    sleep_ms(150);
    lcd_write_cmd(0x11); // Sleep out
    sleep_ms(120);

    const uint8_t madctl = 0x00; // RGB, portrait; adjust after first visual test if needed
    lcd_write_cmd(0x36);
    lcd_write_data_byte(madctl);

    const uint8_t colmod = 0x55; // RGB565
    lcd_write_cmd(0x3A);
    lcd_write_data_byte(colmod);

    lcd_write_cmd(0x21); // Display inversion on (common for this panel family)
    lcd_write_cmd(0x13); // Normal display mode
    sleep_ms(10);
    lcd_write_cmd(0x29); // Display on
    sleep_ms(120);
}

static void lcd_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint16_t ys = y0 + LCD_Y_OFFSET;
    uint16_t ye = y1 + LCD_Y_OFFSET;
    uint8_t data[4];

    lcd_write_cmd(0x2A); // Column address set
    data[0] = x0 >> 8; data[1] = x0 & 0xff;
    data[2] = x1 >> 8; data[3] = x1 & 0xff;
    lcd_write_data(data, sizeof(data));

    lcd_write_cmd(0x2B); // Row address set
    data[0] = ys >> 8; data[1] = ys & 0xff;
    data[2] = ye >> 8; data[3] = ye & 0xff;
    lcd_write_data(data, sizeof(data));

    lcd_write_cmd(0x2C); // Memory write
}

static void lcd_fill(uint16_t color) {
    lcd_set_window(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    gpio_put(PIN_LCD_DC, 1);
    lcd_select();

    uint8_t line[LCD_WIDTH * 2];
    for (int x = 0; x < LCD_WIDTH; ++x) {
        line[x * 2] = color >> 8;
        line[x * 2 + 1] = color & 0xff;
    }

    for (int y = 0; y < LCD_HEIGHT; ++y) {
        spi_write_blocking(LCD_SPI, line, sizeof(line));
    }
    lcd_deselect();
}

int main(void) {
    stdio_init_all();

    gpio_init(PIN_LCD_CS);  gpio_set_dir(PIN_LCD_CS, GPIO_OUT);  gpio_put(PIN_LCD_CS, 1);
    gpio_init(PIN_LCD_DC);  gpio_set_dir(PIN_LCD_DC, GPIO_OUT);  gpio_put(PIN_LCD_DC, 1);
    gpio_init(PIN_LCD_RST); gpio_set_dir(PIN_LCD_RST, GPIO_OUT); gpio_put(PIN_LCD_RST, 1);
    gpio_init(PIN_LCD_BL);  gpio_set_dir(PIN_LCD_BL, GPIO_OUT);  gpio_put(PIN_LCD_BL, 1);

    spi_init(LCD_SPI, 20 * 1000 * 1000);
    gpio_set_function(PIN_LCD_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_LCD_MOSI, GPIO_FUNC_SPI);
    spi_set_format(LCD_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    sleep_ms(50);
    lcd_init();

    // Four solid bands make RGB/BGR order and panel offsets easy to diagnose.
    lcd_set_window(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    const uint16_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
    gpio_put(PIN_LCD_DC, 1);
    lcd_select();
    uint8_t line[LCD_WIDTH * 2];
    for (int y = 0; y < LCD_HEIGHT; ++y) {
        uint16_t color = colors[(y * 4) / LCD_HEIGHT];
        for (int x = 0; x < LCD_WIDTH; ++x) {
            line[x * 2] = color >> 8;
            line[x * 2 + 1] = color & 0xff;
        }
        spi_write_blocking(LCD_SPI, line, sizeof(line));
    }
    lcd_deselect();

    while (true) {
        sleep_ms(1000);
    }
}
