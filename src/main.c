#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/i2c.h"

#define LCD_SPI spi1
#define LCD_W 240
#define LCD_H 280
#define LCD_YOFF 20
#define LCD_CS 9
#define LCD_DC 8
#define LCD_RST 13
#define LCD_BL 25
#define TP_I2C i2c1
#define TP_ADDR 0x15
#define TP_SDA 6
#define TP_SCL 7
#define TP_INT 21
#define TP_RST 22

#define BLACK 0x0000
#define WHITE 0xFFFF
#define CYAN  0x07FF
#define GREEN 0x07E0
#define RED   0xF800
#define BLUE  0x001F
#define GRAY  0x8410
#define DARK  0x2104
#define YELLOW 0xFFE0

static volatile bool touch_event = false;
static bool pressed = false, sensor_seen = false;
static uint16_t tx = 0, ty = 0;
static char pin_code[9] = {0};
static uint8_t pin_len = 0;
static bool pin_confirmed = false;
static const char *status_text = "ENTER PIN";

static void cmd(uint8_t c) {
    gpio_put(LCD_DC, 0); gpio_put(LCD_CS, 0);
    spi_write_blocking(LCD_SPI, &c, 1); gpio_put(LCD_CS, 1);
}
static void data(const uint8_t *p, size_t n) {
    gpio_put(LCD_DC, 1); gpio_put(LCD_CS, 0);
    spi_write_blocking(LCD_SPI, p, n); gpio_put(LCD_CS, 1);
}
static void lcd_window(int x0, int y0, int x1, int y1) {
    uint8_t d[4];
    cmd(0x2A); d[0]=x0>>8; d[1]=x0; d[2]=x1>>8; d[3]=x1; data(d,4);
    y0 += LCD_YOFF; y1 += LCD_YOFF;
    cmd(0x2B); d[0]=y0>>8; d[1]=y0; d[2]=y1>>8; d[3]=y1; data(d,4);
    cmd(0x2C);
}
static void fill(int x,int y,int w,int h,uint16_t c) {
    if(x<0||y<0||x+w>LCD_W||y+h>LCD_H||w<1||h<1)return;
    lcd_window(x,y,x+w-1,y+h-1);
    uint8_t line[LCD_W*2];
    for(int i=0;i<w;i++){line[2*i]=c>>8;line[2*i+1]=c;}
    gpio_put(LCD_DC,1);gpio_put(LCD_CS,0);
    for(int j=0;j<h;j++)spi_write_blocking(LCD_SPI,line,w*2);
    gpio_put(LCD_CS,1);
}
static void lcd_init(void) {
    gpio_put(LCD_RST,0);sleep_ms(20);gpio_put(LCD_RST,1);sleep_ms(150);
    cmd(0x01);sleep_ms(150);cmd(0x11);sleep_ms(120);
    cmd(0x36);uint8_t a=0x00;data(&a,1);
    cmd(0x3A);a=0x55;data(&a,1);
    cmd(0x21);cmd(0x13);sleep_ms(10);cmd(0x29);sleep_ms(120);
}

/* Compact 3x5 font. */
static const char alphabet[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const uint8_t glyphs[][3]={
 {31,17,31},{0,31,0},{29,21,23},{21,21,31},{7,4,31},
 {23,21,29},{31,21,29},{1,1,31},{31,21,31},{23,21,31},
 {30,5,30},{31,21,10},{31,17,17},{31,17,14},{31,21,17},
 {31,5,1},{31,17,29},{31,4,31},{17,31,17},{8,16,15},
 {31,4,27},{31,16,16},{31,2,31},{31,1,31},{14,17,14},
 {31,5,2},{14,25,30},{31,5,26},{23,21,29},{1,31,1},
 {15,16,15},{7,24,7},{15,16,15},{27,4,27},{3,28,3},{25,21,19}
};
static void ch(int x,int y,char c,int s,uint16_t color) {
    if(c==' '||c==0)return;
    if(c==':'){fill(x+s,y+s,s,s,color);fill(x+s,y+3*s,s,s,color);return;}
    if(c=='-'){fill(x,y+2*s,3*s,s,color);return;}
    if(c=='.'){fill(x+s,y+4*s,s,s,color);return;}
    const char *p=strchr(alphabet,c);if(!p)return;
    const uint8_t *g=glyphs[p-alphabet];
    for(int yy=0;yy<5;yy++)for(int xx=0;xx<3;xx++)
        if(g[xx]&(1<<yy))fill(x+xx*s,y+yy*s,s,s,color);
}
static void text(int x,int y,const char *s,int scale,uint16_t color){
    while(*s){ch(x,y,*s++,scale,color);x+=4*scale;}
}
static void centered_text(int x,int y,int w,const char *s,int scale,uint16_t color) {
    int len=(int)strlen(s);
    int tw=len ? len*4*scale-scale : 0;
    text(x+(w-tw)/2,y,s,scale,color);
}
static void draw_button(int x,int y,int w,int h,const char *label,uint16_t color) {
    fill(x,y,w,h,GRAY);
    fill(x+2,y+2,w-4,h-4,color);
    centered_text(x+2,y+2,w-4,label,3,WHITE);
}
static void draw_pin_display(void) {
    fill(12,43,216,43,GRAY);
    fill(14,45,212,39,DARK);
    for(int i=0;i<8;i++) {
        int cx=31+i*25;
        uint16_t c=i<pin_len?CYAN:GRAY;
        fill(cx-3,61,7,7,c);
    }
}
static void screen(void) {
    fill(0,0,LCD_W,LCD_H,BLACK);
    centered_text(0,12,LCD_W,"ENTER PIN",3,CYAN);
    draw_pin_display();
    centered_text(0,87,LCD_W,status_text,2,pin_confirmed?GREEN:WHITE);
    draw_button(15,111,56,38,"1",BLUE);
    draw_button(92,111,56,38,"2",BLUE);
    draw_button(169,111,56,38,"3",BLUE);
    draw_button(15,155,56,38,"4",BLUE);
    draw_button(92,155,56,38,"5",BLUE);
    draw_button(169,155,56,38,"6",BLUE);
    draw_button(15,199,56,38,"7",BLUE);
    draw_button(92,199,56,38,"8",BLUE);
    draw_button(169,199,56,38,"9",BLUE);
    draw_button(15,243,56,32,"DEL",RED);
    draw_button(92,243,56,32,"0",BLUE);
    draw_button(169,243,56,32,"OK",GREEN);
}
static void add_digit(char digit) {
    if(pin_confirmed){pin_len=0;pin_code[0]=0;pin_confirmed=false;}
    if(pin_len<8){pin_code[pin_len++]=digit;pin_code[pin_len]=0;}
    status_text="ENTER PIN";
}
static void handle_touch(uint16_t x,uint16_t y) {
    /* Touch coordinates are expected in the panel's native 240x280 space. */
    if(y>=111 && y<149) {
        if(x>=15&&x<71)add_digit('1'); else if(x>=92&&x<148)add_digit('2'); else if(x>=169&&x<225)add_digit('3');
    } else if(y>=155 && y<193) {
        if(x>=15&&x<71)add_digit('4'); else if(x>=92&&x<148)add_digit('5'); else if(x>=169&&x<225)add_digit('6');
    } else if(y>=199 && y<237) {
        if(x>=15&&x<71)add_digit('7'); else if(x>=92&&x<148)add_digit('8'); else if(x>=169&&x<225)add_digit('9');
    } else if(y>=243 && y<280) {
        if(x>=15&&x<71) {
            if(pin_len){pin_len--;pin_code[pin_len]=0;}
            pin_confirmed=false;status_text="ENTER PIN";
        } else if(x>=92&&x<148) add_digit('0');
        else if(x>=169&&x<225) {
            if(pin_len>0){pin_confirmed=true;status_text="PIN READY";}
            else status_text="ENTER PIN";
        }
    }
    screen();
}
static void irq(uint gpio,uint32_t events){if(gpio==TP_INT)touch_event=true;}
static bool read_touch(void) {
    uint8_t reg=0x01,d[6];
    int w=i2c_write_blocking(TP_I2C,TP_ADDR,&reg,1,true);
    if(w<0)return false;
    int r=i2c_read_blocking(TP_I2C,TP_ADDR,d,6,false);
    if(r!=6)return false;
    uint8_t fingers=d[1]&0x0F,event=(d[2]>>6)&3;
    tx=((uint16_t)(d[2]&0x0F)<<8)|d[3];
    ty=((uint16_t)(d[4]&0x0F)<<8)|d[5];
    bool was_pressed=pressed;
    pressed=(fingers>0 && event!=1);
    if(pressed && !was_pressed)handle_touch(tx,ty);
    sensor_seen=true;
    return true;
}
static void touch_init(void) {
    i2c_init(TP_I2C,100000);
    gpio_set_function(TP_SDA,GPIO_FUNC_I2C);gpio_set_function(TP_SCL,GPIO_FUNC_I2C);
    gpio_pull_up(TP_SDA);gpio_pull_up(TP_SCL);
    gpio_init(TP_RST);gpio_set_dir(TP_RST,GPIO_OUT);
    gpio_put(TP_RST,0);sleep_ms(10);gpio_put(TP_RST,1);sleep_ms(100);
    gpio_init(TP_INT);gpio_set_dir(TP_INT,GPIO_IN);gpio_pull_up(TP_INT);
    gpio_set_irq_enabled_with_callback(TP_INT,GPIO_IRQ_EDGE_RISE|GPIO_IRQ_EDGE_FALL,true,&irq);
}
int main(void) {
    stdio_init_all();
    gpio_init(LCD_CS);gpio_set_dir(LCD_CS,GPIO_OUT);gpio_put(LCD_CS,1);
    gpio_init(LCD_DC);gpio_set_dir(LCD_DC,GPIO_OUT);gpio_put(LCD_DC,1);
    gpio_init(LCD_RST);gpio_set_dir(LCD_RST,GPIO_OUT);gpio_put(LCD_RST,1);
    gpio_init(LCD_BL);gpio_set_dir(LCD_BL,GPIO_OUT);gpio_put(LCD_BL,1);
    spi_init(LCD_SPI,20000000);
    gpio_set_function(10,GPIO_FUNC_SPI);gpio_set_function(11,GPIO_FUNC_SPI);
    spi_set_format(LCD_SPI,8,SPI_CPOL_0,SPI_CPHA_0,SPI_MSB_FIRST);
    lcd_init();touch_init();screen();
    absolute_time_t last=get_absolute_time();
    while(true) {
        if(touch_event)touch_event=false;
        if(absolute_time_diff_us(last,get_absolute_time())>15000) {
            last=get_absolute_time();
            read_touch();
        }
        sleep_ms(5);
    }
}
