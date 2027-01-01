#include "direct.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_a2dp_api.h"
#include "esp_gap_bt_api.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"

#include "buffer.h"
#include "sbc_format.h"
#ifdef AIRBRIDGE_TUYA
#include "bt_devices.h"
#endif

static void a2dp(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *p)
{
#ifdef AIRBRIDGE_TUYA
    if (!ab_bt_a2dp(event, p)) return;
#endif
    if (event == ESP_A2D_CONNECTION_STATE_EVT) {
        if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
            puts("A2DP connected");
            connected = true;
            pairing = false;
        } else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
            puts("A2DP disconnected");
            playing = false;
            connected = false;
            buffer_format(0, false);
            revision++;
        }
    } else if (event == ESP_A2D_AUDIO_CFG_EVT) {
        esp_a2d_mcc_t *m = &p->audio_cfg.mcc;
#if ESP_IDF_VERSION_MAJOR < 6
        uint8_t cie = m->type == ESP_A2D_MCT_SBC ? m->cie.sbc[0] : 0;
        sbc_format fmt = sbc_from_cie(cie);
        unsigned hz = fmt.hz;
        bool mono = fmt.mono;
#else
        uint8_t f = m->cie.sbc_info.samp_freq;
        bool mono = (m->cie.sbc_info.ch_mode & ESP_A2D_SBC_CIE_CH_MODE_MONO) != 0;
        unsigned hz = m->type != ESP_A2D_MCT_SBC ? 0 :
             (f & ESP_A2D_SBC_CIE_SF_48K) ? 48000 :
             (f & ESP_A2D_SBC_CIE_SF_44K) ? 44100 :
             (f & ESP_A2D_SBC_CIE_SF_32K) ? 32000 : 16000;
#endif
        buffer_format(hz, mono);
#if ESP_IDF_VERSION_MAJOR < 6
        printf("A2DP input: %u Hz %s SBC=0x%02X\n", hz, mono ? "mono" : "stereo", (unsigned)cie);
#else
        printf("A2DP input: %u Hz %s\n", hz, mono ? "mono" : "stereo");
#endif
        revision++;
    } else if (event == ESP_A2D_AUDIO_STATE_EVT) {
        bool start = p->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED;
        if (start == playing) return;
        if (start) {
            buffer_mark_start();
            revision++;
            blocked = false;
        }
        // On SUSPEND let the sender finish queued PCM. Disconnect, a new
        // STARTED event or an explicit stop still cancels immediately.
        playing = start;
        puts(start ? "A2DP started" : "A2DP suspended, draining PCM");
    }
}

static void gap(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *p)
{
    if (event == ESP_BT_GAP_AUTH_CMPL_EVT)
        printf("Bluetooth authentication status=%d\n", p->auth_cmpl.stat);
#ifdef AIRBRIDGE_TUYA
    ab_bt_gap(event, p);
#else
    if (event == ESP_BT_GAP_CFM_REQ_EVT)
        esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, pairing);
#endif
    if (event == ESP_BT_GAP_PIN_REQ_EVT) {
        esp_bt_pin_code_t unused = {0};
        esp_bt_gap_pin_reply(p->pin_req.bda, false, 0, unused);
    }
}

void source_init(void)
{
    int16_t (*ring)[2] = heap_caps_calloc(CAP, sizeof(*ring), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!ring) abort();
    buffer_init(ring);
#ifndef AIRBRIDGE_TUYA
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_BLE));
#endif
    esp_bt_controller_config_t controller = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&controller));
#ifdef AIRBRIDGE_TUYA
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BTDM));
#else
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT));
#endif
    esp_bluedroid_config_t bd = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    bd.ssp_en = true;
    ESP_ERROR_CHECK(esp_bluedroid_init_with_cfg(&bd));
    ESP_ERROR_CHECK(esp_bluedroid_enable());
#ifdef AIRBRIDGE_TUYA
    ab_bt_init();
#endif
    ESP_ERROR_CHECK(esp_bt_gap_set_device_name("AirBridge"));
    esp_bt_cod_t cod = {.major = ESP_BT_COD_MAJOR_DEV_AV, .minor = 5, // Loudspeaker
                        .service = ESP_BT_COD_SRVC_AUDIO | ESP_BT_COD_SRVC_RENDERING};
    ESP_ERROR_CHECK(esp_bt_gap_set_cod(cod, ESP_BT_SET_COD_ALL));
    ESP_ERROR_CHECK(esp_bt_gap_register_callback(gap));
    uint8_t io = ESP_BT_IO_CAP_NONE;
    ESP_ERROR_CHECK(esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &io, sizeof(io)));
    ESP_ERROR_CHECK(esp_a2d_register_callback(a2dp));
    ESP_ERROR_CHECK(esp_a2d_sink_init());
    ESP_ERROR_CHECK(esp_a2d_sink_register_data_callback(buffer_write));
}
