/* Two screens share the same font and cursor. Only the Link screen
 * can start a match. P2 borrows P1's settings during the series. */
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

static void draw_cursor(uint8_t row, uint8_t x, uint8_t y) {
    __critical {
        set_bkg_tiles(x, y, 1, 1, UI_CHOICES + (row == cursor ? CURSOR : BLANK) * 10);
    }
}

static void update_options(void) {
    SWITCH_ROM(UI_BANK);
    if (screen == PICK_ROLE) {
        draw_cursor(0, 7, 4);
        draw_cursor(1, 7, 7);
    } else {
        uint8_t values[] = {FORMAT_FIRST + two_legs,
                            SPEED_FIRST + (hz == 20   ? 0
                                           : hz == 25 ? 1
                                                      : 2),
                            MUSIC_FIRST + audio, EFFECTS_FIRST + !effects, LANGUAGE_NAME};
        for (uint8_t row = 0; row < ROW_COUNT; ++row) {
            uint8_t y = 4 + 2 * row;
            draw_cursor(row, 1, y);
            __critical {
                set_bkg_tiles(10, y, 10, 1, UI_CHOICES + values[row] * 10);
            }
        }
    }
    SWITCH_ROM(1);
}

static void show_options(void) {
    probe = SCREEN_LOADING;
    menu_screen(screen == PICK_ROLE);
    update_options();
    DISPLAY_ON;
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
