#include "engine_synth.h"

/* Phase increment per sample for 1 Hz */
#define HZ (UINT32_MAX / SYNTH_SAMPLE_RATE)

#define IDLE_FIRE_HZ 22
#define FULL_FIRE_HZ 80
#define FULL_TRACK_HZ 17

/* Uneven cylinders give the diesel its lumpy idle */
static const uint16_t s_cylinder_level[6] = {32000, 22000, 27000, 18000, 30000, 24000};

/* Parabolic sine approximation, one cycle per 2^32, range about +-32767 */
static int32_t fast_sin(uint32_t phase)
{
    int32_t x = (int32_t)phase >> 16;
    int32_t ax = x < 0 ? -x : x;
    return (x * (32768 - ax)) >> 13;
}

static int32_t white(engine_synth_t *s)
{
    s->rng ^= s->rng << 13;
    s->rng ^= s->rng >> 17;
    s->rng ^= s->rng << 5;
    return (int32_t)s->rng >> 16;
}

/* Linear up to 3/4 of full scale, then compressed 4:1 and finally clipped */
static int32_t soft_clip(int32_t v)
{
    const int32_t knee = 24000;
    if (v > knee) {
        v = knee + (v - knee) / 4;
        return v > 32767 ? 32767 : v;
    }
    if (v < -knee) {
        v = -knee + (v + knee) / 4;
        return v < -32767 ? -32767 : v;
    }
    return v;
}

void engine_synth_init(engine_synth_t *s)
{
    *s = (engine_synth_t){.rng = 0x1F2E3D4C};
}

void engine_synth_render(engine_synth_t *s, int16_t *out, size_t n, int load, int gain)
{
    const int32_t load_target = load << 16;

    for (size_t i = 0; i < n; i++) {
        /* The engine takes about half a second to follow the throttle */
        s->load_q16 += (load_target - s->load_q16) >> 12;
        const uint32_t load_q8 = (uint32_t)s->load_q16 >> 8; /* 0..25600 */

        if (s->gain < gain) {
            s->gain += gain - s->gain < 8 ? gain - s->gain : 8;
        } else if (s->gain > gain) {
            s->gain -= s->gain - gain < 8 ? s->gain - gain : 8;
        }

        const int32_t noise = white(s);
        s->noise_lp += (noise - s->noise_lp) >> 2;

        /* Exhaust: every firing kicks off a decaying low resonance plus a puff
         * of noise. Harmonics keep it audible on a small speaker. */
        const uint32_t fire_inc =
            HZ * IDLE_FIRE_HZ + load_q8 * (HZ * (FULL_FIRE_HZ - IDLE_FIRE_HZ) / 25600);
        const uint32_t fire_prev = s->fire_phase;
        s->fire_phase += fire_inc;
        if (s->fire_phase < fire_prev) {
            s->cylinder = (s->cylinder + 1) % 6;
            s->fire_env = s_cylinder_level[s->cylinder];
            s->body_phase = 0;
        }
        s->fire_env -= s->fire_env >> 7;
        s->body_phase += HZ * 130 + load_q8 * (HZ / 400);
        const int32_t body = fast_sin(s->body_phase) / 2 + fast_sin(s->body_phase * 3) / 3;
        int32_t mix = ((body + s->noise_lp) * (s->fire_env >> 4)) >> 11;

        /* Tracks: link clanks whose rate and loudness follow the speed. The
         * phase only advances while moving, so an idling tank is silent here. */
        const uint32_t track_prev = s->track_phase;
        s->track_phase += load_q8 * (HZ * FULL_TRACK_HZ / 25600);
        if (s->track_phase < track_prev) {
            s->clank_env = 9000 + (int32_t)(load_q8 / 2) + (noise >> 4);
            s->ring_phase = 0;
        }
        s->clank_env -= s->clank_env >> 7;
        s->ring_phase += HZ * 1870;
        const int32_t metal =
            fast_sin(s->ring_phase) / 3 + fast_sin(s->ring_phase / 8 * 13) / 4 + (noise - s->noise_lp) / 4;
        mix += ((metal * (s->clank_env >> 4)) >> 11) / 2;

        /* Steady roar that grows with load */
        mix += (s->noise_lp * (int32_t)(load_q8 >> 4)) >> 13;

        out[i] = (int16_t)((soft_clip(mix) * s->gain) >> 15);
    }
}
