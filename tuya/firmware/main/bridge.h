#pragma once
#include "direct.h"
#include "settings.h"

#define AB_SPEAKERS 12
#define AB_DP_MAX 255
void ab_cloud_init(void);
const char *ab_cloud_setup_name(void);
void ab_cloud_start(void);
void ab_cloud_tick(int64_t now);
void ab_cloud_reset(void);
void ab_dp_init(nvs_handle_t store);
void ab_dp_tick(int64_t now, unsigned pair_seconds);
void ab_dp_receive(const char *text);
void ab_dp_refresh(void);
void ab_dp_flush(void);
bool ab_report(unsigned id, const char *value);
int ab_scan(speaker_t out[AB_SPEAKERS]);
