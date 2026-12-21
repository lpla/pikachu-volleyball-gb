/* Three clocks drive the game.
 *   * frame_sync waits for the LCD so we can sample the controls once per refresh.
 *   * match.c and front.c advance game logic and menus at their own rates.
 *   * sound.c feeds one packet to the wave channel on each TIMA overflow.
 *
 * Follow a smash from game_frame to play, step, CONTACT in player.inc, draw, and finally
 * objects.s. The markers in probe.h let an emulator follow the same path. */
#include <gb/gb.h>
#include "game.h"
#include "probe.h"
#include "front.h"
#include "sound.h"

/* See tests/sameboy.c. This byte is separate from the match state. */
volatile uint8_t AT(PROBE_ADDRESS) probe;
uint8_t play_mode, goal, hz, audio, screen, paused;
uint8_t held, edge, pending, pad;
uint16_t idle;

/* The audio timer also wakes HALT. Read the VBlank flag with interrupts masked so VBlank
 * cannot slip between testing the flag and going to sleep. EI takes effect after the
 * following instruction. GBDK updates __vbl_done in its VBlank handler. */
// clang-format off
static void frame_sync(void) __naked {
    __asm
        xor a
        ldh (__vbl_done),a
00901$:
        di
        ldh a,(__vbl_done)
        or a
        jr nz,00902$
        ei
        halt
        nop
        jr 00901$
00902$:
        ei
        ret
    __endasm;
}
// clang-format on

void main(void) {
    uint8_t previous = 0;
    SWITCH_ROM(1); /* The renderer expects the atlas at $4000. */
    BGP_REG = 0xe4;
    OBP0_REG = OBP1_REG = 0xe0;
    SPRITES_8x8;
    SHOW_BKG;
    HIDE_WIN;
    goal = 15;
    hz = 25;
    play_mode = HUMAN_LEFT;
    audio = ALL_AUDIO;
    init_audio();
    boot_screen();

    for (;;) {
        frame_sync();
        probe = FRAME_BEGIN;
        held = joypad();
        edge = held & ~previous;
        previous = held;
        if (screen == MENU) {
            options_frame();
        } else if (screen == MATCH) {
            game_frame();
        } else {
            front_frame();
            /* We are back in fixed ROM. Loading the court can now switch banks without
             * paging out the title code under our feet. */
            if (transition == OPEN_OPTIONS) {
                options_screen();
            } else if (transition >= START_WITH_MASK) {
                start_match(transition - START_WITH_MASK);
            }
            transition = NO_REQUEST;
        }
        probe = FRAME_END;
    }
}
