/* Match flow follows gameLoop, startOfNewGame, round and beforeStartOfNextRound in
 * pikavolley.js. Separate simulation ticks from LCD refreshes to make room for video
 * transfers. All timers below count game ticks except phase, which holds a fraction of a
 * tick.
 *
 *   wait_ticks -> rally -> slow -> break_ticks -> next serve
 *                       -> ended -> finish -> title or series result
 *
 * In Classic the winner serves next. Story alternates service. */
/* The renderer and predictor restore bank 1 after every data lookup.
 * Sharing it with the atlas leaves the fixed bank for the hot paths. */
#pragma bank 1
#include <gb/gb.h>
#include "modes.h"
#include "game.h"
#include "round.h"
#include "timing.h"
#include "probe.h"
#include "sound.h"
#include "video.h"
#include "link.h"
#include "sky.h"
#include "front.h"

uint8_t score1, score2, server, wait_ticks, slow, ended, finish, break_ticks;
uint16_t match_seed, demo_left;
static uint8_t match_id = 0;
static uint32_t phase, rate;
enum { HUD_CLEAN, UPDATE_SCORE, SHOW_END };
static uint8_t hud_dirty;
/* slow counts rate ticks left in the entire effect. slow_delay counts
 * down to the next of its six physics steps. Both are set together at
 * the point. Reading the same deadline in demo_frame avoids doing a
 * remainder operation twice per tick on the SM83. */
static uint8_t slow_delay;

static void reset_clock(void) {
    phase = 0;
    rate = hz == 20 ? PHASE_INCREMENT(20) : hz == 25 ? NORMAL_INCREMENT : PHASE_INCREMENT(30);
}

/* All supported rates are below the LCD's 59.7275 Hz, so at most one tick is due. Keep the
 * fractional remainder to avoid drift. */
static uint8_t step_due(void) {
    phase += rate;
    if (phase < PHASE_LIMIT) {
        return 0;
    }
    phase -= PHASE_LIMIT;
    return 1;
}

static void start_music(void) {
    static const uint8_t tracks[MUSIC_COUNT] = {TRACK_PCM, TRACK_GB, TRACK_OFF};
    music(tracks[audio]);
}

/* The original keeps computerWhereToStandBy in the two player objects.
 * Save the seat, not the current CPU's identity. A demo may change both
 * seats. A human seat retains its value without using it. Take the snapshot
 * at the next match boundary so a pause, a win and a manual exit all work.
 * Story, Link and BOTH legs of a paired game use fresh, private players. */
static void reset_players(uint8_t mask) {
    static uint8_t classic_left, classic_right, remember;
    if (remember) {
        classic_left = left.stand;
        classic_right = right.stand;
    }
    new_match(mask, match_seed); /* Reset everything, including both boldness draws. */
    remember = series == CLASSIC && !paired && mask != HUMAN_PAIR;
    if (remember) {
        left.stand = classic_left;
        right.stand = classic_right;
    }
}

void start_match(uint8_t mask) BANKED {
    probe = SCREEN_LOADING;
    /* Use menu timing to vary solo games. The two consoles can spend different amounts of
     * time in the link menu. They need a shared seed even with two human players because
     * some ball contacts use randomness. */
    match_seed = (0x59d5u + idle * 173u + (uint16_t)match_id++ * 1307u) | 1u;
    if (mask == HUMAN_PAIR) {
        match_seed = 0x7135;
    }
    /* Both legs open with the same random draws. */
    if (paired && mask != HUMAN_PAIR) {
        static uint16_t first_seed;
        if (!leg) {
            first_seed = match_seed;
        } else {
            match_seed = first_seed;
        }
    }
    human_right = mask == HUMAN_PAIR ? (play_mode == LINK_SECOND) ^ leg
                  : mask == CPU_BOTH ? leg
                                     : mask == CPU_LEFT;
    reset_players(mask);
    demo_left = mask == CPU_BOTH ? DEMO_UPDATES : 0;
    ended = score1 = score2 = server = finish = pending = slow = break_ticks = 0;
    if (series == STORY) {
        story_opponent(round_index + 1);
        /* CPU opens each round. In the return leg the human opens.
         * Move the already initialized serve without a second RNG draw. */
        server = 1;
        ball.x = COURT_WIDTH - 56;
    }
    hud_dirty = HUD_CLEAN;
    wait_ticks = FIRST_SERVE_STEPS;
    reset_clock();
    field_screen();
    draw();
    if (mask == HUMAN_PAIR) {
        link_begin(play_mode == LINK_FIRST ? CLOCK_OWNER : CLOCK_PEER);
        light(16);
        footer(WAIT_LINK);
    }
    screen = MATCH;
    /* Wait for the offer before P2 plays even one packet of local music. */
    if (mask == HUMAN_PAIR) {
        music(TRACK_OFF);
    } else {
        start_music();
    }
    DISPLAY_ON;
    probe = COURT_VISIBLE;
}

/* A also means up when aiming a smash. B is already a press event when it arrives here
 * from game_frame or the link. */
static void decode(Input *input, uint8_t buttons) {
    input->x = buttons & J_LEFT ? -1 : buttons & J_RIGHT ? 1 : 0;
    input->y = buttons & (J_UP | J_A) ? -1 : buttons & J_DOWN ? 1 : 0;
    input->hit = !!(buttons & J_B);
}

static void prepare_serve(void) {
    wind_step();
    --wait_ticks;
    if (!score1 && !score2) {
        /* drawGameStartMessage scales continuously on the web. Use six sizes and keep
         * 16-tile uploads off the same tick as a palette fade. */
        if (wait_ticks >= 55) {
            light(FIRST_SERVE_STEPS - wait_ticks);
        }
        switch (wait_ticks) {
        case 54:
            banner(START_SMALL);
            break;
        case 47:
            banner(START_2);
            break;
        case 38:
            banner(START_3);
            break;
        case 28:
            banner(START_4);
            break;
        case 18:
            banner(START_5);
            break;
        case 8:
            banner(START_LARGE);
            break;
        case 0:
            banner(HIDE_BANNER);
            break;
        }
    } else {
        /* READY blinks every five ticks and disappears on serve. */
        if (wait_ticks % 5 == 0) {
            banner((wait_ticks / 5) & 1 ? READY_SIGN : HIDE_BANNER);
        } else if (wait_ticks >= 14) {
            light(NEXT_SERVE_STEPS - wait_ticks);
        }
    }
}

static inline uint8_t slow_interval(void) {
    return hz == 20 ? 4 : hz == 25 ? 5 : 6;
}

static void award_point(void) {
    /* A ball landing on your side scores for your opponent. An immediate bounce can change
     * velocity, so use the impact location saved in fx. */
    server = ball.fx < NET_X;
    if (server) {
        ++score2;
    } else {
        ++score1;
    }
    hud_dirty = UPDATE_SCORE;
    if (score1 == goal || score2 == goal) {
        ended = 1;
        declare_winner(server);
        probe = MATCH_WON;
    } else {
        /* Six steps at five per second last 1.2 seconds at any game speed. */
        slow_delay = slow_interval();
        slow = SLOW_STEPS * slow_delay;
    }
}

static void finish_match(void) {
    if (series == STORY || paired) {
        show_result(score1, score2);
    } else if (cpu_mask == HUMAN_PAIR) {
        leave_modes();
    } else if (cpu_mask == CPU_BOTH) {
        boot_screen();
    } else {
        return_to_title();
    }
}

static void play(void) {
    if (wait_ticks) {
        prepare_serve();
        return;
    }
    if (break_ticks) {
        light((break_ticks - 1) * 3);
        if (--break_ticks == 0) {
            /* In Story alternate every point. Keep server as the
             * scorer until the score animation has been displayed. */
            if (series == STORY) {
                server = !((score1 + score2) & 1);
            }
            serve(server);
            probe = NEXT_SERVE;
            wait_ticks = NEXT_SERVE_STEPS;
            footer(CLEAR_FOOTER);
            draw();
        }
        return;
    }
    if (slow) {
        --slow;
        if (--slow_delay) {
            return;
        }
        slow_delay = slow_interval();
        /* The last slow step already belongs to round(). Only the next
         * five ticks belong to afterEndOfRound(). Link transmits inputs,
         * not clocks, so both peers must keep the original six-byte gap
         * when playing against a v0.7.0 cartridge. */
        if (!slow) {
            break_ticks = link_role ? LINK_FADE_STEPS : ROUND_FADE_STEPS;
        }
    }
    wind_step();
    if (!link_role) {
        pad = (held & ~J_B) | pending;
        pending = 0;
        pad2 = pad;
    }
    /* DECIDE writes all three CPU input fields before MOVE. Only human players need their
     * buttons decoded. */
    if (!(cpu_mask & CPU_LEFT)) {
        decode(&in1, pad);
    }
    if (!(cpu_mask & CPU_RIGHT)) {
        decode(&in2, pad2);
    }
    probe = STEP_BEGIN;
    step();
    probe = STEP_END;

    if (effects) {
        if (voice_sound) {
            sample(voice_sound);
        }
        if (sound) {
            sample(sound);
        }
    }
    draw();
    advance_flash();

    /* The end animation still runs the engine. Neither a bounce here nor a second bounce
     * in slow motion should award another point. */
    if (ended) {
        ++finish;
        /* Story and two-leg games have their own result screens. Move
         * on as soon as the original allows skipping the celebration. */
        if (finish >= END_STEPS ||
            (finish >= END_SKIP_STEPS && (series == STORY || paired || ((pad | pad2) & J_B)))) {
            finish_match();
        }
        return;
    }
    /* The continuous-rally test sets goal to zero before the first
     * tick. All games started from the menu have a positive target. */
    if (goal && on_floor && !slow && !break_ticks) {
        award_point();
    }
}

/* Deferred work. At match point the score and the first end banner use separate refreshes.
 * Collision detection takes priority. */
static void free_frame(void) {
    if (paused) {
        return;
    }
    if (hud_dirty == UPDATE_SCORE) {
        points(server, server ? score2 : score1);
        if (ended) {
            if (!paired) {
                /* In solo Classic the title calls the human P1, even on
                 * the right. Link and the demo still number the seats. */
                uint8_t second = server ^ (cpu_mask == CPU_LEFT && series == CLASSIC);
                footer(second ? RIGHT_WINS : LEFT_WINS);
            }
        }
        hud_dirty = ended ? SHOW_END : HUD_CLEAN;
        return;
    }
    if (hud_dirty == SHOW_END) {
        banner(END_LARGE);
        hud_dirty = HUD_CLEAN;
        return;
    }
    if (ended) {
        if (finish == 15) {
            banner(END_2);
            return;
        }
        if (finish == 30) {
            banner(END_3);
            return;
        }
        if (finish == 50) {
            banner(END_SMALL);
            return;
        }
    }
    beach_step();
}

static uint8_t showing_tip;

static void toggle_pause(void) {
    paused = !paused;
    hold_audio(paused);
    message_light(paused);
    pending = 0;
    if (paused) {
        showing_tip = 0;
        show_pause(0);
    } else {
        footer(CLEAR_FOOTER);
    }
}

static void link_frame(void) {
    if (edge & J_SELECT) {
        leave_modes();
        return;
    }
    /* Keep exchanging inputs while paused. Otherwise P2 has no clock with which to request
     * a resume. */
    pending |= edge & (J_A | J_B | J_UP | J_START);
    switch (exchange(step_due())) {
    case WAITING:
        if (link_status == CONNECTED) {
            free_frame();
        }
        return;
    case LINK_READY:
        reset_clock();
        footer(CLEAR_FOOTER);
        if (paired) {
            mark_score();
        }
        start_music();
        return;
    case LINK_LOST:
        message_light(1);
        if (paired) {
            clear_marker();
        }
        footer(LOST_LINK);
        hold_audio(1);
        return;
    case INPUT_PAIR:
        if ((pad | pad2) & J_START) {
            if (ended) {
                finish_match();
            } else {
                toggle_pause();
            }
        } else if (!paused) {
            play();
        }
        return;
    }
}

/* PC 00403B05 decrements before dispatching the current phase. Its
 * last update goes straight to the studio. Serve preparation and fades
 * count. A slow-motion update takes 200 ms (00403B53), so the extra
 * rate ticks used to wait for it must leave the countdown alone.
 * Keeping this path separate also keeps the counter out of solo rallies. */
static void demo_frame(void) {
    if (!step_due()) {
        free_frame();
        return;
    }
    if (demo_left && (!slow || slow_delay == 1) && !--demo_left) {
        boot_screen();
        return;
    }
    play();
}

/* A near call from fixed ROM. The main loop keeps bank 1 selected. */
void game_frame(void) {
    if (link_role) {
        link_frame();
        return;
    }
    if ((edge & J_SELECT) && (paused || ended || cpu_mask == CPU_BOTH)) {
        if (series == STORY || paired) {
            leave_modes();
        } else {
            return_to_title();
        }
        return;
    }
    if (edge & J_START) {
        if (ended) {
            finish_match();
        } else if (cpu_mask == CPU_BOTH) {
            leave_modes();
        } else {
            toggle_pause();
        }
        return;
    }
    if (paused) {
        /* Help is local to solo play. Never queue its A/B for the
         * next simulation step. START and SELECT still work above. */
        if ((edge & J_A) || (showing_tip && (edge & J_B))) {
            showing_tip = !showing_tip;
            show_pause(showing_tip);
        }
        return;
    }
    if (cpu_mask == CPU_BOTH) {
        if (edge & (J_B | J_A)) {
            leave_modes();
        } else {
            demo_frame();
        }
        return;
    }
    if (!wait_ticks && !break_ticks) {
        pending |= edge & (J_A | J_B | J_UP);
    }
    if (step_due()) {
        play();
    } else {
        free_frame();
    }
    /* The audio interrupt can move the main poll by a few scanlines.
     * Sample B once more after rendering, while a one-refresh smash
     * still overlaps this frame. Only latch it for the NEXT step.
     * A held button already sampled by main must not cause another
     * smash. Link and pause return above and own their own controls. */
    if (!(held & J_B) && !ended && !wait_ticks && !break_ticks) {
        pending |= joypad() & J_B;
    }
}
