#ifndef PROBE_H
#define PROBE_H
/* The test harness watches writes to one reserved byte of WRAM. This keeps debugging
 * commands out of the game loop. Stable values let one observer measure several cartridge
 * builds. main.c owns the byte and tools/pack.mjs checks that the linked variables end
 * before it. */
#define PROBE_ADDRESS 0xcf00
#ifdef __SDCC
#include <gb/gb.h>
extern volatile uint8_t AT(PROBE_ADDRESS) probe;
#endif
enum {
    FRAME_BEGIN = 0x11, /* After VBlank, before sampling input. */
    FRAME_END = 0x22,   /* All work for this refresh is done. */
    STEP_BEGIN = 0x31,  /* Human controls decoded, CPU decisions still pending. */
    STEP_END = 0x32,    /* All 51 fields valid before drawing the effect. */
    NEXT_SERVE = 0x55,
    MATCH_WON = 0x56,
    STUDIO_VISIBLE = 0x60,
    TITLE_ANIMATING = 0x61,
    TITLE_INTERACTIVE = 0x62,
    SCREEN_LOADING = 0x70, /* Exclude LCD-off screen changes from timings. */
    OPTIONS_VISIBLE = 0x71,
    COURT_VISIBLE = 0x72,
    MODES_VISIBLE = 0x74,
    TITLE_FADING = 0x73
};
#endif
