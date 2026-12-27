#pragma bank 123
#include <gb/gb.h>
#include "language.h"
#include "modes.h"
#include "art.h"
#include "physics.h"
#include "video.h"
#include "font.inc"

void load_font(void) BANKED {
    set_bkg_data(80, sizes[language], fonts[language]);
}

/* The four patterns reserved for a leading 1 are available in a game
 * to three. Load once while the LCD is stopped. Row zero lies above
 * the top of the ball and uses the same palette as the scores. */
void mark_score(void) BANKED {
    static const uint8_t cells[] = {COUNTER, COUNTER + 1, COUNTER + 2, COUNTER + 3};
    if (series == STORY) {
        set_bkg_data(COUNTER, 4, progress[round_index]);
        set_bkg_tiles(8, 0, 4, 1, cells);
    }
    if (paired && cpu_mask != CPU_BOTH) {
        place_marker(you[language]);
    }
}

/* Keep the expanded patterns beside the other fonts in bank 123.
 * On the return leg the net is to the left of the human player. */
void show_pause(uint8_t tip) BANKED {
    enum { SOLO_KEYS, LINK_KEYS, AIM_RIGHT, AIM_LEFT };
    uint8_t row = cpu_mask == HUMAN_PAIR ? LINK_KEYS : SOLO_KEYS;
    if (tip) {
        row = human_right ? AIM_LEFT : AIM_RIGHT;
    }
    pause_strip(pause_rows[language][row]);
}
