#ifndef VIDEO_H
#define VIDEO_H
#include <gb/gb.h>

/* Keep the banner IDs in sync with the order in tools/ui.mjs. */
enum {
    HIDE_BANNER,
    START_SMALL,
    START_2,
    START_3,
    START_4,
    START_5,
    START_LARGE,
    READY_SIGN,
    END_LARGE,
    END_2,
    END_3,
    END_SMALL
};
enum { CLEAR_FOOTER, PAUSE_LABEL, LEFT_WINS, RIGHT_WINS, WAIT_LINK, LOST_LINK };

/* Auto-increment index ports at $ff68 and $ff6a, followed by their data ports. */
enum { BG_INDEX = 0x68, OBJ_INDEX = 0x6a };
/* Write two bytes per STAT check, including on lines with sprite fetches. */
void write_pairs(uint8_t *dest, const uint8_t *source, uint8_t pairs) __sdcccall(0);
void fade_colors(uint8_t port, uint8_t colors, const uint16_t *source) __sdcccall(0);
void light(uint8_t level) BANKED;
void message_light(uint8_t visible) BANKED;
void beach_step(void);
void menu_screen(uint8_t link);
void place_marker(const uint8_t *tiles);
void clear_marker(void);
void field_screen(void);
void banner(uint8_t id);
void points(uint8_t side, uint8_t score);
void pause_strip(const uint8_t *tiles);
void footer(uint8_t id);
void draw(void);
#endif
