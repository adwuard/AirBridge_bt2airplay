#include "controls.h"
#include "driver/i2c_master.h"
#include <stdio.h>
#include <string.h>

// Optional four-wire SSD1306. Keep all I2C operations out of both audio tasks.
static i2c_master_dev_handle_t screen;
static uint8_t pixels[1025];
static char previous[4][48];
static bool send_bytes(const uint8_t *buf, size_t count)
{
    if (i2c_master_transmit(screen,buf,count,65)==ESP_OK) return true;
    puts("OLED unavailable, continuing without display");
    screen=NULL;
    return false;
}

void oled_start(void)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port=I2C_NUM_0, .sda_io_num=GPIO_NUM_21, .scl_io_num=GPIO_NUM_22,
        .clk_source=I2C_CLK_SRC_DEFAULT,.glitch_ignore_cnt=7,.flags.enable_internal_pullup=true
    };
    i2c_master_bus_handle_t bus;
    if (i2c_new_master_bus(&cfg,&bus)!=ESP_OK) return;
    for (int a=0x3c;a<=0x3d;++a) {
        if (i2c_master_probe(bus,a,30)!=ESP_OK) continue;
        i2c_device_config_t dev = {.dev_addr_length=I2C_ADDR_BIT_LEN_7,
            .device_address=a,.scl_speed_hz=400000};
        if (i2c_master_bus_add_device(bus,&dev,&screen)!=ESP_OK) break;
        static const uint8_t init[]={0,0xae,0xd5,0x80,0xa8,63,0xd3,0,0x40,0x8d,0x14,
            0x20,0,0xa1,0xc8,0xda,0x12,0x81,0x67,0xd9,0xf1,0xdb,0x40,0xa4,0xa6,0x2e};
        send_bytes(init,sizeof(init));
        return;
    }
    i2c_del_master_bus(bus);
    puts("No OLED detected");
}

void oled_show(const screen_info *info)
{
    if (!screen) return;
    char lines[4][48];
    screen_lines(info,lines);
    if (!memcmp(previous,lines,sizeof(lines))) return;
    screen_pixels(lines,pixels+1);
    pixels[0]=0x40;
    static const uint8_t window[]={0,0x21,0,127,0x22,0,7}, on[]={0,0xaf};
    if (send_bytes(window,sizeof(window)) && send_bytes(pixels,sizeof(pixels)) &&
        send_bytes(on,sizeof(on))) memcpy(previous,lines,sizeof(lines));
}
