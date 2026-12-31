#pragma once
#include "nvs.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define ESP_BD_ADDR_LEN 6
#define CONFIG_BT_SMP_MAX_BONDS 15
typedef uint8_t esp_bd_addr_t[ESP_BD_ADDR_LEN];
typedef unsigned portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
extern bool in_critical;
#define portENTER_CRITICAL(p) do { assert(!in_critical && !*(p)); *(p) = 1; in_critical = true; } while (0)
#define portEXIT_CRITICAL(p) do { assert(in_critical && *(p)); *(p) = 0; in_critical = false; } while (0)
#define ESP_ERROR_CHECK(e) assert((e) == ESP_OK)
enum { NVS_READWRITE = 1, ESP_BT_STATUS_SUCCESS = 0 };
typedef enum {
    ESP_BT_GAP_CFM_REQ_EVT, ESP_BT_GAP_AUTH_CMPL_EVT,
    ESP_BT_GAP_READ_REMOTE_NAME_EVT, ESP_BT_GAP_REMOVE_BOND_DEV_COMPLETE_EVT
} esp_bt_gap_cb_event_t;
typedef union {
    struct { esp_bd_addr_t bda; } cfm_req;
    struct { esp_bd_addr_t bda; int stat; uint8_t device_name[249]; } auth_cmpl;
    struct { esp_bd_addr_t bda; int stat; uint8_t rmt_name[249]; } read_rmt_name;
    struct { esp_bd_addr_t bda; int status; } remove_bond_dev_cmpl;
} esp_bt_gap_cb_param_t;
typedef enum {
    ESP_A2D_PROF_STATE_EVT, ESP_A2D_CONNECTION_STATE_EVT,
    ESP_A2D_AUDIO_CFG_EVT, ESP_A2D_AUDIO_STATE_EVT
} esp_a2d_cb_event_t;
enum {
    ESP_A2D_CONNECTION_STATE_CONNECTING, ESP_A2D_CONNECTION_STATE_CONNECTED,
    ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_INIT_SUCCESS,
    ESP_A2D_DISC_RSN_NORMAL, ESP_A2D_DISC_RSN_ABNORMAL
};
typedef union {
    struct { int init_state; } a2d_prof_stat;
    struct { esp_bd_addr_t remote_bda; int state, disc_rsn; } conn_stat;
    struct { esp_bd_addr_t remote_bda; } audio_stat, audio_cfg;
} esp_a2d_cb_param_t;

enum {
    ESP_AVRC_TRANS_LABEL_MAX = 15,
    ESP_AVRC_PT_CMD_PLAY = 0x44, ESP_AVRC_PT_CMD_PAUSE = 0x46,
    ESP_AVRC_PT_CMD_FORWARD = 0x4b, ESP_AVRC_PT_CMD_BACKWARD = 0x4c,
    ESP_AVRC_PT_CMD_STATE_PRESSED = 0, ESP_AVRC_PT_CMD_STATE_RELEASED = 1,
    ESP_AVRC_RSP_NOT_IMPL = 8, ESP_AVRC_RSP_ACCEPT = 9, ESP_AVRC_RSP_REJECT = 10
};
typedef enum { ESP_AVRC_CT_CONNECTION_STATE_EVT, ESP_AVRC_CT_PASSTHROUGH_RSP_EVT } esp_avrc_ct_cb_event_t;
typedef union {
    struct { bool connected; esp_bd_addr_t remote_bda; } conn_stat;
    struct { uint8_t tl, key_code, key_state; int rsp_code; } psth_rsp;
} esp_avrc_ct_cb_param_t;
typedef void (*esp_avrc_ct_cb_t)(esp_avrc_ct_cb_event_t, esp_avrc_ct_cb_param_t *);
esp_err_t esp_avrc_ct_init(void);
esp_err_t esp_avrc_ct_register_callback(esp_avrc_ct_cb_t);
esp_err_t esp_avrc_ct_send_passthrough_cmd(uint8_t, uint8_t, uint8_t);

esp_err_t nvs_open(const char *, int, nvs_handle_t *);
int64_t esp_timer_get_time(void);
esp_err_t esp_bt_gap_get_bond_device_list(int *, esp_bd_addr_t *);
esp_err_t esp_bt_gap_ssp_confirm_reply(esp_bd_addr_t, bool);
esp_err_t esp_bt_gap_remove_bond_device(esp_bd_addr_t);
esp_err_t esp_bt_gap_read_remote_name(esp_bd_addr_t);
esp_err_t esp_a2d_sink_connect(esp_bd_addr_t);
esp_err_t esp_a2d_sink_disconnect(esp_bd_addr_t);
