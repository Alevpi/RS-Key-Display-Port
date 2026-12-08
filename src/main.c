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
#define GRAY  0x8410

static volatile bool touch_event = false;
static bool pressed = false, sensor_seen = false;
static uint16_t tx = 0, ty = 0;
static uint32_t taps = 0;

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

/* Compact 3x5 font: digits and uppercase letters used by the diagnostic UI. */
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
    const char *p=strchr(alphabet,c);if(!p)return;
    const uint8_t *g=glyphs[p-alphabet];
    uint8_t pix[3*5*4];int n=0;
    for(int yy=0;yy<5;yy++)for(int sy=0;sy<s;sy++)
      for(int xx=0;xx<3;xx++)for(int sx=0;sx<s;sx++){
        uint16_t v=(g[xx]&(1<<yy))?color:BLACK;
        pix[n++]=v>>8;pix[n++]=v;
      }
    lcd_window(x,y,x+3*s-1,y+5*s-1);
    gpio_put(LCD_DC,1);gpio_put(LCD_CS,0);spi_write_blocking(LCD_SPI,pix,n);gpio_put(LCD_CS,1);
}
static void text(int x,int y,const char *s,int scale,uint16_t color){
    while(*s){ch(x,y,*s++,scale,color);x+=4*scale;}
}
static void number(int x,int y,uint32_t v){
    char b[12];snprintf(b,sizeof(b),"%lu",(unsigned long)v);text(x,y,b,3,WHITE);
}
static void screen(void) {
    fill(0,0,LCD_W,LCD_H,BLACK);
    text(18,16,"TOUCH TEST",3,CYAN);
    text(18,48,"CST816T I2C",2,WHITE);
    fill(12,72,216,2,GRAY);
    text(18,94,"SENSOR",3,WHITE);
    text(18,118,sensor_seen?"CONNECTED":"WAIT TOUCH",2,sensor_seen?GREEN:RED);
    text(18,160,"STATUS",3,WHITE);
    text(18,184,pressed?"PRESSED":"RELEASED",2,pressed?GREEN:GRAY);
    text(18,224,"X",3,CYAN);number(42,220,tx);
    text(126,224,"Y",3,CYAN);number(150,220,ty);
    text(18,258,"TAPS",2,GRAY);number(68,252,taps);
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
    if(fingers && (event==0||event==2)){if(!pressed)taps++;pressed=true;}
    else if(event==1||!fingers)pressed=false;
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
    absolute_time_t last= get_absolute_time();
    while(true){
        bool update=false;
        if(touch_event){touch_event=false;update=read_touch();}
        if(absolute_time_diff_us(last,get_absolute_time())>30000){
            last=get_absolute_time();
            if(read_touch())update=true;
        }
        if(update)screen();
        sleep_ms(5);
    }
}
