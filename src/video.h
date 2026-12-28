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

/* Prepare one fade level in the bank that owns its artwork. The audio
 * interrupt can temporarily map another bank, so VBlank only reads WRAM.
 * Each CGB palette contains four 16-bit colors. DMG uses byte registers. */
typedef struct {
    uint8_t grey, ink;
    uint8_t backgrounds, objects; /* 4..8 backgrounds, or 0 for a blackout. */
    uint16_t bg[8 * 4], obj[5 * 4];
} Fade;
extern Fade fade;
void queue_fade(void);

/* Write two bytes per STAT check, including on lines with sprite fetches. */
void write_pairs(uint8_t *dest, const uint8_t *source, uint8_t pairs) __sdcccall(0);
extern const uint8_t fade_grey[17], fade_ink[17];
void black_screen(void);
void light(uint8_t level);
void message_light(uint8_t visible);
void beach_step(void);
void menu_screen(uint8_t link);
void place_marker(const uint8_t *tiles);
void clear_marker(void);
void field_screen(void);
/* LCD-safe transfers for the court and Story backgrounds. The destination
 * of write_blocks must be 8-byte aligned. Use 1..255 blocks per call.
 * field_rows reads 20 tiles per row. The caller selects the VRAM bank. */
void write_blocks(uint8_t *dest, const uint8_t *source, uint8_t blocks) __sdcccall(0);
void field_rows(uint8_t y, uint8_t rows, const uint8_t *tiles);
void banner(uint8_t id);
void points(uint8_t side, uint8_t score);
void pause_strip(const uint8_t *tiles);
void footer(uint8_t id);
void draw(void);
#endif
