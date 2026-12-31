// One Waveshare WS2812 on IO27. Never called from the A2DP or audio transport task.
#include "status_led.h"
#if AB04_RGB
#include "driver/rmt_tx.h"
#include "esp_log.h"

static rmt_channel_handle_t channel;
static rmt_encoder_handle_t encoder;
static rmt_symbol_word_t frame[25];
static bool disabled;
static uint32_t current = UINT32_MAX;

static bool start(void) {
    const rmt_tx_channel_config_t cfg = {
        .gpio_num = 27, .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10000000, .mem_block_symbols = 64, .trans_queue_depth = 1
    };
    const rmt_copy_encoder_config_t copy = {};
    if (rmt_new_tx_channel(&cfg,&channel) != ESP_OK) return false;
    if (rmt_new_copy_encoder(&copy,&encoder) == ESP_OK) {
        if (rmt_enable(channel) == ESP_OK) return true;
        rmt_del_encoder(encoder);
    }
    rmt_del_channel(channel);
    channel = NULL;
    return false;
}
void status_light(uint32_t rgb) {
    if (disabled || current == rgb) return;
    if (!channel && !start()) goto unavailable;
    uint32_t grb = ((rgb & 0xff00) << 8) | ((rgb >> 8) & 0xff00) | (rgb & 0xff);
    for (int i=0;i<24;i++) {
        bool one = (grb & (1u << (23-i))) != 0;
        frame[i] = (rmt_symbol_word_t){.level0=1, .duration0=one?8:4, .level1=0, .duration1=one?5:9};
    }
    frame[24] = (rmt_symbol_word_t){.duration0=1600,.duration1=1600};
    const rmt_transmit_config_t once = {.loop_count=0};
    if (rmt_transmit(channel,encoder,frame,sizeof(frame),&once)!=ESP_OK ||
        rmt_tx_wait_all_done(channel,30)!=ESP_OK) goto unavailable;
    current=rgb;
    return;
unavailable:
    disabled=true;
    ESP_LOGW("AB04","RGB unavailable, continuing without indicator");
}
#else
void status_light(uint32_t rgb) { (void)rgb; }
#endif
