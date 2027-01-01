#include "controls.h"
#include "driver/i2c_master.h"
#include <stdio.h>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include <string.h>

// Optional four-wire SSD1306. Keep all I2C operations out of both audio tasks.
static i2c_master_dev_handle_t screen;
static i2c_master_bus_handle_t bus;
static int64_t probe_at, slide_at;
static unsigned attempts;
static bool visible;
static uint8_t pixels[1025];
static uint8_t *old_frame, *next_frame, *slide_from;
static bool send_bytes(const uint8_t *buf, size_t count)
{
    if (i2c_master_transmit(screen,buf,count,65)==ESP_OK) return true;
    puts("OLED unavailable, continuing without display");
    i2c_master_bus_rm_device(screen);
    screen=NULL;
    visible=false;
    slide_at=0;
    probe_at=esp_timer_get_time()/1000 + 500;
    return false;
}

void oled_start(void)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port=I2C_NUM_0, .sda_io_num=GPIO_NUM_21, .scl_io_num=GPIO_NUM_22,
        .clk_source=I2C_CLK_SRC_DEFAULT,.glitch_ignore_cnt=7,.flags.enable_internal_pullup=true
    };
    if (screen) return;
    if (!bus && i2c_new_master_bus(&cfg,&bus)!=ESP_OK) return;
    oled_retry(esp_timer_get_time()/1000);
}

// The control task owns the bus. Reuse the same bus and PSRAM buffers
// across failed probes, controller resets and interrupted screen writes.
bool oled_retry(int64_t now)
{
    if (!bus || screen || now<probe_at) return false;
    probe_at=now+(attempts<3 ? 500 : attempts<6 ? 2000 : 15000);
    if (attempts<7) ++attempts;
    if (attempts>1 || old_frame) i2c_master_bus_reset(bus);
    for (int a=0x3c;a<=0x3d;++a) {
        if (i2c_master_probe(bus,a,30)!=ESP_OK) continue;
        i2c_device_config_t dev = {.dev_addr_length=I2C_ADDR_BIT_LEN_7,
            .device_address=a,.scl_speed_hz=400000};
        if (!old_frame)
            old_frame=heap_caps_calloc(3,1024,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if (!old_frame || i2c_master_bus_add_device(bus,&dev,&screen)!=ESP_OK) break;
        static const uint8_t init[]={0,0xae,0xd5,0x80,0xa8,63,0xd3,0,0x40,0x8d,0x14,
            0x20,0,0xa1,0xc8,0xda,0x12,0x81,0x67,0xd9,0xf1,0xdb,0x40,0xa4,0xa6,0x2e};
        next_frame=old_frame+1024;
        slide_from=next_frame+1024;
        if (!send_bytes(init,sizeof(init))) return false;
        attempts=0;
        puts("OLED ready 128x64");
        return true;
    }
    if (attempts==1) puts("No OLED detected, retrying");
    return false;
}

bool oled_present(void) { return screen!=NULL; }

// Slide the last visible page out while the next frame comes in. Compute
// positions from elapsed time so slow I2C transfers never extend a transition.
void oled_show(const screen_info *v)
{
    static unsigned previous;
    if (!screen) return;
    unsigned page=v->ui.page+PAGE_COUNT*v->ui.view;
    if (visible && page!=previous && !v->setup) {
        memcpy(slide_from,old_frame,1024);
        slide_at=v->now;
    }
    previous=page;
    screen_render(v,next_frame);
    if (slide_at && v->now-slide_at<210 && v->held_ms<140) {
        int remaining=210-(int)(v->now-slide_at);
        int shift=128-(remaining*remaining*128)/(210*210);
        for (int y=0;y<8;y++) {
            uint8_t *row=next_frame+y*128;
            memmove(row+128-shift,row,shift);
            memcpy(row,slide_from+y*128+shift,128-shift);
        }
    } else slide_at=0;
    // Limit traffic to the changed rectangle. Each SSD1306 page is 8 pixels high.
    int start=0,end=7,lo=0,hi=127;
    if (visible) {
        while (start<=end && !memcmp(old_frame+start*128,next_frame+start*128,128)) start++;
        if (start>end) return;
        while (end>start && !memcmp(old_frame+end*128,next_frame+end*128,128)) end--;
        lo=127; hi=0;
        for (int i=start*128;i<(end+1)*128;i++) if (old_frame[i]!=next_frame[i]) {
            int x=i%128;
            if (x<lo) lo=x;
            if (x>hi) hi=x;
        }
    }
    uint8_t window[]={0,0x21,(uint8_t)lo,(uint8_t)hi,0x22,(uint8_t)start,(uint8_t)end};
    pixels[0]=0x40;
    int used=1;
    for (int i=start;i<=end;i++) {
        memcpy(pixels+used,next_frame+128*i+lo,hi-lo+1);
        used+=hi-lo+1;
    }
    static const uint8_t on[]={0,0xaf};
    if (!send_bytes(window,sizeof window) || !send_bytes(pixels,used)) return;
    if (!visible && !send_bytes(on,sizeof on)) return;
    memcpy(old_frame,next_frame,1024);
    visible=true;
}
