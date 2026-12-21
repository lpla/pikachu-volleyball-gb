/* The front menu keeps the original one or two player choice. These four rows cover side
 * selection, speed, scoring and sound on the handheld. */
#include <gb/gb.h>
#include "game.h"
#include "probe.h"
#include "timing.h"
#include "front.h"
#include "link.h"
#include "sound.h"
#include "video.h"

enum { MODE_ROW, SPEED_ROW, POINTS_ROW, AUDIO_ROW };
uint8_t cursor = 0;

static void update_options(void) {
    /* Pad each choice with spaces to erase the old value without reloading all 360 visible
     * tiles. */
    static const char *const modes[] = {"1P LEFT ", "1P RIGHT", "LINK P1 ", "LINK P2 ", "DEMO    "};
    static const char *const sounds[] = {"ALL  ", "SFX  ", "BGM  ", "OFF  "};
    for (uint8_t row = 0; row < 4; ++row) {
        text_at(1, 2 * row + 9, row == cursor ? ">" : " ");
    }
    text_at(11, 9, modes[play_mode]);
    text_at(11, 11, hz == 20 ? "20 FPS" : hz == 25 ? "25 FPS" : "30 FPS");
    text_at(11, 13, goal == 15 ? "15   " : goal == 10 ? "10   " : goal == 5 ? "5    " : "FREE ");
    text_at(11, 15, sounds[audio]);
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
    if (edge & (J_UP | J_DOWN | J_SELECT | J_RIGHT | J_LEFT | J_B)) {
        idle = 0;
        if (edge & J_UP) {
            cursor = (cursor + 3) & 3;
        } else if (edge & (J_DOWN | J_SELECT)) {
            cursor = (cursor + 1) & 3;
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
