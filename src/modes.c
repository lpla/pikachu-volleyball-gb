/* Results and progression. Keep physical sides separate from people:
 * the scoreboard follows the court, the total follows the player. */
#pragma bank 122
#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/metasprites.h>
#include <string.h>
#include "game.h"
#include "modes.h"
#include "language.h"
#include "probe.h"
#include "front.h"
#include "sound.h"
#include "link.h"
#include "sky.h"
#include "labels.inc"

uint8_t series, round_index, beach_id, mode_page;
uint8_t human_total, opponent_total;
uint8_t two_legs, paired, leg, human_right;
static uint8_t first_mask, saved_hz, saved_audio, saved_effects, spin;
static const uint8_t beaches[STORY_LENGTH] = {DAWN, NOON, SUNSET, DUSK, NIGHT};

/* The top four rows use 80 picture tiles. The remaining 176 are a
 * language-specific alphabet. tools/modes.mjs emits its first 14 entries
 * in this order to draw scores up to 30 directly. */
enum { SPACE = 80, ZERO, ARROW_TILE = ZERO + 10, DASH, SLASH };
enum { PLAIN = 1, GOLD, BLUE };
static const uint16_t text_colors[] = {RGB(31, 31, 29), RGB(12, 27, 30), RGB(8, 15, 23),
                                       RGB(2, 3, 7),    RGB(31, 27, 7),  RGB(31, 21, 6),
                                       RGB(19, 8, 6),   RGB(2, 3, 7),    RGB(10, 28, 30),
                                       RGB(19, 30, 31), RGB(3, 10, 14),  RGB(2, 3, 7)};

static void text(uint8_t row, uint8_t x, uint8_t id) {
    const uint8_t *s = messages[language][id];
    uint8_t n = strlen((const char *)s);
    if (x == 255) {
        x = (20 - n) >> 1;
    }
    set_bkg_tiles(x, row, n, 1, s);
}
static void center(uint8_t row, uint8_t id) {
    text(row, 255, id);
}
static void tint(uint8_t row, uint8_t palette) {
    if (_cpu == CGB_TYPE) {
        VBK_REG = 1;
        fill_bkg_rect(0, row, 20, 1, palette);
        VBK_REG = 0;
    }
}
static void number(uint8_t x, uint8_t value) {
    if (value >= 10) {
        set_bkg_tile_xy(x - 1, 7, ZERO + value / 10);
    }
    set_bkg_tile_xy(x, 7, ZERO + value % 10);
}

/* Keep the final beach and players on screen. The text below them
 * credits the Windows team, the reconstruction and this cartridge. */
static void credits(void) {
    center(5, TXT_ORIGINAL);
    center(6, TXT_STUDIO);
    center(7, TXT_PROGRAMMERS);
    center(8, TXT_CREATOR);
    center(10, TXT_WEB);
    center(11, TXT_AUTHOR);
    center(13, TXT_PORT);
    center(14, TXT_DEVELOPER);
    tint(5, GOLD);
    tint(10, GOLD);
    tint(13, GOLD);
}

static void result(void) {
    uint8_t outcome = human_total > opponent_total    ? TXT_WON
                      : human_total == opponent_total ? TXT_DRAW
                                                      : TXT_LOST;
    if (mode_page == SWITCH_SIDES) {
        center(5, TXT_LEGS);
        center(10, TXT_SWAP);
        center(12, human_right ? TXT_LEFT : TXT_RIGHT);
        center(14, TXT_ADD);
    } else if (series == STORY && mode_page == COMPLETE) {
        center(5, TXT_CHAMPION);
        center(11, TXT_CUP);
    } else if (series == STORY) {
        const uint8_t count[] = {ZERO + round_index + 1, SLASH, ZERO + STORY_LENGTH};
        text(5, 4, TXT_MATCH);
        set_bkg_tiles(13, 5, 3, 1, count);
        center(10, outcome);
        if (mode_page == NEXT_ROUND) {
            center(12, TXT_NOON + round_index);
        }
    } else {
        center(5, TXT_TOTAL);
        center(11, outcome);
    }
    text(7, 1, first_mask == CPU_BOTH ? TXT_FIRST : TXT_YOU);
    number(7, human_total);
    set_bkg_tile_xy(9, 7, DASH);
    number(12, opponent_total);
    text(7, 14,
         first_mask == HUMAN_PAIR ? TXT_OTHER
         : first_mask == CPU_BOTH ? TXT_SECOND
                                  : TXT_CPU);
    tint(5, GOLD);
    tint(7, BLUE);
}

/* Two players and a ball use at most eight objects per line.
 * The menu and the court both use signed background addressing, so
 * their object patterns can occupy $8000..$87ff independently. */
static void player_pose(uint8_t slot, uint8_t pose, uint8_t x, uint8_t flip) {
    for (uint8_t i = 0; i < 9; ++i) {
        set_sprite_tile(slot + i, pose * 9 + i);
        set_sprite_prop(slot + i, flip ? S_FLIPX : 0);
        move_sprite(slot + i, x + 8 * (i % 3), 22 + 8 * (i / 3));
    }
}
static void animate(void) {
    static const uint8_t lift[] = {0, 2, 4, 6, 8, 9, 10, 11, 11, 10, 9, 8, 6, 4, 2, 0};
    uint8_t t = spin >> 2;
    uint8_t x = 50 + 4 * (t < 16 ? t : 31 - t);
    uint8_t y = 28 - lift[t & 15];
    for (uint8_t i = 0; i < 4; ++i) {
        set_sprite_tile(i, 27 + (t % 5) * 4 + i);
        set_sprite_prop(i, 1);
        move_sprite(i, x + 8 * (i & 1), y + 8 * (i >> 1));
    }
    ENABLE_OAM_DMA;
}

static void show(uint8_t page) {
    probe = SCREEN_LOADING;
    link_stop();
    music(TRACK_OFF);
    DISPLAY_OFF;
    sky(0);
    LCDC_REG = LCDCF_WIN9C00 | LCDCF_BGON;
    BGP_REG = 0xe4;
    OBP0_REG = 0xe0;
    screen = MODES;
    mode_page = page;
    hide_sprites_range(0, 40);
    load_font();
    load_header(beach_id);
    fill_bkg_rect(0, 4, 20, 14, SPACE);
    if (_cpu == CGB_TYPE) {
        set_bkg_palette(1, 3, text_colors);
        VBK_REG = 1;
        fill_bkg_rect(0, 0, 20, 4, 0);
        fill_bkg_rect(0, 4, 20, 14, PLAIN);
        VBK_REG = 0;
    }
    uint8_t champion = page == COMPLETE && series == STORY;
    if (page == CREDITS) {
        credits();
    } else {
        result();
    }
    if (champion) {
        center(16, TXT_CREDITS);
    } else if (page == COMPLETE || page == CREDITS) {
        center(16, TXT_TITLE);
    } else {
        text(16, 1, TXT_QUIT);
        text(16, 10, page == GAME_OVER ? TXT_RESTART : TXT_NEXT);
    }
    tint(16, BLUE);
    player_pose(4, champion ? 2 : 0, 32, 0);
    player_pose(13, 1, 120, 1);
    spin = 0;
    if (champion) {
        /* After three 3x3 poses and five 2x2 rotations comes the cup. */
        for (uint8_t i = 0; i < 4; ++i) {
            set_sprite_tile(i, 3 * 9 + 5 * 4 + i);
            set_sprite_prop(i, 0);
            move_sprite(i, 80 + 8 * (i & 1), 19 + 8 * (i >> 1));
        }
        ENABLE_OAM_DMA;
    } else {
        animate();
    }
    SHOW_SPRITES;
    DISPLAY_ON;
    probe = MODES_VISIBLE;
}

/* Called once at the end of the title fade, never between legs.
 * The cable owner sends the actual format at every handshake. */
void begin_series(uint8_t mask) BANKED {
    first_mask = mask;
    series = play_mode == STORY_PLAYER && mask == CPU_RIGHT ? STORY : CLASSIC;
    round_index = human_total = opponent_total = leg = 0;
    goal = series == STORY ? STORY_POINTS : MATCH_POINTS;
    if (series == STORY) {
        beach_id = beaches[0];
    }
    paired = two_legs && mask != CPU_BOTH;
    /* P2 borrows the host's settings until exit, including a return
     * leg or a disconnect. The local format stays in two_legs. */
    saved_hz = hz;
    saved_audio = audio;
    saved_effects = effects;
}

void leave_modes(void) BANKED {
    hz = saved_hz;
    audio = saved_audio;
    effects = saved_effects;
    goal = MATCH_POINTS;
    series = CLASSIC;
    paired = leg = 0;
    beach_id = NOON;
    return_to_title();
}

void show_result(uint8_t left_points, uint8_t right_points) BANKED {
    human_total += human_right ? right_points : left_points;
    opponent_total += human_right ? left_points : right_points;
    if (paired && !leg) {
        show(SWITCH_SIDES);
    } else if (series == STORY) {
        show(human_total <= opponent_total     ? GAME_OVER
             : round_index + 1 == STORY_LENGTH ? COMPLETE
                                               : NEXT_ROUND);
    } else {
        show(COMPLETE);
    }
}

void modes_frame(void) BANKED {
    if (series == STORY && mode_page == COMPLETE) {
        if (edge & (J_A | J_START | J_B)) {
            show(CREDITS);
        }
        return;
    }
    if (edge & J_B) {
        leave_modes();
        return;
    }
    if (edge & (J_A | J_START)) {
        if (mode_page == COMPLETE || mode_page == CREDITS) {
            leave_modes();
            return;
        }
        if (mode_page == SWITCH_SIDES) {
            leg = 1;
        } else {
            /* A tied aggregate also ends the run. Only a win advances. */
            round_index = mode_page == NEXT_ROUND ? round_index + 1 : 0;
            leg = human_total = opponent_total = 0;
            beach_id = beaches[round_index];
        }
        /* Only the two one-player masks change. The link keeps its
         * clock owner and swaps decoded input bytes instead. */
        uint8_t mask = first_mask;
        if (leg && (mask == CPU_LEFT || mask == CPU_RIGHT)) {
            mask ^= CPU_BOTH;
        }
        transition = START_WITH_MASK + mask;
        return;
    }
    spin = (spin + 1) & 127;
    if (!(spin & 3)) {
        animate();
    }
}
