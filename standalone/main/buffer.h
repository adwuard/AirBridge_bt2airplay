#pragma once
#include <stdint.h>
#include <stdbool.h>
#define CAP (1u << 19)        // 2 MiB of stereo PCM, allocated in PSRAM.
#define TARGET_MS 1200u
#define PAGE_FRAMES 1024u     // Two 4 KiB working pages in internal RAM.
void buffer_init(int16_t (*frames)[2]);
void buffer_format(unsigned rate, bool single);
void buffer_mark_start(void);
void source_begin(void);
// Sender only, once before the first PCM read after paired RAOP silence.
void source_pair_preroll(unsigned packets);
unsigned source_target_ms(void);
void buffer_write(const uint8_t *pcm, uint32_t len);
unsigned source_frames(void);
unsigned source_take_peak(void);
unsigned pcm_peak(const uint8_t *samples, uint32_t bytes);
