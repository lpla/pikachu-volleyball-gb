#ifndef TIMING_H
#define TIMING_H

/* The LCD and game clocks differ. At normal speed one refresh takes 154 × 456 T-cycles,
 * and the CPU runs at 4,194,304 T-cycles per second. Reduce the ratio by 16 to get 4389 /
 * 262144 seconds per refresh. Add the numerator times the desired tick rate and keep the
 * remainder after crossing the denominator. The first intervals at 25 Hz last 3, 2, 3, 2,
 * 2 refreshes.
 *
 * Use unsigned long constants. A Game Boy int has only 16 bits. Precompute the increment
 * when the speed changes to avoid a multiply on every frame. */
#define PHASE_LIMIT 262144UL
#define PHASE_INCREMENT(hz) (4389UL * (hz))
#define NORMAL_INCREMENT PHASE_INCREMENT(25)

enum {
    STUDIO_STEPS = 165,
    /* Windows starts loading after 15 steps. The web controller adds 15
     * more. Let the title reach black at step 16, then keep four steps
     * for the voice. The last part plays during the court upload. Starting
     * music() earlier would discard the remaining packets. Keep the link
     * countdown independent of this local transition. */
    SELECTION_STEPS = 20,
    LINK_SELECTION_STEPS = 30,
    FIRST_SERVE_STEPS = 71,
    ROUND_FADE_STEPS = 5,
    LINK_FADE_STEPS = 6,
    NEXT_SERVE_STEPS = 30,
    SLOW_STEPS = 6,
    END_SKIP_STEPS = 70,
    END_STEPS = 211,
    /* The reference menu waits 225 ticks at 25 Hz before starting a demo. */
    TITLE_IDLE_REFRESHES = 538,
    /* The PC court object's countdown starts at 0x384 (00403A65). */
    DEMO_UPDATES = 900
};

#endif
