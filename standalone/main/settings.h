#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "nvs.h"

// Keep the original NVS network blob layout for deployed boards.
typedef struct { uint8_t ssid[32], pass[64]; } network;
typedef struct { char id[13], name[80]; } saved_speaker;
// Single output uses left only. Both slots are saved in the same NVS record.
typedef struct { saved_speaker left, right; } destination;
typedef struct {
    char ap_password[17], web_code[5], uuid[37];
} identity_t;

extern identity_t device;
esp_err_t load_identity(nvs_handle_t store, bool *new_code);
bool load_network(nvs_handle_t store, network *cfg);
bool save_network(nvs_handle_t store, const char *ssid, const char *password);
bool load_destination(nvs_handle_t store, destination *out);
bool save_destination(nvs_handle_t store, const destination *cfg);
bool save_speaker(nvs_handle_t store, const char *id, const char *room);
void load_room(nvs_handle_t store, char room[80]);

// Accessed only on the single HTTP server task.
typedef struct { unsigned failures; int64_t until; } login_guard;
enum login_result { LOGIN_OK, LOGIN_DENIED, LOGIN_WAIT };
enum login_result check_code(login_guard *guard, const char *value, int64_t now_ms);
