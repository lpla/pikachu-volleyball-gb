#ifndef VIDEO_H
#define VIDEO_H
#include <gb/gb.h>

/* Keep the banner IDs in sync with the order in tools/art.mjs. */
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

void light(uint8_t level) BANKED;
void beach_step(void);
void no_points(void);
void menu_screen(void);
void field_screen(uint8_t target);
void banner(uint8_t id);
void points(uint8_t side, uint8_t score);
void footer(uint8_t id);
void text_at(uint8_t x, uint8_t y, const char *s);
void draw(void);
#endif
