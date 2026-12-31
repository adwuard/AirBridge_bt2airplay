#pragma once
#include <stdbool.h>
#include <stdint.h>

#define AB_BT_MAX 8
typedef struct {
    char id[13], name[64];
    bool connected;
} ab_bt_entry;

// Main loop only. Command success means the stack accepted the request.
void ab_bt_tick(int64_t now_ms);
unsigned ab_bt_list(ab_bt_entry out[AB_BT_MAX]);
bool ab_bt_auto(void);
bool ab_bt_set_auto(bool enabled);
bool ab_bt_command(const char *action, const char *id);

// AVRCP passthrough targets the current audio source. Poll on the control
// task until the matching RELEASE has been queued or the link has gone away.
typedef enum { AB_KEY_PREV, AB_KEY_PLAY, AB_KEY_PAUSE, AB_KEY_NEXT } ab_media_key;
typedef enum { AB_KEY_PENDING, AB_KEY_SENT, AB_KEY_UNSUPPORTED, AB_KEY_FAILED } ab_key_result;
bool ab_bt_media_ready(void);
ab_key_result ab_bt_media_press(ab_media_key key);
ab_key_result ab_bt_media_poll(void);

#ifdef AIRBRIDGE_TUYA
#ifdef AB_BT_TEST
#include "bt_fake.h"
#else
#include "esp_a2dp_api.h"
#include "esp_gap_bt_api.h"
#endif
// Called by source.c. Only accepted A2DP events may change the PCM pipeline.
void ab_bt_init(void);
void ab_bt_gap(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *p);
bool ab_bt_a2dp(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *p);
#endif
