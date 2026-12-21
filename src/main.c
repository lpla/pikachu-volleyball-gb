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

/* GBDK sets __vbl_done in the VBlank handler. The timer and LCD interrupts
 * wake HALT too, so check the flag after each wakeup.
 *
 * Keep IME off through HALT. With EI immediately before HALT, an interrupt
 * already pending at HALT can return to HALT itself. The CPU then sleeps
 * until the next timer tick, losing up to 16,384 T-cycles. A pending
 * interrupt with IME off can fetch the first byte after HALT twice, so
 * make it a harmless NOP. The second NOP lets EI take effect before DI
 * masks interrupts for the flag test. */
// clang-format off
static void frame_sync(void) __naked {
    __asm
        di
        xor a
        ldh (__vbl_done),a
00901$:
        halt
        nop
        ei
        nop
        di
        ldh a,(__vbl_done)
        or a
        jr z,00901$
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
        /* Only draw() changes the court sprites. Avoid a 160-byte OAM DMA
         * on the intervening refreshes. The DMA blocks the audio timer. */
        DISABLE_OAM_DMA;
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
