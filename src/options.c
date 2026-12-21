/* The front menu keeps the original one or two player choice. Options are
 * local to this console except for link speed and scoring, which P1 sends to P2. */
#include <gb/gb.h>
#include "game.h"
#include "language.h"
#include "probe.h"
#include "timing.h"
#include "front.h"
#include "link.h"
#include "sound.h"
#include "video.h"

enum { MODE_ROW, SPEED_ROW, POINTS_ROW, AUDIO_ROW, LANGUAGE_ROW, ROW_COUNT };
uint8_t cursor = 0;

/* Each value is an eight-tile strip, including trailing blanks. Keeping
 * the glyphs in the language bank makes the drawing cost independent of
 * the script. tools/ui.mjs packs these strips in the same order. */
enum {
    MODE_FIRST = 0,
    SPEED_FIRST = 5,
    SCORE_FIRST = 8,
    SOUND_FIRST = 12,
    LANGUAGE_NAME = 16,
    CURSOR = 17,
    BLANK = 18
};

static void update_options(void) {
    uint8_t values[] = {MODE_FIRST + play_mode,
                        SPEED_FIRST + (hz == 20   ? 0
                                       : hz == 25 ? 1
                                                  : 2),
                        SCORE_FIRST + goal / 5, SOUND_FIRST + audio, LANGUAGE_NAME};
    SWITCH_ROM(UI_BANK);
    for (uint8_t row = 0; row < ROW_COUNT; ++row) {
        uint8_t y = 2 * row + 7;
        __critical {
            set_bkg_tiles(1, y, 1, 1, UI_CHOICES + (row == cursor ? CURSOR : BLANK) * 8);
            set_bkg_tiles(11, y, 8, 1, UI_CHOICES + values[row] * 8);
        }
    }
    SWITCH_ROM(1);
}

void options_screen(void) {
    probe = SCREEN_LOADING;
    link_stop();
    music(0);
    screen = MENU;
    idle = 0;
    paused = 0;
    menu_screen();
    update_options();
    DISPLAY_ON;
    probe = OPTIONS_VISIBLE;
}

void options_frame(void) {
    static const uint8_t controllers[] = {CPU_RIGHT, CPU_LEFT, HUMAN_PAIR, HUMAN_PAIR, CPU_BOTH};
    ++idle;
    if (edge & (J_START | J_A)) {
        fade_select(controllers[play_mode]);
        return;
    }
    if (edge & J_B) {
        return_to_title();
        return;
    }
    if (edge & (J_UP | J_DOWN | J_SELECT | J_RIGHT | J_LEFT)) {
        idle = 0;
        if (edge & J_UP) {
            cursor = cursor ? cursor - 1 : ROW_COUNT - 1;
        } else if (edge & (J_DOWN | J_SELECT)) {
            cursor = cursor == ROW_COUNT - 1 ? 0 : cursor + 1;
        } else {
            uint8_t next = !(edge & J_LEFT);
            switch (cursor) {
            case MODE_ROW:
                play_mode = next ? (play_mode == DEMONSTRATION ? HUMAN_LEFT : play_mode + 1)
                                 : (play_mode == HUMAN_LEFT ? DEMONSTRATION : play_mode - 1);
                break;
            case SPEED_ROW:
                hz = next ? (hz == 30 ? 20 : hz + 5) : (hz == 20 ? 30 : hz - 5);
                break;
            case POINTS_ROW:
                goal = next ? (goal == 15 ? 0 : goal + 5) : (goal == 0 ? 15 : goal - 5);
                break;
            case LANGUAGE_ROW:
                change_language(next);
                options_screen();
                return;
            case AUDIO_ROW:
                audio = (audio + (next ? 1 : 3)) & 3;
                break;
            }
        }
        update_options();
        if (audio <= EFFECTS_ONLY) {
            sample(S_PI);
        }
    }
    /* The web menu waits 225 idle steps. Here the player has already chosen the game
     * speed. */
    if (idle >= (hz == 20 ? 672 : hz == 25 ? TITLE_IDLE_REFRESHES : 448)) {
        fade_select(CPU_BOTH);
    }
}
