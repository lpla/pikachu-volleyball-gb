#ifndef BEACH_H
#define BEACH_H
#include <stdint.h>

/* cloudAndWaveEngine from cloud_and_wave.js (FUN_00404770). Wave height and cloud size
 * advance once per game tick. Cloud size cycles in eleven ticks. The wave climbs two units
 * per tick and recedes by one. The web game adds 0..2 units of ripple per column. Here the
 * ripple is baked into the six tiles for each wave height. */
typedef struct {
    int8_t height; /* -39..32, including the time spent below the bottom edge. */
    int8_t velocity;
    uint8_t cloud_phase; /* 0..10. */
    uint8_t seed;
} Beach;

static inline void beach_reset(Beach *beach) {
    beach->height = 0;
    beach->velocity = 2;
    beach->cloud_phase = 0;
    beach->seed = 17;
}

static inline void beach_advance(Beach *beach) {
    if (++beach->cloud_phase == 11) {
        beach->cloud_phase = 0;
    }
    beach->height += beach->velocity;
    /* A rising wave moves by two. Only 33 and 34 can cross the crest. Testing for
     * equality also avoids a signed comparison on the SM83. */
    if (beach->height == 33 || beach->height == 34) {
        beach->height = 32;
        beach->velocity = -1;
    } else if (beach->height < 0 && beach->velocity < 0) {
        /* Vary the delay before the next wave. Keep this byte generator separate from rng
         * in physics.c. The CPU player's decisions must never depend on when the renderer
         * had time to catch up. */
        beach->seed = (uint8_t)(beach->seed * 5 + 1);
        beach->velocity = 2;
        beach->height = -(int8_t)(beach->seed % 40u);
    }
}

/* Round 33 visible heights to nine sets of tiles. Below zero, hold the foam at the edge. */
static inline uint8_t wave_pattern(const Beach *beach) {
    return beach->height < 0 ? 0 : (uint8_t)(beach->height + 2) >> 2;
}

static inline uint8_t cloud_pattern(const Beach *beach) {
    /* sizeDiff = 5 - abs(phase - 5). Widths are 18, 20 and 22 pixels. */
    static const uint8_t pattern[] = {0, 0, 1, 1, 2, 2, 2, 1, 1, 0, 0};
    return pattern[beach->cloud_phase];
}
#endif
