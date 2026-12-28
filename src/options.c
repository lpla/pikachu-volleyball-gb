/* Two screens share the same font and cursor. Only the Link screen
 * can start a match. P2 borrows P1's settings during the series.
 *
 * Like game_frame, both entry points run in bank 1. Only the routines
 * reading the language bank need to stay in fixed ROM. */
#pragma bank 1
#include <gb/gb.h>
#include "game.h"
#include "modes.h"
#include "language.h"
#include "probe.h"
#include "front.h"
#include "link.h"
#include "sound.h"
#include "video.h"

enum { FORMAT_ROW, SPEED_ROW, MUSIC_ROW, EFFECTS_ROW, LANGUAGE_ROW, ROW_COUNT };
uint8_t cursor;

/* Each value is a ten-tile strip with trailing blanks. tools/ui.mjs
 * packs them in this order in every language bank. */
enum {
    FORMAT_FIRST,
    SPEED_FIRST = FORMAT_FIRST + 2,
    MUSIC_FIRST = SPEED_FIRST + 3,
    EFFECTS_FIRST = MUSIC_FIRST + MUSIC_COUNT,
    LANGUAGE_NAME = EFFECTS_FIRST + 2,
    CURSOR,
    BLANK
};

/* Only the tile reads need the language bank. Protect each pair of
 * VRAM writes separately so a cursor sound can continue playing
 * while the next button press repaints a row. A cursor uses just
 * the first tile of its strip. */
static void draw_choice(uint8_t *dest, uint8_t id) NONBANKED {
    SWITCH_ROM(UI_BANK);
    const uint8_t *strip = UI_CHOICES + id * 10;
    if (id < CURSOR) {
        write_pairs(dest, strip, 5);
    } else {
        uint8_t tile = *strip;
        __critical {
            while (STAT_REG & 2) {
            }
            *dest = tile;
        }
    }
    SWITCH_ROM(1);
}

static void update_options(void) {
    /* Both menus start on row 4 of the 32-tile-wide background map. */
    uint8_t *line = (uint8_t *)(0x9800u + 4 * 32);
    if (screen == PICK_ROLE) {
        draw_choice(line + 7, cursor == 0 ? CURSOR : BLANK);
        draw_choice(line + 3 * 32 + 7, cursor == 1 ? CURSOR : BLANK);
    } else {
        uint8_t values[] = {FORMAT_FIRST + two_legs,
                            SPEED_FIRST + (hz == 20   ? 0
                                           : hz == 25 ? 1
                                                      : 2),
                            MUSIC_FIRST + audio, EFFECTS_FIRST + !effects, LANGUAGE_NAME};
        for (uint8_t row = 0; row < ROW_COUNT; ++row) {
            draw_choice(line + 1, row == cursor ? CURSOR : BLANK);
            draw_choice(line + 10, values[row]);
            line += 2 * 32;
        }
    }
}

static void show_options(void) {
    probe = SCREEN_LOADING;
    hide_menu(screen == PICK_ROLE);
    menu_screen(screen == PICK_ROLE);
    update_options();
    reveal_menu();
    probe = OPTIONS_VISIBLE;
}

void options_screen(uint8_t link) {
    link_stop();
    music(TRACK_OFF);
    idle = 0;
    paused = 0;
    screen = link ? PICK_ROLE : MENU;
    cursor = link && play_mode == LINK_SECOND;
    show_options();
}

static void role_frame(void) {
    if (edge & (J_A | J_START)) {
        play_mode = cursor ? LINK_SECOND : LINK_FIRST;
        fade_select(HUMAN_PAIR);
    } else if (edge & (J_UP | J_DOWN | J_LEFT | J_RIGHT)) {
        cursor ^= 1;
        update_options();
        if (effects) {
            sample(S_PI);
        }
    }
}

void options_frame(void) {
    if (edge & J_B) {
        return_to_title();
        return;
    }
    if (screen == PICK_ROLE) {
        role_frame();
        return;
    }
    if (edge & J_UP) {
        cursor = cursor == FORMAT_ROW ? LANGUAGE_ROW : cursor - 1;
    } else if (edge & J_DOWN) {
        cursor = cursor == LANGUAGE_ROW ? FORMAT_ROW : cursor + 1;
    } else if (edge & (J_LEFT | J_RIGHT | J_A)) {
        uint8_t next = !(edge & J_LEFT);
        switch (cursor) {
        case FORMAT_ROW:
            two_legs = !two_legs;
            break;
        case SPEED_ROW:
            hz = next ? (hz == 30 ? 20 : hz + 5) : (hz == 20 ? 30 : hz - 5);
            break;
        case MUSIC_ROW:
            audio = next ? (audio == MUSIC_COUNT - 1 ? 0 : audio + 1)
                         : (audio == 0 ? MUSIC_COUNT - 1 : audio - 1);
            break;
        case EFFECTS_ROW:
            effects = !effects;
            break;
        case LANGUAGE_ROW:
            change_language(next);
            show_options();
            return;
        }
    } else {
        return;
    }
    update_options();
    if (effects) {
        sample(S_PI);
    }
}
