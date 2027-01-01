#pragma once
#include "qos.h"

// Control task only. The sender only increments counters in raop_stats.
void analytics_tick(const audio_quality *q, bool live, uint32_t payload, int64_t now_ms);
bool analytics_live(char out[49]);
bool analytics_take_final(audio_quality *q, char out[49]);
void analytics_page(unsigned page, const char query[9], char out[256]);
