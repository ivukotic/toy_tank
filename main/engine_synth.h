#pragma once

#include <stddef.h>
#include <stdint.h>

/* Tank engine and track sound, generated sample by sample in integer maths
 * (the ESP32-C6 has no FPU). No ESP-IDF dependencies. */

#define SYNTH_SAMPLE_RATE 16000
#define SYNTH_GAIN_MAX    32767

typedef struct {
    uint32_t rng;
    uint32_t fire_phase;  /* wraps once per cylinder firing */
    uint32_t body_phase;  /* exhaust resonance */
    uint32_t track_phase; /* wraps once per track link */
    uint32_t ring_phase;  /* metallic ring of a track link */
    int32_t load_q16;     /* smoothed 0..100 */
    int32_t gain;         /* smoothed 0..SYNTH_GAIN_MAX */
    int32_t fire_env;
    int32_t clank_env;
    int32_t noise_lp;
    unsigned cylinder;
} engine_synth_t;

void engine_synth_init(engine_synth_t *s);

/* load: 0 = idling, 1..100 = driving. gain: 0..SYNTH_GAIN_MAX, faded to smoothly. */
void engine_synth_render(engine_synth_t *s, int16_t *out, size_t n, int load, int gain);
